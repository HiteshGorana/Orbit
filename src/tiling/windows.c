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
    int ws, desktop;
    bool hidden, floating, full, minimized, routed, snapped;
    // Exactly one of these can own a node. Keep detached storage stable
    // across workspace moves, floating transitions and wins[] compaction.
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
    bool noGaps, checkFrame, corrected, touched, repark, settled;
} Window;
typedef struct {
    Node root;
    bool initialized;
    int stripMode, orientation;
    double masterRatios[MasterCount];
    double offset;
    uint32_t anchor;
    int screen;
    AXUIElementRef focus;
} Workspace;
typedef struct {
    uint64_t id;
    int active, back;
    Workspace workspaces[SPACES];
} Desktop;
static Desktop desktops[SPACES];
static int activeDesktop;
#define spaces (desktops[activeDesktop].workspaces)

static Window wins[WINDOWS];
static int n, previous = -1;
int current;
uint64_t windowGeneration;
bool tilingPaused;
bool manualPlacement(void) { return tilingPaused || spaces[current].stripMode == LayoutManual; }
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
    for (int k = 0; k < SPACES; k++)
        if (desktops[w->desktop].workspaces[k].focus == w->ax)
            desktops[w->desktop].workspaces[k].focus = NULL;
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

#include "tiling/workspaces/native_desktops.h"
static int resolveSpace(const char *name);
#include "tiling/discovery/window_discovery.h"

static void noteTileMotion(Window *w);
#include "tiling/discovery/window_lifecycle.h"

static void refreshDesktop(void) {
    for (int i = 0; i < nw; i++)
        if (watches[i].retryDesktop)
            watches[i].dirty = true;
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        w->repark = w->hidden;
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

#include "tiling/workspaces/workspace_session.h"

#include "tiling/manual_tiling.h"

void refresh(void) {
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
    managedFocus = i >= 0 && wins[i].desktop == activeDesktop && wins[i].ws == current && !wins[i].minimized;
    if (resumed && !manualPlacement() && spaces[current].stripMode && spaces[current].focus && screens(displays) == 1)
        parkedFocus = true;
    else if (managedFocus) {
        // A delayed AX focus notification can still name the previous key window.
        if (!strip.began || strip.owner != &spaces[current] || !wins[i].rank || i == selected())
            recordFocus(i);
    } else if (i >= 0 && (resumed || (wins[i].routed && wins[i].desktop == activeDesktop && !wins[i].hidden)))
        parkedFocus = true;
    layout();
    if (parkedFocus)
        raiseWindow(selected());
    indicator(cfg.names[current]);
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
    CGRect target = w->original;
    target.origin.x = fmax(screen.origin.x, fmin(target.origin.x, CGRectGetMaxX(screen) - target.size.width));
    target.origin.y = fmax(screen.origin.y, fmin(target.origin.y, CGRectGetMaxY(screen) - target.size.height));
    w->last = CGRectZero;
    w->repark = w->hidden;
    setSize(w, target.size);
    if (!position(w, target.origin))
        return false;
    CGRect actual;
    if (!frame(w->ax, &actual))
        return false;
    CGRect visible = CGRectIntersection(actual, screen);
    return visible.size.width >= fmin(48, actual.size.width) && visible.size.height >= fmin(24, actual.size.height) &&
           actual.origin.y >= screen.origin.y - 1;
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
    activeDesktop = current = displayCount = cursor = editCount = 0;
    previous = -1;
    managedFocus = false;
    endResize();
}

void restore(void) {
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        // A timeout can mean the write took effect but its reply was lost.
        // Never use cached geometry to acknowledge restoration to the worker.
        if (w->touched) {
            bool sized = setSize(w, w->original.size);
            if (!position(w, w->original.origin) || !sized)
                continue;
            w->hidden = false;
            w->last = w->original;
            w->touched = false;
        }
        w->checkFrame = false;
        discard(w->pid, w->id);
    }
}

#include "tiling/workspaces/workspace_commands.h"

void followActivation(pid_t pid) {
    if (pid <= 0)
        return;
    bool hasOther = false;
    for (int j = 0; j < n; j++)
        if (wins[j].pid == pid && wins[j].desktop == activeDesktop && wins[j].ws != current && !wins[j].minimized) {
            hasOther = true;
            break;
        }
    if (!hasOther)
        return;
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    if (!app)
        return;
    AXUIElementRef ax = readAttr(app, kAXFocusedWindowAttribute);
    CFRelease(app);
    if (!ax)
        return;
    int i = find(ax, pid);
    CFRelease(ax);
    if (i >= 0 && wins[i].desktop == activeDesktop && wins[i].ws != current && !wins[i].minimized && wins[i].ws >= 0 &&
        wins[i].ws < cfg.n) {
        int target = wins[i].ws;
        wins[i].recent = ++sequence;
        spaces[target].focus = wins[i].ax;
        switchTo(target);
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

// Bindings were validated at load time. Only combine the exact move/follow
// pair. A floating window still needs its manual geometry captured by park.
void runBinding(const Binding *b) {
    if (b->count == 2 && !strncmp(b->cmd[0], "move-node-to-workspace ", 23) && !strncmp(b->cmd[1], "workspace ", 10) &&
        !strcmp(b->cmd[0] + 23, b->cmd[1] + 10)) {
        int i = selected();
        if (i >= 0 && !wins[i].floating) {
            int target = resolveSpace(b->cmd[0] + 23);
            endResize();
            if (target >= 0 && target != current) {
                LayoutState before = beginEdit();
                moveToSpace(&wins[i], target, true);
                finishEdit(before, NULL, NULL);
            }
            return;
        }
    }
    for (int i = 0; i < b->count; i++)
        command(b->cmd[i]);
}
static int adjacentOccupied(int step) {
    for (int offset = 1; offset < cfg.n; offset++) {
        int ws = (current + cfg.n + step * offset) % cfg.n;
        for (int j = 0; j < n; j++)
            if (wins[j].desktop == activeDesktop && wins[j].ws == ws && !wins[j].minimized)
                return ws;
    }
    return current;
}
int workspaceSnapshot(WorkspaceEntry *out, int capacity) {
    int count = 0;
    for (int ws = 0; ws < cfg.n && count < capacity; ws++) {
        pid_t seen[WINDOWS];
        uint64_t recents[WINDOWS];
        int unique = 0, total = 0;
        for (int i = 0; i < n; i++) {
            Window *w = &wins[i];
            if (w->desktop != activeDesktop || w->ws != ws || w->minimized)
                continue;
            total++;
            int k = 0;
            while (k < unique && seen[k] != w->pid)
                k++;
            if (k == unique) {
                seen[unique] = w->pid;
                recents[unique] = w->recent;
                unique++;
            } else if (w->recent > recents[k]) {
                recents[k] = w->recent;
            }
        }
        if (ws >= cfg.persistent && !total && ws != current)
            continue;
        WorkspaceEntry *e = &out[count++];
        *e = (WorkspaceEntry){.ws = ws, .windowCount = total};
        // Pick up to 8 unique apps in most-recently-focused order.
        int limit = unique < 8 ? unique : 8;
        for (int j = 0; j < limit; j++) {
            int best = j;
            for (int k = j + 1; k < unique; k++)
                if (recents[k] > recents[best])
                    best = k;
            if (best != j) {
                pid_t tp = seen[j];
                uint64_t tr = recents[j];
                seen[j] = seen[best];
                recents[j] = recents[best];
                seen[best] = tp;
                recents[best] = tr;
            }
            e->pids[e->appCount++] = seen[j];
        }
    }
    return count;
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
    strlcpy(rule->workspace, cfg.names[current], sizeof rule->workspace);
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
WorkspaceOrigin workspaceCaptureOrigin(void) {
    WorkspaceOrigin o = {.ws = current, .previous = previous};
    int i = selected();
    if (i >= 0) {
        o.pid = wins[i].pid;
        o.winID = wins[i].id;
    }
    return o;
}
bool workspacePreviewTo(int target) {
    if (target < 0 || target >= cfg.n || target == current)
        return false;
    endResize();
    current = target;
    layout();
    indicator(cfg.names[current]);
    return true;
}
void workspaceRestoreOrigin(WorkspaceOrigin origin) {
    if (origin.ws < 0 || origin.ws >= cfg.n)
        return;
    bool changed = current != origin.ws;
    current = origin.ws;
    previous = origin.previous;
    if (changed) {
        endResize();
        layout();
        indicator(cfg.names[current]);
    }
}
void workspaceFinishSwitch(int target, WorkspaceOrigin origin, bool raise) {
    if (target < 0 || target >= cfg.n)
        return;
    endResize();
    bool changed = current != target;
    current = target;
    previous = target != origin.ws ? origin.ws : origin.previous;
    if (changed) {
        layout();
        indicator(cfg.names[current]);
    }
    if (raise)
        raiseWindow(selected());
}
bool workspaceMoveOriginAndFollow(int target, WorkspaceOrigin origin) {
    if (target < 0 || target >= cfg.n || !origin.winID)
        return false;
    int idx = -1;
    for (int i = 0; i < n; i++)
        if (wins[i].desktop == activeDesktop && wins[i].pid == origin.pid && wins[i].id == origin.winID &&
            !wins[i].minimized) {
            idx = i;
            break;
        }
    if (idx < 0 || wins[idx].ws == target)
        return false;
    Window *w = &wins[idx];
    int from = w->ws;
    endResize();
    current = from;
    LayoutState before = beginEdit();
    removeLeaf(w);
    w->manualFrame = CGRectZero;
    w->masterRank = w->rank = 0;
    w->ws = target;
    if (spaces[from].focus == w->ax)
        spaces[from].focus = NULL;
    spaces[target].focus = w->ax;
    previous = origin.ws != target ? origin.ws : origin.previous;
    current = target;
    layout();
    indicator(cfg.names[current]);
    finishEdit(before, NULL, NULL);
    raiseWindow(idx);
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
            if (j != from && w->desktop == activeDesktop && w->ws == current && !w->minimized &&
                (!w->hidden || scrollMode()) && w->recent && (last < 0 || w->recent > wins[last].recent))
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
    if (!strcmp(cmd, "workspace-back-and-forth")) {
        switchTo(previous);
        return;
    }
    if (!strncmp(cmd, "workspace ", 10)) {
        int target = !strncmp(cmd + 10, "--wrap-around ", 14) ? adjacentOccupied(strstr(cmd, "prev") ? -1 : 1)
                                                              : resolveSpace(cmd + 10);
        switchTo(target);
        return;
    }
    Workspace *s = &spaces[current];
    // Neither operation consumes visibility or focus. Let layout prepare
    // the resulting tree once, after normalization.
    if (!strcmp(cmd, "balance-sizes") || !strcmp(cmd, "flatten-workspace-tree")) {
        if (*cmd == 'b')
            balance(&s->root);
        else
            flatten(&s->root);
        layout();
        return;
    }
    int i = selected();
    Window *w = i < 0 ? NULL : &wins[i];
    // AX callbacks can remove or minimize the last visible child before
    // the queued refresh runs. Navigation must see the current tree.
    if (s->initialized)
        prepare(&s->root, i);
    if (!strncmp(cmd, "move-workspace-to-monitor", 25)) {
        if (displayCount > 1)
            s->screen = (s->screen + 1) % displayCount;
    } else if (!strncmp(cmd, "layout ", 7))
        changeLayout(w, cmd + 7);
    else if (!w)
        return;
    else if (!strncmp(cmd, "move-node-to-workspace ", 23)) {
        int target = resolveSpace(cmd + 23);
        if (target < 0 || target == current)
            return;
        moveToSpace(w, target, false);
        return;
    } else if (!strncmp(cmd, "fullscreen", 10)) {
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
            if (j != i && wins[j].desktop == activeDesktop && wins[j].ws == current) {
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
    if (manualPlacement() && strcmp(cmd, "focus last") && strncmp(cmd, "workspace", 9) &&
        strncmp(cmd, "move-node-to-workspace ", 23) && strncmp(cmd, "mode ", 5) && strcmp(cmd, "reload-config"))
        return;
    if (!valid(&cfg, cmd))
        return;
    if (!manualPlacement() && strncmp(cmd, "focus ", 6) && strncmp(cmd, "workspace", 9) && strncmp(cmd, "mode ", 5) &&
        strcmp(cmd, "reload-config"))
        clearWorkspaceSnaps(current);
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
    if (!strncmp(cmd, "workspace", 9) || !strncmp(cmd, "focus ", 6) || !strncmp(cmd, "mode ", 5) ||
        !strcmp(cmd, "reload-config") || !strcmp(cmd, "close-all-windows-but-current")) {
        executeCommand(cmd);
        return;
    }
    LayoutState before = beginEdit();
    executeCommand(cmd);
    finishEdit(before, NULL, NULL);
}
