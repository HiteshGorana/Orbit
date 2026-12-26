#include "tiling/tree.h"
#include <assert.h>
#include <math.h>
#include <dispatch/dispatch.h>
#include <libproc.h>
#include <unistd.h>
#include <dlfcn.h>
typedef struct {
    AXUIElementRef ax, application;
    pid_t pid;
    int desktop;
    bool hidden, floating, full, minimized, snapped;
    // Exactly one of these can own a node. Keep detached storage stable
    // across floating transitions and wins[] compaction.
    Node *leaf, *spare;
    CGRect original, last, floatingFrame, manualPrevious, manualFrame;
    CGSize minimum, candidate;
    double clampedHeight, clampedY;
    unsigned char revisions;
    CGPoint parked;
    double stripWidth;
    int rank, masterRank;
    uint64_t recent;
    uint32_t token;
    CGWindowID id;
    bool noGaps, checkFrame, corrected, touched, settled;
} Window;
typedef struct {
    uint64_t id;
    Node root;
    bool initialized;
    int stripMode, orientation;
    double masterRatios[MasterCount];
    double offset;
    uint32_t anchor;
    AXUIElementRef focus;
} Desktop;
static Desktop desktops[SPACES];
static int activeDesktop;
static inline Desktop *currentDesktop(void) { return &desktops[activeDesktop]; }

static Window wins[WINDOWS];
static int n;
uint64_t windowGeneration;
bool tilingPaused;
bool manualPlacement(void) { return tilingPaused || currentDesktop()->stripMode == LayoutManual; }
static CGRect displays[SPACES];
static int displayCount;
static CFTypeRef readAttr(AXUIElementRef e, CFStringRef key) {
    CFTypeRef v = NULL;
    AXUIElementCopyAttributeValue(e, key, &v);
    return v;
}
static bool eq(AXUIElementRef e, CFStringRef key, CFTypeRef expected) {
    CFTypeRef v = readAttr(e, key);
    if (!v)
        return false;
    bool yes = CFEqual(v, expected);
    CFRelease(v);
    return yes;
}
static bool unavailable(AXError error) {
    return error == kAXErrorCannotComplete || error == kAXErrorInvalidUIElement || error == kAXErrorAPIDisabled;
}

static void cancelTileDrag(void);
#include "tiling/frames/frame_access.h"
#include "tiling/frames/frame_correction.h"
#include "tiling/frames/frame_placement.h"

#include "tiling/tile_nodes.h"

static void unlinkWindow(Window *w) {
    removeLeaf(w);
    if (desktops[w->desktop].focus == w->ax)
        desktops[w->desktop].focus = NULL;
}
static void releaseWindow(Window *w) {
    unlinkWindow(w);
    free(w->spare);
    CFRelease(w->application);
    CFRelease(w->ax);
}
static void drop(int i) {
    Window *w = &wins[i];
    discard(w->pid, w->id);
    releaseWindow(w);
    memmove(w, w + 1, (n - i - 1) * sizeof *w);
    n--;
    for (int j = i; j < n; j++)
        if (wins[j].leaf)
            wins[j].leaf->index = j;
}
static int find(AXUIElementRef ax, pid_t pid) {
    for (int i = 0; i < n; i++)
        if ((!pid || wins[i].pid == pid) && CFEqual(wins[i].ax, ax))
            return i;
    return -1;
}

static bool managedFocus;
#include "tiling/discovery/window_focus.h"

#include "tiling/layout/layout_constraints.h"

static void prepare(Node *x, int focused) {
    if (x->index >= 0) {
        Window *w = &wins[x->index];
        x->visible = !w->minimized;
        x->minimum = w->minimum;
        x->recent = focused == x->index ? UINT64_MAX : w->recent;
        return;
    }
    x->visible = false;
    x->recent = 0;
    if (x->parent && cfg.opposite)
        x->vertical = !x->parent->vertical;
    for (Node *c = x->first; c; c = c->next) {
        prepare(c, focused);
        if (!c->visible)
            continue;
        x->visible = true;
        if (c->recent > x->recent)
            x->recent = c->recent;
    }
}

static void rememberFloating(Window *w);

#include "tiling/layout/layout_history.h"

static void refreshFocusBorder(void) {
    CGRect bounds = CGRectZero;
    int i = selected();
    if (cfg.borderWidth && managedFocus && !checksSuspended && i >= 0 && !wins[i].hidden && !wins[i].full) {
        Window *w = &wins[i];
        if (manualPlacement() || w->floating)
            frame(w->ax, &bounds);
        else
            bounds = w->last;
    }
    updateTileOverlay(bounds, false);
}
#include "tiling/layout/strip.h"
#include "tiling/layout/master.h"
#include "tiling/layout/layout_execution.h"

#include "tiling/desktops.h"
#include "tiling/discovery/window_discovery.h"

static void noteTileMotion(Window *w);
#include "tiling/discovery/window_lifecycle.h"

static void refreshDesktop(void) {
    for (int i = 0; i < nw; i++)
        if (watches[i].retryDesktop)
            watches[i].dirty = true;
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        w->snapped = false;
        w->clampedHeight = 0;
        w->corrected = false;
        w->candidate = CGSizeZero;
        checkLater(w);
    }
    schedule();
}
void environmentChanged(void) {
    for (int i = 0; i < nw; i++)
        watches[i].dirty = true;
    refreshDesktop();
}

#include "tiling/desktop_session.h"

#include "tiling/manual_tiling.h"

void refresh(void) {
    displayCount = screens(displays);
    pid_t rescan[WINDOWS];
    int count = 0;
    for (int i = 0; i < nw; i++)
        if (watches[i].dirty) {
            watches[i].dirty = false;
            ScanResult result = scan(watches[i].pid, watches[i].observer);
            watches[i].retryDesktop = result.retryDesktop;
            if (result.rescan)
                rescan[count++] = watches[i].pid;
        }
    // observe can replace a reused PID and compact watches. Finish iteration first.
    for (int i = 0; i < count; i++)
        observe(rescan[i]);
    bool resumed = consumeStartupSession();
    bool parkedFocus = false;
    int i = focusedIndex();
    managedFocus = i >= 0 && wins[i].desktop == activeDesktop && !wins[i].minimized;
    if (resumed &&
        ((!manualPlacement() && currentDesktop()->stripMode && currentDesktop()->focus && displayCount == 1) ||
         (!managedFocus && i >= 0)))
        parkedFocus = true;
    else if (managedFocus) {
        // A delayed AX focus notification can still name the previous key window.
        if (!strip.began || strip.owner != currentDesktop() || !wins[i].rank || i == selected())
            recordFocus(i);
    }
    layout();
    if (parkedFocus)
        raiseWindow(selected());
}
// Keep the worker armed until every live window is accounted for. A failed
// handoff leaves the session active and invalidates cached placement targets.
static bool restoreManagedWindow(Window *w) {
    CFTypeRef full = NULL;
    AXError error = AXUIElementCopyAttributeValue(w->ax, CFSTR("AXFullScreen"), &full);
    bool fullscreen = full && CFEqual(full, kCFBooleanTrue);
    if (full)
        CFRelease(full);
    if (error == kAXErrorInvalidUIElement || fullscreen)
        return true;
    if (error && error != kAXErrorAttributeUnsupported && error != kAXErrorNoValue)
        return false;
    if (!w->hidden && eq(w->ax, kAXMinimizedAttribute, kCFBooleanTrue))
        return true;
    if (!displayCount || !usableFrame(w->original))
        return false;
    int index = displayForFrame(w->original, displays, displayCount);
    CGRect screen = displays[index < 0 ? 0 : index];
    CGRect target = clampFrameToDisplay(w->original, screen);
    w->last = CGRectZero;
    if (w->hidden)
        w->parked = CGPointZero;
    setSize(w, target.size);
    if (!position(w, target.origin))
        return false;
    CGRect actual;
    if (!frame(w->ax, &actual))
        return false;
    return frameVisibleOnDisplay(actual, screen);
}
bool restoreForDisable(void) {
    displayCount = screens(displays);
    bool ok = true;
    for (int i = 0; i < n; i++)
        if (wins[i].touched && !restoreManagedWindow(&wins[i]))
            ok = false;
    return ok;
}
void releaseTracking(void) {
    windowGeneration++;
    suspendWindowChecks(true);
    stripStop();
    strip.pending = checkPending = false;
    while (n)
        releaseWindow(&wins[--n]);
    while (nw)
        removeWatch(nw - 1);
    if (startupSession) {
        CFRelease(startupSession);
        startupSession = NULL;
    }
    memset(desktops, 0, sizeof desktops);
    activeDesktop = displayCount = cursor = editCount = 0;
    managedFocus = false;
    endResize();
}

void restore(void) {
    displayCount = screens(displays);
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        // A timeout can mean the write took effect but its reply was lost.
        // Never use cached geometry to acknowledge restoration to the worker.
        if (w->touched) {
            CGRect target = w->original;
            if (displayCount && !frameVisibleOnDisplays(target, displays, displayCount)) {
                int index = displayForFrame(target, displays, displayCount);
                target = clampFrameToDisplay(target, displays[index < 0 ? 0 : index]);
            }
            bool sized = setSize(w, target.size);
            if (!position(w, target.origin) || !sized)
                continue;
            w->hidden = false;
            w->last = target;
            w->touched = false;
        }
        w->checkFrame = false;
        discard(w->pid, w->id);
    }
}

static void rememberFloating(Window *w) {
    if (w->floating && !w->hidden && !w->full) {
        CGRect actual;
        if (frame(w->ax, &actual)) {
            if (actual.size.width < w->minimum.width)
                w->minimum.width = 0;
            if (actual.size.height < w->minimum.height)
                w->minimum.height = 0;
            w->floatingFrame = w->last = actual;
        }
    }
}
#include "tiling/layout/layout_commands.h"
#include "tiling/layout/tile_drag.h"

void runBinding(const Binding *b) {
    for (int i = 0; i < b->count; i++)
        command(b->cmd[i]);
}

bool focusedRule(WindowRule *rule, char *suggestion, size_t size) {
    int i = selected();
    if (i < 0 || wins[i].hidden)
        return false;
    Window *w = &wins[i];
    const char *bundle = windowBundle(w->pid);
    if (!bundle || !*bundle)
        return false;
    *rule = (WindowRule){0};
    if (strlcpy(rule->app, bundle, sizeof rule->app) >= sizeof rule->app)
        return false;
    strlcpy(rule->layout, w->floating ? "floating" : "tiling", sizeof rule->layout);
    if (suggestion && size) {
        CFStringRef title = readAttr(w->ax, kAXTitleAttribute);
        if (!title || CFGetTypeID(title) != CFStringGetTypeID() ||
            !CFStringGetCString(title, suggestion, size, kCFStringEncodingUTF8))
            suggestion[0] = 0;
        if (title)
            CFRelease(title);
    }
    return true;
}

static void executeCommand(const char *cmd) {
    if (!strncmp(cmd, "mode ", 5)) {
        mode(cmd + 5);
        return;
    }
    if (!strcmp(cmd, "reload-config")) {
        reload();
        return;
    }
    if (!strcmp(cmd, "focus last")) {
        int from = selected(), last = -1;
        for (int j = 0; j < n; j++) {
            Window *w = &wins[j];
            if (j != from && w->desktop == activeDesktop && !w->minimized && (!w->hidden || scrollMode()) &&
                w->recent && (last < 0 || w->recent > wins[last].recent))
                last = j;
        }
        if (last >= 0) {
            if (scrollMode())
                strip.animate = true;
            raiseWindow(last);
            layout();
        }
        return;
    }
    Desktop *d = currentDesktop();
    // Neither operation consumes visibility or focus. Let layout prepare
    // the resulting tree once, after normalization.
    if (!strcmp(cmd, "balance-sizes") || !strcmp(cmd, "flatten-workspace-tree")) {
        if (*cmd == 'b')
            balance(&d->root);
        else
            flatten(&d->root);
        layout();
        return;
    }
    int i = selected();
    Window *w = i < 0 ? NULL : &wins[i];
    // AX callbacks can remove or minimize the last visible child before
    // the queued refresh runs. Navigation must see the current tree.
    if (d->initialized)
        prepare(&d->root, i);
    if (!strncmp(cmd, "layout ", 7))
        changeLayout(w, cmd + 7);
    else if (!w)
        return;
    else if (!strncmp(cmd, "fullscreen", 10)) {
        bool on = !strcmp(cmd, "fullscreen on") || (!w->full && strcmp(cmd, "fullscreen off"));
        if (on == w->full)
            return;
        rememberFloating(w);
        w->full = on;
        w->noGaps = strstr(cmd, "--no-outer-gaps") != NULL;
        if (!on && w->floating)
            place(w, w->floatingFrame);
    } else if (!strncmp(cmd, "swap ", 5))
        swapCommand(w, cmd);
    else if (!strncmp(cmd, "split ", 6)) {
        if (!w->leaf)
            return;
        splitTile(w->leaf, cmd + 6);
    } else if (!strcmp(cmd, "close-all-windows-but-current")) {
        for (int j = 0; j < n; j++)
            if (j != i && wins[j].desktop == activeDesktop) {
                AXUIElementRef button = readAttr(wins[j].ax, kAXCloseButtonAttribute);
                if (button) {
                    AXUIElementPerformAction(button, kAXPressAction);
                    CFRelease(button);
                }
            }
    } else
        navigate(w, cmd, strchr(cmd, ' ') + 1);
    layout();
}

void command(const char *cmd) {
    if (manualPlacement() && strcmp(cmd, "focus last") && strncmp(cmd, "mode ", 5) && strcmp(cmd, "reload-config"))
        return;
    if (!valid(&cfg, cmd))
        return;
    if (!manualPlacement() && strncmp(cmd, "focus ", 6) && strncmp(cmd, "mode ", 5) && strcmp(cmd, "reload-config"))
        clearDesktopSnaps();
    if (masterCommand(cmd) || stripCommand(cmd))
        return;
    if (!strncmp(cmd, "resize ", 7)) {
        runResizes(&cmd, 1);
        return;
    }
    endResize();
    if (!strcmp(cmd, "undo") || !strcmp(cmd, "redo")) {
        replay(*cmd == 'r');
        return;
    }
    if (!strncmp(cmd, "focus ", 6) || !strncmp(cmd, "mode ", 5) || !strcmp(cmd, "reload-config") ||
        !strcmp(cmd, "close-all-windows-but-current")) {
        executeCommand(cmd);
        return;
    }
    LayoutState before = beginEdit();
    executeCommand(cmd);
    finishEdit(before, NULL, NULL);
}
