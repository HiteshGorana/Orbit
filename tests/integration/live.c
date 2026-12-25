#include <libproc.h>
#include <spawn.h>
extern char **environ;
// Isolate the real AX and Carbon command paths to our own disposable windows.
// Never install global hotkeys, enumerate other apps, or read the user's focus.
#include "orbit.h"
#include <assert.h>
// Keep service mode and reload isolated from the user's actual hotkeys.
static OSStatus registerTest(UInt32 code, UInt32 mods, EventHotKeyID key, EventTargetRef target, OptionBits flags,
                             EventHotKeyRef *ref) {
    (void)code;
    (void)mods;
    (void)key;
    (void)target;
    (void)flags;
    *ref = NULL;
    return noErr;
}
#define RegisterEventHotKey registerTest
#ifdef LATENCY
#include <time.h>
#include <stdatomic.h>
static int consumed;
static __attribute__((unused)) OSStatus countRemoval(EventQueueRef queue, EventRef e) {
    OSStatus status = RemoveEventFromQueue(queue, e);
    if (!status)
        consumed++;
    return status;
}
#define RemoveEventFromQueue countRemoval
static int positions, sizes, reads, layouts;
static uint64_t axTime;
static uint64_t now(void);
#include "../support/ax-profile.h"
#ifdef FRAMEWORKS
static bool omitWindows;
#endif
// Never route simulated snapping to another application's windows.
static AXUIElementRef snapFixture, snapHit;
static AXError fixtureHit(AXUIElementRef *hit) {
    if (!snapHit)
        return kAXErrorNoValue;
    *hit = CFRetain(snapHit);
    return kAXErrorSuccess;
}
#define AXUIElementCopyElementAtPosition(sys, x, y, hit) ((void)(x), (void)(y), fixtureHit(hit))
static AXError timedRead(AXUIElementRef ax, CFStringRef key, CFTypeRef *v) {
#ifdef FRAMEWORKS
    if (omitWindows && CFEqual(key, kAXWindowsAttribute)) {
        *v = CFArrayCreate(NULL, NULL, 0, NULL);
        return kAXErrorSuccess;
    }
#endif
    if (snapFixture && (CFEqual(key, kAXFocusedApplicationAttribute) || CFEqual(key, kAXFocusedWindowAttribute))) {
        *v = CFRetain(snapFixture);
        return kAXErrorSuccess;
    }
    reads++;
    uint64_t t = now();
    AXError result = AXUIElementCopyAttributeValue(ax, key, v);
    uint64_t elapsed = now() - t;
    axTime += elapsed;
    sampleAX(__func__, key, elapsed);
    return result;
}
static AXError timedWrite(AXUIElementRef ax, CFStringRef key, CFTypeRef v) {
    positions += CFEqual(key, kAXPositionAttribute);
    sizes += CFEqual(key, kAXSizeAttribute);
    uint64_t t = now();
    AXError result = AXUIElementSetAttributeValue(ax, key, v);
    uint64_t elapsed = now() - t;
    axTime += elapsed;
    sampleAX(__func__, key, elapsed);
    return result;
}
#define AXUIElementCopyAttributeValue timedRead
#define AXUIElementSetAttributeValue timedWrite
#include <sys/resource.h>
// Count explicit manager calls separately from framework-internal allocations.
static struct Costs {
    unsigned alloc, zero, grow, release;
} costs;
#define malloc(...) (costs.alloc++, malloc(__VA_ARGS__))
#define calloc(...) (costs.zero++, calloc(__VA_ARGS__))
#define realloc(...) (costs.grow++, realloc(__VA_ARGS__))
static void countFree(void *p) {
    costs.release += p != NULL;
    free(p);
}
#define free countFree
#include "tiling/tree.c"
#include "recovery.c"
#endif
#define main managerMain
#include "main.c"
#undef main
#ifdef LATENCY
#define screens(out) (layouts++, screens(out))
#endif
#include "tiling/windows.c"
#ifdef LATENCY
#undef malloc
#undef calloc
#undef realloc
#undef free
#endif
#include <assert.h>
#include <sys/wait.h>
static int fixtureCount(void) {
#ifdef LATENCY
    if (getenv("ORBIT_THROW_REVIEW"))
        return 1;
    if (getenv("ORBIT_MASTER_REVIEW")) {
        const char *windows = getenv("ORBIT_MASTER_WINDOWS");
        if (!windows)
            return 4;
        int count = atoi(windows);
        assert(count >= 6 && count <= 10);
        return count;
    }
    const char *value = getenv("ORBIT_SCROLL_WINDOWS");
    if (value && getenv("ORBIT_SCROLL_LATENCY")) {
        int count = atoi(value);
        assert(count == 1 || count == 3 || count == 5 || count == 10 || count == 20 || count == 50);
        return count;
    }
#endif
    return 3;
}
// First size measured from a disposable TextEdit document. Larger floors force overflow.
static const CGSize reviewMinimum[] = {{115, 46}, {340, 200}, {380, 220}, {420, 240}};
static void fixture(void) {
    ONE(BOOL, app, "setActivationPolicy:", long,
        (getenv("ORBIT_STASH_REVIEW") || getenv("ORBIT_THROW_REVIEW")) ? 0 : 1);
    void (^createWindow)(int) = ^(int i) {
      id win = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
          GET(CLS("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
          CGRectMake(140 + 20 * i, 200, 320, 240), 15, 2, NO);
      ONE(void, win, "setTitle:", id, STR("Orbit isolated window test"));
      if (getenv("ORBIT_MASTER_REVIEW") || getenv("ORBIT_STASH_REVIEW") || getenv("ORBIT_THROW_REVIEW")) {
          if (getenv("ORBIT_MASTER_WINDOWS"))
              ONE(void, win, "setMinSize:", CGSize, reviewMinimum[i % 4]);
          const char *titles[] = {"Editor", "Documentation", "Terminal", "Notes"};
          ONE(void, win, "setTitle:", id, STR(titles[i % 4]));
          ONE(void, win, "setLevel:", long, 4);
          ONE(void, win, "setBackgroundColor:", id, i % 2 ? clipRgba(.88, .91, .97, 1) : clipRgba(.12, .16, .24, 1));
          id label = panelLabel(GET(win, "contentView"), STR(titles[i % 4]), CGRectMake(24, 24, 220, 32),
                                i % 2 ? GET(CLS("NSColor"), "blackColor") : GET(CLS("NSColor"), "whiteColor"), 22);
          ONE(void, label, "setAutoresizingMask:", unsigned long, 2 | 8);
      } else
          ONE(void, win, "setAlphaValue:", double, 0.01);
      ONE(void, win, "orderFront:", id, NULL);
    };
    for (int i = 0; i < fixtureCount(); i++)
        createWindow(i);
    signal(SIGUSR1, SIG_IGN);
    dispatch_source_t source =
        dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGUSR1, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(source, ^{
      static int next = 3;
      int count = next == 3 ? 1 : 6;
      while (count--)
          createWindow(next++);
    });
    dispatch_resume(source);
    MSG(void, app, "run");
}
#include "../support/shortcut_queue.h"

static void pump(void) {
    for (int i = 0; i < 15; i++)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.03, false);
}
static void validateFixture(pid_t pid) {
    char testPath[PROC_PIDPATHINFO_MAXSIZE], targetPath[PROC_PIDPATHINFO_MAXSIZE];
    struct proc_bsdinfo info;
    assert(proc_pidpath(pid, targetPath, sizeof targetPath) > 0 &&
           proc_pidpath(getpid(), testPath, sizeof testPath) > 0);
    assert(!strcmp(testPath, targetPath) && proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, sizeof info) == sizeof info &&
           info.pbi_ppid == (unsigned)getppid());
}
#ifdef LATENCY
#include "../performance/latency.c"
#endif
// Simulate an application restoring its own smaller size after Orbit tiled it.
static void shrinkWindow(Window *w) {
    CGSize smaller = w->last.size;
    smaller.height = round(smaller.height / 2);
    AXValueRef value = AXValueCreate(kAXValueCGSizeType, &smaller);
    assert(!AXUIElementSetAttributeValue(w->ax, kAXSizeAttribute, value));
    CFRelease(value);
    CGRect actual;
    assert(frame(w->ax, &actual) && actual.size.height < w->last.size.height);
}
static CFArrayRef missingOwner(int connectionID, int mask, CFArrayRef ids) {
    (void)connectionID;
    (void)mask;
    (void)ids;
    return NULL;
}
static void exercise(pid_t pid, bool lifecycle) {
    validateFixture(pid);
    assert(startRecovery(stop));
    startDesktops();
    AXObserverRef observer;
    assert(!AXObserverCreate(pid, event, &observer));
    if (!lifecycle) {
        // Fill the worker with records for the windowless test manager.
        // The fixture needs three free slots and must survive a second discard.
        for (int i = 1; i <= WINDOWS; i++)
            assert(remember(getpid(), i, CGRectMake(0, 0, 100, 100)));
        discardProcess(getpid());
        CFArrayRef (*lookup)(int, int, CFArrayRef) = windowSpaces;
        windowSpaces = missingOwner;
        assert(scan(pid, observer).retryDesktop && !n);
        windowSpaces = lookup;
        assert(!scan(pid, observer).retryDesktop);
        fprintf(stderr, "Missing desktop ownership deferred registration until rediscovery\n");
        discardProcess(getpid());
    } else {
        observe(pid);
        pump();
    }
    fprintf(stderr, "AX windows: %d\n", n);
    assert(n == 3);
    layout();
    if (lifecycle) {
        observe(pid);
        pump();
        assert(nw == 1);
        CGRect expected = wins[1].last, observed;
        assert(!kill(pid, SIGSTOP));
        usleep(50000);
        double start = CFAbsoluteTimeGetCurrent();
        bool replied = frame(wins[1].ax, &observed);
        double elapsed = CFAbsoluteTimeGetCurrent() - start;
        bool mini;
        start = CFAbsoluteTimeGetCurrent();
        bool discovered = discover(wins[1].ax, &observed, &mini);
        double batchElapsed = CFAbsoluteTimeGetCurrent() - start;
        assert(!kill(pid, SIGCONT));
        fprintf(stderr, "Suspended fixture AX batch took %.3fs\n", batchElapsed);
        assert(!discovered && batchElapsed < 1.0);
        fprintf(stderr, "Suspended fixture AX read took %.3fs\n", elapsed);
        assert(!replied && elapsed < 1.0);
        pump();
        assert(frame(wins[1].ax, &observed));
        shrinkWindow(&wins[1]);
        pump();
        assert(frame(wins[1].ax, &observed));
        fprintf(stderr, "Tiled height after external resize: %.0f (expected %.0f)\n", observed.size.height,
                expected.size.height);
        assert(CGRectEqualToRect(observed, expected));
        assert(!wins[1].corrected && !checkPending);
        shrinkWindow(&wins[1]);
        pump();
        assert(frame(wins[1].ax, &observed) && CGRectEqualToRect(observed, expected));
        assert(!checkPending);
        setTilingPaused(true);
        shrinkWindow(&wins[1]);
        pump();
        assert(frame(wins[1].ax, &observed) && observed.size.height < expected.size.height);
        CGRect manual = observed, neighbour;
        assert(frame(wins[0].ax, &neighbour));
        CGRect visible = displays[spaces[current].screen];
        // The starter layout has no vertical outer gaps. Use the verified tile height
        // when AppKit reserves one extra point at the bottom of the display.
        assert(expected.size.height == visible.size.height || expected.size.height + 1 == visible.size.height);
        visible.size.height = expected.size.height;
        for (int k = 0; k <= ManualRightThird; k++) {
            if (k == ManualRestore)
                continue;
            CGRect target = manualTarget(k, manual, visible);
            snapWindow(wins[1].ax, k, CGRectZero, CGRectZero);
            pump();
            assert(frame(wins[1].ax, &observed));
            if (!CGRectEqualToRect(observed, target))
                fprintf(stderr, "Manual %d observed %g %g %g %g target %g %g %g %g\n", k, observed.origin.x,
                        observed.origin.y, observed.size.width, observed.size.height, target.origin.x, target.origin.y,
                        target.size.width, target.size.height);
            assert(CGRectEqualToRect(observed, target));
            assert(frame(wins[0].ax, &observed) && CGRectEqualToRect(observed, neighbour));
            snapWindow(wins[1].ax, ManualRestore, CGRectZero, CGRectZero);
            pump();
            assert(frame(wins[1].ax, &observed) && CGRectEqualToRect(observed, manual));
        }
        fprintf(stderr, "Manual placements, resizing and restore preserved adjacent window\n");
        switchTo(1);
        switchTo(0);
        pump();
        assert(frame(wins[1].ax, &observed) && CGRectEqualToRect(observed, manual));
        switchTo(1);
        setTilingPaused(false);
        setTilingPaused(true);
        switchTo(0);
        pump();
        assert(frame(wins[1].ax, &observed) && CGRectEqualToRect(observed, manual));
        fprintf(stderr, "Parked manual frame survived resume and pause on another workspace\n");
        setTilingPaused(false);
        pump();
        assert(frame(wins[1].ax, &observed) && CGRectEqualToRect(observed, expected));
        fprintf(stderr, "Paused manual resize, workspace round trip and resume passed\n");
        raiseWindow(1);
        command("layout floating");
        shrinkWindow(&wins[1]);
        pump();
        assert(frame(wins[1].ax, &observed) && observed.size.height < wins[1].last.size.height);
        command("layout tiling");
        fprintf(stderr, "Repeated tile correction and manual floating resize passed\n");
        raiseWindow(0);
        command("split opposite");
        kill(pid, SIGUSR1);
        pump();
        assert(n == 4);
        assert(wins[3].leaf->parent == wins[0].leaf->parent);
        raiseWindow(0);
        CGRect oldFrame, newFrame;
        assert(frame(wins[0].ax, &oldFrame));
        bool vertical = wins[0].leaf->parent->vertical;
        command("resize smart +50");
        assert(frame(wins[0].ax, &newFrame));
        assert(vertical ? newFrame.size.height == oldFrame.size.height + 50
                        : newFrame.size.width == oldFrame.size.width + 50);
        int slot = cfg.count;
        assert(slot < KEYS);
        cfg.binds[cfg.count++] = (Binding){.count = 1, .cmd = {"resize smart +50"}};
        checkBinding(slot); // Repeat while the key is held.
        EventRef release;
        assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyReleased, 0, 0, &release));
        assert(!hotkey(NULL, release, NULL));
        ReleaseEvent(release);
        checkBinding(slot); // A new press is a separate edit.
        cfg.count--;
        checkBinding(KEYS);
        assert(frame(wins[0].ax, &observed) && (vertical ? observed.size.height == oldFrame.size.height + 100
                                                         : observed.size.width == oldFrame.size.width + 100));
        checkBinding(KEYS);
        assert(frame(wins[0].ax, &observed) && CGRectEqualToRect(observed, oldFrame));
        checkBinding(KEYS + 1);
        assert(frame(wins[0].ax, &observed) && !CGRectEqualToRect(observed, oldFrame));
        fprintf(stderr, "Held and separate resizes, undo and redo passed\n");
        command("swap dfs-next");
        assert(wins[0].leaf->prev == wins[3].leaf);
        command("layout floating");
        command("fullscreen on");
        command("fullscreen off");
        assert(frame(wins[0].ax, &newFrame) && CGRectEqualToRect(newFrame, wins[0].floatingFrame));
        command("layout tiling");
        command("flatten-workspace-tree");
        fprintf(stderr, "Live nested split, +50 resize, swap and floating fullscreen restore passed\n");
        fprintf(stderr, "Window creation observed\n");
        assert(!AXUIElementSetAttributeValue(wins[2].ax, kAXMinimizedAttribute, kCFBooleanTrue));
        pump();
        assert(wins[2].minimized);
        switchTo(1);
        switchTo(0);
        assert(eq(wins[2].ax, kAXMinimizedAttribute, kCFBooleanTrue));
        assert(!AXUIElementSetAttributeValue(wins[2].ax, kAXMinimizedAttribute, kCFBooleanFalse));
        pump();
        assert(!wins[2].minimized);
        int closeIndex = -1, count = 0;
        for (int i = 0; i < cfg.count; i++) {
            Binding b = cfg.binds[i];
            if (!strncmp(b.cmd[0], "workspace ", 10) && !strstr(b.cmd[0], "--"))
                continue;
            if (!strncmp(b.cmd[0], "move-node-to-workspace ", 23))
                continue;
            if (!strcmp(b.cmd[0], "close-all-windows-but-current")) {
                closeIndex = i;
                continue;
            }
            if (current != 0)
                switchTo(0);
            checkBinding(i);
            count++;
        }
        assert(closeIndex >= 0);
        switchTo(0);
        assert(!kill(pid, SIGUSR1));
        for (int k = 0; k < 4 && n < 10; k++)
            pump();
        assert(n == 10);
        checkBinding(closeIndex);
        pump();
        fprintf(stderr, "Additional commands dispatched: %d, windows after close: %d\n", count + 1, n);
        assert(n == 1);
        restore();
        assert(!kill(pid, SIGKILL));
        pump();
        assert(!n && !nw);
        return;
    }
    for (int i = 0; i < cfg.count; i++) {
        Binding *b = &cfg.binds[i];
        if (strcmp(b->mode, "main") || strncmp(b->cmd[0], "workspace ", 10) || strstr(b->cmd[0], "--"))
            continue;
        checkBinding(i);
        assert(current == space(&cfg, b->cmd[0] + 10));
        CGRect actual;
        assert(frame(wins[0].ax, &actual));
        assert(!eq(wins[0].ax, kAXMinimizedAttribute, kCFBooleanTrue));
        if (current != 0)
            assert(CGRectGetMinX(actual) >= CGRectGetMaxX(displays[0]) - 2);
    }
    command("workspace 1");
    for (int i = 0; i < cfg.count; i++) {
        Binding *b = &cfg.binds[i];
        if (strcmp(b->mode, "main") || strncmp(b->cmd[0], "move-node-to-workspace ", 23))
            continue;
        int target = space(&cfg, b->cmd[0] + 23);
        int src = selected();
        assert(src >= 0);
        checkBinding(i);
        assert(wins[src].ws == target);
        switchTo(target);
        command("move-node-to-workspace 1");
        switchTo(0);
    }
    raiseWindow(1);
    for (int i = 0; i < 50; i++) {
        switchTo(1);
        switchTo(0);
        assert(selected() == 1);
    }
    for (int i = 0; i < n; i++) {
        CGRect actual;
        assert(frame(wins[i].ax, &actual) && CGRectEqualToRect(actual, wins[i].last));
    }
    fprintf(stderr, "100 rapid switches passed.\n");
    fprintf(stderr, "Number bindings passed. Simulating abrupt exit.\n");
    command("workspace 2");
    kill(getpid(), SIGKILL);
}
#ifdef FRAMEWORKS
#include "frameworks/check.c"
#else
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--recovery-worker"))
        return recoveryWorker();
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    if (argc == 2 && !strcmp(argv[1], "--fixture")) {
        fixture();
        MSG(void, pool, "drain");
        return 0;
    }
#ifdef LATENCY
    if (argc == 3 && !strcmp(argv[1], "--latency")) {
        if (getenv("ORBIT_THROW_REVIEW")) {
            benchmarkThrow(atoi(argv[2]));
            return 0;
        }
        if (getenv("ORBIT_MANAGEMENT_REVIEW")) {
            pid_t pid = atoi(argv[2]);
            validateFixture(pid);
            benchmarkManagement(pid);
            MSG(void, pool, "drain");
            return 0;
        }
        if (getenv("ORBIT_STASH_REVIEW")) {
            benchmarkStash(atoi(argv[2]));
            return 0;
        }
        benchmark(atoi(argv[2]));
        return 1;
    }
#endif
    if (argc == 3 && (!strcmp(argv[1], "--save") || !strcmp(argv[1], "--resume"))) {
        pid_t pid = atoi(argv[2]);
        validateFixture(pid);
        assert(load("tests/fixtures/example.toml", &cfg) && startRecovery(stop));
        startDesktops();
        bool resume = !strcmp(argv[1], "--resume");
        if (resume)
            beginSession();
        observe(pid);
        pump();
        assert(n == 3);
        if (!resume) {
            moveToSpace(&wins[0], 1, false);
            Node *root = &spaces[0].root;
            root->first->weight = 2;
            root->last->weight = 1;
            layout();
            switchTo(1);
            finishSession();
        } else {
            assert(current == 1 && spaces[1].root.first && selected() >= 0);
            Node *root = &spaces[0].root;
            assert(root->first && root->first->next == root->last && root->first->weight == 2 &&
                   root->last->weight == 1 && spaces[1].root.first == spaces[1].root.last);
            switchTo(0);
            pump();
            CGRect left, right;
            assert(frame(wins[root->first->index].ax, &left) && frame(wins[root->last->index].ax, &right));
            assert(fabs(left.size.width - 2 * right.size.width) <= 2);
            restore();
            CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
        }
        return 0;
    }
    if (argc == 3 && (!strcmp(argv[1], "--exercise") || !strcmp(argv[1], "--lifecycle"))) {
        checkQueueOrder();
        // Exercise only the shipped bindings, including when a command triggers reload.
        useStarter = true;
        assert(load(NULL, &cfg));
        exercise(atoi(argv[2]), !strcmp(argv[1], "--lifecycle"));
        return 0;
    }
    pid_t child;
    assert(!posix_spawn(&child, argv[0], NULL, NULL, (char *[]){argv[0], "--fixture", NULL}, environ));
    AXUIElementRef target = AXUIElementCreateApplication(child);
    CFArrayRef list = NULL;
    for (int i = 0; i < 50; i++) {
        usleep(100000);
        list = readAttr(target, kAXWindowsAttribute);
        if (list && CFArrayGetCount(list) == fixtureCount())
            break;
        if (list)
            CFRelease(list);
        list = NULL;
    }
    if (!list) {
        kill(child, SIGKILL);
        fprintf(stderr, "Fixture not accessible\n");
        return 1;
    }
    CGRect before[3];
#ifndef LATENCY
    for (int i = 0; i < 3; i++)
        assert(frame(CFArrayGetValueAtIndex(list, i), &before[i]));
#else
    CFRelease(list);
    CFRelease(target);
#endif
    char pid[32];
    snprintf(pid, sizeof pid, "%d", child);
    pid_t manager;
#ifdef LATENCY
    assert(!posix_spawn(&manager, argv[0], NULL, NULL, (char *[]){argv[0], "--latency", pid, NULL}, environ));
    int result;
    assert(waitpid(manager, &result, 0) == manager);
    kill(child, SIGKILL);
    waitpid(child, NULL, 0);
    // Keep appearance and Unicode font setup out of the measured process.
    checkIndicator();
    return !WIFEXITED(result) || WEXITSTATUS(result);
#endif
    for (int pass = 0; pass < 2; pass++) {
        int result;
        char *mode = pass ? "--resume" : "--save";
        if (posix_spawn(&manager, argv[0], NULL, NULL, (char *[]){argv[0], mode, pid, NULL}, environ) ||
            waitpid(manager, &result, 0) != manager || !WIFEXITED(result) || WEXITSTATUS(result)) {
            kill(child, SIGKILL);
            waitpid(child, NULL, 0);
            return 1;
        }
    }
    puts("Clean manager restart restored workspace and 2:1 window widths");
    if (argc == 2 && !strcmp(argv[1], "--restart-only")) {
        kill(child, SIGKILL);
        waitpid(child, NULL, 0);
        return 0;
    }
    assert(!posix_spawn(&manager, argv[0], NULL, NULL, (char *[]){argv[0], "--exercise", pid, NULL}, environ));
    int status;
    waitpid(manager, &status, 0);
    bool ok = false;
    for (int k = 0; k < 40; k++) {
        usleep(100000);
        ok = true;
        for (int i = 0; i < 3; i++) {
            CGRect now;
            if (!frame(CFArrayGetValueAtIndex(list, i), &now) || !CGRectEqualToRect(now, before[i]))
                ok = false;
        }
        if (ok)
            break;
    }
    if (ok && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL) {
        puts("All three fixture frames restored after SIGKILL");
        assert(!posix_spawn(&manager, argv[0], NULL, NULL, (char *[]){argv[0], "--lifecycle", pid, NULL}, environ));
        waitpid(manager, &status, 0);
        ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    } else
        ok = false;
    kill(child, SIGKILL);
    waitpid(child, NULL, 0);
    if (!ok)
        return 1;
}
#endif
