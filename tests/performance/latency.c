#include <sys/stat.h>
// Included by live.c only for the latency target. All events stay in this app.
enum { warmup = 20, samples = 300 };
static int iteration, workload;
static uint64_t posted, entered, handled, handlerAX;
static double timings[4][samples];
static CFArrayRef ids;

static uint64_t now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static int compare(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static void printCalls(void) {
    for (int i = 0; i < used; i++) {
        Series *s = &calls[i];
        char key[96] = "";
        if (s->key)
            assert(CFStringGetCString(s->key, key, sizeof key, kCFStringEncodingUTF8));
        int count = s->count;
        qsort(s->us, count, sizeof(double), compare);
        printf("%s %s %d %.3f %.3f %.3f us\n", s->op, key, count, s->us[(count - 1) / 2], s->us[(95 * count - 1) / 100],
               s->us[(99 * count - 1) / 100]);
    }
    used = 0;
}
static void profileFixture(pid_t pid) {
    puts("AX operation, attribute, count, p50, p95, p99 (microseconds)");
    Record records[3];
    AXUIElementRef system = AXUIElementCreateSystemWide();
    AXUIElementRef target = AXUIElementCreateApplication(pid);
    for (int i = 0; i < samples; i++) {
        assert(AXIsProcessTrustedWithOptions(NULL));
        configureAX();
        CFTypeRef front = readAttr(system, kAXFocusedApplicationAttribute);
        if (front)
            CFRelease(front);
        CFTypeRef focus = readAttr(target, kAXFocusedWindowAttribute);
        if (focus)
            CFRelease(focus);
    }
    CFRelease(target);
    CFRelease(system);
    printCalls();
    for (int i = 0; i < samples; i++) {
        observe(pid);
        uint64_t t = now();
        scan(pid, watches[0].observer);
        sampleAX("scan", NULL, now() - t);
        assert(n == 3);
        for (int j = 0; j < n; j++)
            records[j] = (Record){pid, wins[j].id, wins[j].original};
        forget(pid);
    }
    printCalls();
    for (int i = 0; i < samples; i++) {
        uint64_t t = now();
        recover(records, 3);
        sampleAX("recover", NULL, now() - t);
    }
    printCalls();
}
static double startCPU;
static double cpu(struct rusage r) {
    return 1000.0 * (r.ru_utime.tv_sec + r.ru_stime.tv_sec) + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1000.0;
}
static void startProfile(void) {
    struct rusage r;
    assert(!getrusage(RUSAGE_SELF, &r));
    startCPU = cpu(r);
    costs = (struct Costs){0};
    used = positions = sizes = reads = layouts = 0;
}
static void report(void) {
    struct rusage r;
    assert(!getrusage(RUSAGE_SELF, &r));
    printf("CPU %.3f ms peak RSS %ld KiB malloc %u calloc %u realloc %u free %u\n", cpu(r) - startCPU,
           r.ru_maxrss / 1024, costs.alloc, costs.zero, costs.grow, costs.release);
    const char *stage[] = {"queue", "handler", "AX attrs", workload >= 2 ? "completion" : "end-to-end"};
    printf("%s (%d events)\n", workload == 1 ? "move and follow" : "resize", samples);
    for (int i = 0; i < 4; i++) {
        double *row = timings[i];
        qsort(row, samples, sizeof *row, compare);
        printf("%-12s p50 %.3f p95 %.3f p99 %.3f ms\n", stage[i], row[samples / 2 - 1], row[samples * 95 / 100 - 1],
               row[samples * 99 / 100 - 1]);
    }
    printf("layouts %d position %d size %d reads %d\n", layouts, positions, sizes, reads);
    printCalls();
    fflush(stdout);
}
static bool matches(void) {
    CFArrayRef list = CGWindowListCreateDescriptionFromArray(ids);
    assert(list);
    int matched = 0;
    for (CFIndex i = 0; i < CFArrayGetCount(list); i++) {
        CFDictionaryRef d = CFArrayGetValueAtIndex(list, i);
        CGWindowID wid;
        CGRect actual;
        assert(CFNumberGetValue(CFDictionaryGetValue(d, kCGWindowNumber), kCFNumberSInt32Type, &wid));
        assert(CGRectMakeWithDictionaryRepresentation(CFDictionaryGetValue(d, kCGWindowBounds), &actual));
        for (int j = 0; j < n; j++) {
            Window *w = &wins[j];
            if (w->id != wid)
                continue;
            // AppKit keeps the title bar above the bottom edge, so
            // parked windows need only reach the right edge.
            if (w->hidden ? actual.origin.x == w->parked.x : CGRectEqualToRect(w->last, actual))
                matched++;
        }
    }
    CFRelease(list);
    return matched == 3;
}
// A separate producer keeps posting even while the main thread is in AX.
static _Atomic uint64_t sent[samples];
static double initialWidth;
static int peak, batches, probes;
static uint64_t worstProbe;
static void flood(void) {
    worstProbe = probes = 0;
    iteration = peak = batches = 0;
    startProfile();
    initialWidth = wins[0].last.size.width;
    int group = workload == 2 ? 1 : 12;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      for (int i = 0; i < samples; i++) {
          if (i && i % group == 0)
              usleep(group == 1 ? 5000 : 50000);
          EventRef e;
          assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, GetCurrentEventTime(), 0, &e));
          EventHotKeyID key = {0x41455243, (i / 3) & 1};
          assert(!SetEventParameter(e, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
          if (i % 12 == 5) {
              uint64_t t = now();
              dispatch_async(dispatch_get_main_queue(), ^{
                uint64_t delay = now() - t;
                if (delay > worstProbe)
                    worstProbe = delay;
                probes++;
              });
          }
          sent[i] = now();
          assert(!PostEventToQueue(GetMainEventQueue(), e, kEventPriorityStandard));
          ReleaseEvent(e);
      }
    });
}
static void finishFlood(void) {
    if (!matches()) {
        assert(now() - sent[samples - 1] < NSEC_PER_SEC);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          finishFlood();
        });
        return;
    }
    printf("main queue probes %d/%d worst %.3f ms\n", probes, samples / 12, worstProbe / 1e6);
    assert(probes == samples / 12);
    printf("%s batches %d peak queued %d final bounds %.3f ms\n", workload == 2 ? "sustained" : "burst", batches, peak,
           (now() - sent[samples - 1]) / 1e6);
    report();
    if (++workload == 3)
        flood();
    else {
        // Replay the notification path on the fixture's current desktop.
        // Include the queued refresh without switching the user's desktop.
        startDesktops();
        if (activeSpace) {
            double elapsed[samples];
            pending = true;
            for (int i = -warmup; i < samples; i++) {
                uint64_t start = now();
                desktopChanged();
                refresh();
                if (i >= 0)
                    elapsed[i] = (now() - start) / 1e6;
                else if (i == -1)
                    used = 0;
            }
            pending = false;
            qsort(elapsed, samples, sizeof *elapsed, compare);
            printf("Desktop notification replay p50 %.3f p95 %.3f p99 %.3f ms\n", elapsed[149], elapsed[284],
                   elapsed[296]);
            printCalls();
        }
        restore();
        exit(0);
    }
}
static void postNext(void) {
    if (!iteration)
        startProfile();
    EventRef event;
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, GetCurrentEventTime(), 0, &event));
    EventHotKeyID key = {0x41455243, 2 * workload + (iteration & 1)};
    assert(!SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    posted = now();
    assert(!PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard));
    ReleaseEvent(event);
}
static void settle(void) {
    if (!matches()) {
        assert(now() - posted < NSEC_PER_SEC);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          settle();
        });
        return;
    }
    uint64_t end = now();
    if (iteration >= 0) {
        timings[0][iteration] = (entered - posted) / 1e6;
        timings[1][iteration] = (handled - entered) / 1e6;
        timings[2][iteration] = handlerAX / 1e6;
        timings[3][iteration] = (end - posted) / 1e6;
    }
    if (++iteration == samples) {
        report();
        if (++workload == 2) {
            flood();
            return;
        }
        iteration = -warmup;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      postNext();
    });
}
static OSStatus measure(EventHandlerCallRef h, EventRef event, void *ctx) {
    // Keep resize samples on the same tile despite external focus notifications.
    if (workload != 1 && selected() != 0)
        recordFocus(0);
    double width = wins[0].last.size.width;
    axTime = 0;
    consumed = 1;
    entered = now();
    if (workload >= 2) {
        int depth = GetNumEventsInQueue(GetMainEventQueue());
        if (depth > peak)
            peak = depth;
    }
    OSStatus status = hotkey(h, event, ctx);
    handled = now();
    assert(!status && n == 3);
    if (workload >= 2) {
        batches++;
        assert(consumed <= 8 && iteration + consumed <= samples);
        for (int j = 0; j < consumed; j++, iteration++) {
            uint64_t start = sent[iteration];
            assert(start && start <= handled);
            timings[0][iteration] = (entered > start ? entered - start : 0) / 1e6;
            timings[1][iteration] = (handled - entered) / 1e6;
            timings[2][iteration] = axTime / 1e6;
            timings[3][iteration] = (handled - start) / 1e6;
        }
        assert(wins[0].last.size.width == initialWidth + 12 * (3 - abs(iteration % 6 - 3)));
        if (iteration == samples)
            dispatch_async(dispatch_get_main_queue(), ^{
              finishFlood();
            });
        return noErr;
    }
    if (workload)
        assert(current == !(iteration & 1) && selected() == 0);
    else
        assert(wins[0].last.size.width == width + ((iteration & 1) ? -12 : 12));
    handlerAX = axTime;
    settle();
    return noErr;
}
static void checkIndicator(void) {
    assert(load("tests/fixtures/latency.toml", &cfg));
    menu();
    id button = GET(item, "button"), originalMenu = GET(item, "menu");
    assert(button && originalMenu);
    id icon = GET(button, "image");
    assert(icon && MSG(long, button, "imagePosition") == 2);
    CGSize size = MSG(CGSize, icon, "size");
    assert(size.width == 14 && size.height == 14);
    const struct {
        const char *name;
        bool fixed;
    } cases[] = {{"dev", true}, {"Dev", true}, {"development", false}, {"1", true},     {"2", true}, {"9", true},
                 {"1", true},   {"1", true},   {"10", false},          {"仕事", false}, {"1", true}};
    double widest = 0;
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        indicator(cases[i].name);
        const char *expected = i < 2 ? "D" : cases[i].name;
        assert(ONE(BOOL, GET(button, "title"), "isEqualToString:", id, STR(expected)));
        assert(ONE(BOOL, GET(button, "accessibilityLabel"), "isEqualToString:", id, STR(expected)));
        assert(GET(item, "menu") == originalMenu && GET(button, "image") == icon);
        double width = rect(button, "frame").size.width;
        assert(width >= MSG(CGSize, button, "intrinsicContentSize").width);
        if (cases[i].fixed) {
            assert(MSG(double, item, "length") > 0);
            assert(width >= widest);
            widest = width;
        } else {
            assert(MSG(double, item, "length") == -1.);
        }
    }
    indicator(cfg.names[current]);
    Binding saved = cfg.binds[0];
    cfg.binds[0] = (Binding){.count = 3, .cmd = {"workspace 2", "workspace 1", "workspace 2"}};
    checkBinding(0);
    assert(current == 1 && ONE(BOOL, GET(button, "title"), "isEqualToString:", id, STR("2")));
    cfg.binds[0].count = 2;
    checkBinding(0);
    assert(current == 0 && ONE(BOOL, GET(button, "title"), "isEqualToString:", id, STR("1")));
    cfg.binds[0] = saved;
}
#include <sys/resource.h>
#include "scroll_profile.h"
static void benchmarkScroll(void) {
    if (getenv("ORBIT_SCROLL_PROFILE"))
        scrollProfile();
    if (displayCount != 1) {
        fprintf(stderr, "Scroll requires one display\n");
        restore();
        exit(1);
    }
    scrollMotion = uiMotionEnabled;
    scrollMap = showWindowMap;
    command("scroll center");
    enum { steps = 60 };
    double completion[steps], handler[steps];
    uint64_t start = now();
    clock_t cpu = clock();
    for (int j = 0; j < steps; j++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        uint64_t begin = now();
        command(j % 2 ? "focus left" : "focus right");
        handler[j] = (now() - begin) / 1e6;
        while (strip.began && now() - begin < NSEC_PER_SEC)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .002, false);
        if (strip.began || selected() != !(j % 2))
            fprintf(stderr, "step=%d sel=%d began=%llu pending=%d off=%g target=%g mode=%d count=%d ranks=%d/%d/%d\n",
                    j, selected(), strip.began, strip.pending, spaces[current].offset, strip.target, scrollMode(), n,
                    wins[0].rank, wins[1].rank, wins[2].rank);
        assert(!strip.began && selected() == !(j % 2));
        CGRect actual;
        assert(frame(wins[selected()].ax, &actual));
        assert(fabs(CGRectGetMidX(actual) - CGRectGetMidX(strip.area)) <= 2);
        completion[j] = (now() - begin) / 1e6;
        MSG(void, pool, "drain");
    }
    double busy = (double)(clock() - cpu) / CLOCKS_PER_SEC;
    double seconds = (now() - start) / 1e9;
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    printf("Scroll %d steps, %.1f%% CPU, peak RSS %.2f MiB\n", steps, 100 * busy / seconds, usage.ru_maxrss / 1048576.);
    for (int k = 0; k < 2; k++) {
        double *v = k ? completion : handler;
        qsort(v, steps, sizeof *v, compare);
        printf("%s p50 %.2f p95 %.2f p99 %.2f ms\n", k ? "AX completion" : "command", v[29], v[56], v[59]);
    }
    for (int j = 0; j < 12; j++)
        command(j % 2 ? "focus left" : "focus right");
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.5, false);
    assert(selected() == 0 && !strip.pending && !strip.began && !windowMap.expires);
    cpu = clock();
    start = now();
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 3, false);
    busy = (double)(clock() - cpu) / CLOCKS_PER_SEC;
    printf("Scroll idle CPU %.3f%%\n", 100 * busy / ((now() - start) / 1e9));
    stripStop();
    restore();
    exit(0);
}
static void captureMaster(const char *name) {
    pump();
    CGRect r = displays[0];
    char cmd[256];
    snprintf(cmd, sizeof cmd, "/usr/sbin/screencapture -x -R%.0f,%.0f,%.0f,%.0f build/master-%s.png", r.origin.x,
             r.origin.y, r.size.width, r.size.height, name);
    assert(!system(cmd));
}

static void masterOverflow(void) {
    assert(displayCount == 1 && n == fixtureCount());
    cfg.x = cfg.y = 6;
    recordFocus(0);
    CGSize floors[WINDOWS];
    for (int i = 0; i < n; i++) {
        CFStringRef title = readAttr(wins[i].ax, kAXTitleAttribute);
        assert(title);
        int slot = CFEqual(title, CFSTR("Editor"))          ? 0
                   : CFEqual(title, CFSTR("Documentation")) ? 1
                   : CFEqual(title, CFSTR("Terminal"))      ? 2
                                                            : 3;
        floors[i] = reviewMinimum[slot];
        CFRelease(title);
    }
    const CGSize workAreas[] = {{1280, 720}, {1440, 840}};
    for (int k = 0; k < 2; k++) {
        CGRect area = {displays[0].origin, workAreas[k]};
        cfg.right = displays[0].size.width - area.size.width;
        cfg.bottom = displays[0].size.height - area.size.height;
        assert(cfg.right >= 0 && cfg.bottom >= 0);
        for (int side = 0; side < MasterCount; side++) {
            setMasterLayout(current, side);
            pump();
            int learned = 0;
            for (int j = 0; j < n; j++) {
                CGRect actual;
                assert(frame(wins[j].ax, &actual));
                assert(actual.size.width >= floors[j].width && actual.size.height >= floors[j].height);
                assert(CGRectContainsRect(area, actual));
                assert(CGRectEqualToRect(actual, wins[j].last));
                learned += wins[j].minimum.height > 0 || wins[j].minimum.width > 0;
            }
            assert(learned);
            int writes = positions + sizes;
            layout();
            assert(writes == positions + sizes);
        }
        printf("%d AX windows %.0fx%.0f all orientations settled, minimums respected, no repeat writes\n", n,
               area.size.width, area.size.height);
    }
    restore();
    exit(0);
}

static void recordMaster(void) {
    CGRect area = displays[0];
    char region[96];
    snprintf(region, sizeof region, "-R%.0f,%.0f,%.0f,%.0f", area.origin.x, area.origin.y, area.size.width,
             area.size.height);
    char *args[] = {"/usr/sbin/screencapture", "-x", "-V12", region, "build/master-demo.mov", NULL};
    pid_t capture;
    assert(bindMode(&cfg, "main"));
    setMasterLayout(current, MasterLeft);
    pump();
    assert(!posix_spawn(&capture, args[0], NULL, NULL, args, environ));
    pump();
    layoutOpen(current, false);
    pump();
    pump();
    for (int i = 0; i < MasterCount; i++) {
        layoutHandleKey(kVK_Space, 0, false);
        pump();
    }
    layoutHide();
    for (int i = 0; i < MasterCount; i++) {
        assert(defaultAvailable[3]);
        checkBinding(KEYS + 3);
        assert(masterOrientation(current) == (i + 1) % MasterCount);
        pump();
        pump();
    }
    command("focus right");
    pump();
    int next = selected();
    assert(next > 0);
    assert(defaultAvailable[4]);
    checkBinding(KEYS + 4);
    assert(wins[next].masterRank == 1);
    pump();
    int status;
    assert(waitpid(capture, &status, 0) == capture && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

// Deliver the drag callbacks around an actual AX move, leaving the user's pointer alone.
static void masterDrag(void) {
    setMasterLayout(current, MasterLeft);
    cfg.dragTiles = true;
    pump();
    Window *list[WINDOWS];
    assert(masterOrder(list, selected()) == 4);
    Window *from = list[1], *to = list[0];
    CGRect src = from->last, dst = to->last;
    CGPoint start = CGPointMake(CGRectGetMidX(src), src.origin.y + 15);
    CGPoint end = CGPointMake(CGRectGetMidX(dst), CGRectGetMidY(dst));
    tilePointer(kCGEventLeftMouseDown, start);
    assert(position(from, CGPointMake(end.x - src.size.width / 2, end.y - 15)));
    noteTileMotion(from);
    tilePointer(kCGEventLeftMouseDragged, end);
    assert(CGRectEqualToRect(drag.preview, dst));
    tilePointer(kCGEventLeftMouseUp, end);
    pump();
    CGRect actual;
    assert(from->masterRank == 1 && to->masterRank == 2);
    assert(frame(from->ax, &actual) && CGRectEqualToRect(actual, dst));
    assert(frame(to->ax, &actual) && CGRectEqualToRect(actual, src));
    puts("AX drag callback swap and settled frames passed");
}
static void benchmarkMaster(void) {
    if (getenv("ORBIT_MASTER_WINDOWS"))
        masterOverflow();
    assert(displayCount == 1 && n == 4);
    cfg.x = cfg.y = 6;
    recordFocus(0);
    for (int pass = 0; pass < 2; pass++) {
        setWorkspaceLayout(current, pass ? LayoutMaster : LayoutTiling);
        pump();
        double elapsed[samples];
        struct rusage before, after;
        for (int j = -warmup; j < samples; j++) {
            if (!j)
                getrusage(RUSAGE_SELF, &before);
            uint64_t start = now();
            command(j % 2 ? "resize smart -12" : "resize smart +12");
            CGRect actual;
            assert(frame(wins[0].ax, &actual));
            assert(fabs(actual.size.width - wins[0].last.size.width) <= 1);
            if (j >= 0)
                elapsed[j] = (now() - start) / 1e6;
        }
        getrusage(RUSAGE_SELF, &after);
        qsort(elapsed, samples, sizeof *elapsed, compare);
        printf("%s %d resizes CPU %.2f ms peak RSS %.2f MiB AX p50 %.3f p95 %.3f ms\n", pass ? "Master" : "Tiling",
               samples, cpu(after) - cpu(before), after.ru_maxrss / 1048576., elapsed[samples / 2 - 1],
               elapsed[samples * 95 / 100 - 1]);
    }
    const char *names[] = {"left", "right", "top", "bottom", "centered"};
    for (int side = 0; side < MasterCount; side++) {
        setMasterLayout(current, side);
        captureMaster(names[side]);
    }
    setMasterLayout(current, MasterLeft);
    layoutOpen(current, false);
    captureMaster("picker");
    layoutHide();
    if (getenv("ORBIT_MASTER_MOVIE"))
        recordMaster();
    masterDrag();
    restore();
    exit(0);
}
#ifndef FRAMEWORKS
static void managementIdle(void) {
    pump();
    int before = 0;
    for (int i = 0; i < used; i++)
        before += calls[i].count;
    uint64_t cpu = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
    uint64_t elapsed = now();
    for (int i = 0; i < 5; i++)
        pump();
    elapsed = now() - elapsed;
    cpu = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - cpu;
    struct proc_taskinfo task;
    assert(proc_pidinfo(getpid(), PROC_PIDTASKINFO, 0, &task, sizeof task) == sizeof task);
    int after = 0;
    for (int i = 0; i < used; i++)
        after += calls[i].count;
    printf("automatic %s, snapping %s idle CPU %.3f%%, RSS %.2f MiB, AX calls %d, observers %d, pending "
           "frame/strip/map %d/%d/%d\n",
           managementDisabled ? "off" : "on", snappingEnabled ? "on" : "off", 100. * cpu / elapsed,
           task.pti_resident_size / 1048576., after - before, nw, checkPending, strip.pending, windowMap.waiting);
}

static void captureThrow(CGRect crop, const char *name) {
    pump();
    char cmd[256];
    snprintf(cmd, sizeof cmd,
             "/usr/sbin/screencapture -x -R%.0f,%.0f,%.0f,%.0f "
             "build/throw-review/%s.png",
             crop.origin.x, crop.origin.y, crop.size.width, crop.size.height, name);
    assert(!system(cmd));
}
// Drive the production callback without posting input to the user's session.
static void checkThrowInput(CGPoint center, CGRect start) {
    CGEventFlags mods = kCGEventFlagMaskControl | kCGEventFlagMaskAlternate;
    CGEventRef event = CGEventCreateMouseEvent(NULL, kCGEventOtherMouseDown, center, kCGMouseButtonCenter);
    CGEventSetFlags(event, mods);
    assert(throwEvent(NULL, kCGEventFlagsChanged, event, NULL) && throwing.ax);
    CGEventSetLocation(event, CGPointMake(center.x + 32, center.y));
    assert(throwEvent(NULL, kCGEventMouseMoved, event, NULL) && throwing.selection == 0);
    CGEventRef key = CGEventCreateKeyboardEvent(NULL, kVK_ANSI_C, true);
    assert(throwEvent(NULL, kCGEventKeyDown, key, NULL) == key && !throwing.ax);
    CFRelease(key);
    CGEventSetLocation(event, center);
    throwOptions[ThrowPreview] = 1;
    throwOptions[ThrowLong] = 1;
    throwOptions[ThrowInput] = 1;
    CGEventSetIntegerValueField(event, kCGMouseEventButtonNumber, 2);
    assert(!throwEvent(NULL, kCGEventOtherMouseDown, event, NULL));
    CGEventSetLocation(event, CGPointMake(center.x + 70, center.y));
    assert(!throwEvent(NULL, kCGEventOtherMouseDragged, event, NULL) && throwing.selection == 8);
    assert(CGRectEqualToRect(throwing.target, manualTarget(ManualRightThird, start, throwing.area)));
    assert(!throwEvent(NULL, kCGEventOtherMouseUp, event, NULL) && !throwing.ax);
    CGEventSetLocation(event, center);
    CFRelease(event);
    event = CGEventCreateMouseEvent(NULL, kCGEventLeftMouseDown, center, kCGMouseButtonLeft);
    CGEventSetFlags(event, mods);
    for (int drag = ThrowMove; drag <= ThrowResize; drag++) {
        throwOptions[drag] = 1;
        assert(!throwEvent(NULL, kCGEventLeftMouseDown, event, NULL) && throwing.drag == drag);
        CGEventSetLocation(event, CGPointMake(center.x + 30, center.y + 10));
        assert(!throwEvent(NULL, kCGEventLeftMouseDragged, event, NULL));
        CGRect expected = start;
        if (drag == ThrowMove)
            expected = CGRectOffset(start, 30, 10);
        else {
            expected.size.width += 30;
            expected.size.height += 10;
        }
        assert(CGRectEqualToRect(throwing.target, expected));
        assert(!throwEvent(NULL, kCGEventLeftMouseUp, event, NULL) && !throwing.ax);
        CGEventSetLocation(event, center);
        throwOptions[drag] = 0;
    }
    throwOptions[ThrowInput] = 4;
    assert(throwEvent(NULL, kCGEventFlagsChanged, event, NULL) && throwing.ax);
    CGEventRef scroll = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 2, 20, 0);
    CGEventSetFlags(scroll, mods);
    CGEventSetIntegerValueField(scroll, kCGScrollWheelEventIsContinuous, 1);
    CGEventSetIntegerValueField(scroll, kCGScrollWheelEventPointDeltaAxis1, 20);
    assert(!throwEvent(NULL, kCGEventScrollWheel, scroll, NULL) && throwing.selection == 6);
    CFRelease(scroll);
    CGEventSetFlags(event, 0);
    assert(throwEvent(NULL, kCGEventFlagsChanged, event, NULL) && !throwing.ax);
    CFRelease(event);
    CGRect actual;
    assert(frame(snapHit, &actual) && CGRectEqualToRect(actual, start));
    loadThrowOptions();
}

static void benchmarkThrow(pid_t pid) {
    validateFixture(pid);
    managementDisabled = snappingEnabled = true;
    id suite = GET(GET(CLS("NSUUID"), "UUID"), "UUIDString");
    preferences = ONE(id, GET(CLS("NSUserDefaults"), "alloc"), "initWithSuiteName:", id, suite);
    loadThrowOptions();
    assert(!throwOptions[ThrowEnabled] && !beginThrow(CGPointMake(100, 100), 0));
    AXUIElementRef application = AXUIElementCreateApplication(pid);
    CFArrayRef list = readAttr(application, kAXWindowsAttribute);
    assert(list && CFArrayGetCount(list) == 1);
    snapHit = CFArrayGetValueAtIndex(list, 0);
    CGRect areas[SPACES], original, actual;
    assert(screens(areas) && frame(snapHit, &original));
    CGRect area = areas[0];
    CGPoint center = CGPointMake(floor(CGRectGetMidX(area)), floor(CGRectGetMidY(area)));
    CGRect crop = CGRectMake(center.x - 400, center.y - 250, 800, 500);
    CGRect start = CGRectMake(center.x - 220, center.y - 155, 440, 310);
    CGPoint left = CGPointMake(center.x - 48, center.y), down = CGPointMake(center.x, center.y + 30);
    assert(applySnapshotFrame(snapHit, original, start, area));
    pump();
    assert(frame(snapHit, &start));
    assert(beginThrow(center, 0));
    moveThrow(left);
    assert(throwing.selection == 4);
    moveThrow(center);
    assert(CGRectIsEmpty(throwing.target));
    finishThrow(true);
    assert(!throwing.ax && frame(snapHit, &actual) && CGRectEqualToRect(start, actual));
    throwOptions[ThrowPreview] = 1;
    assert(beginThrow(center, 0));
    moveThrow(left);
    finishThrow(true);
    throwOptions[ThrowPreview] = 0;
    assert(frame(snapHit, &actual) && CGRectEqualToRect(start, actual));
    assert(beginThrow(center, 0));
    moveThrow(left);
    CGEventRef escape = CGEventCreateKeyboardEvent(NULL, kVK_Escape, true);
    assert(!throwEvent(NULL, kCGEventKeyDown, escape, NULL) && !throwing.ax);
    CFRelease(escape);
    assert(frame(snapHit, &actual) && CGRectEqualToRect(start, actual));
    id workspace = GET(CLS("NSWorkspace"), "sharedWorkspace");
    pid_t front = MSG(pid_t, GET(workspace, "frontmostApplication"), "processIdentifier");
    checkThrowInput(center, start);
    ONE(void, borderPanel, "setLevel:", long, 5);
    startProfile();
    double times[3][30];
    for (int i = 0; i < 30; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        uint64_t t = now();
        assert(beginThrow(center, 0));
        times[0][i] = (now() - t) / 1e6;
        int before = reads;
        t = now();
        moveThrow(left);
        times[1][i] = (now() - t) / 1e6;
        for (int j = 0; j < 100; j++)
            moveThrow(left);
        assert(before == reads);
        t = now();
        finishThrow(true);
        assert(frame(snapHit, &actual));
        CGRect expected = manualTarget(ManualLeft, start, area);
        // AppKit can reserve the last point above the Dock for full-height windows.
        if (actual.size.height == expected.size.height - 1)
            expected.size.height--;
        assert(CGRectEqualToRect(actual, expected));
        times[2][i] = (now() - t) / 1e6;
        CGPoint inside = CGPointMake(center.x - 60, center.y);
        assert(beginThrow(inside, 0));
        moveThrow(CGPointMake(inside.x, down.y));
        finishThrow(true);
        assert(frame(snapHit, &actual) && CGRectEqualToRect(actual, start));
        MSG(void, pool, "drain");
    }
    struct rusage r;
    assert(!getrusage(RUSAGE_SELF, &r));
    assert(front == MSG(pid_t, GET(workspace, "frontmostApplication"), "processIdentifier"));
    printf("Frontmost application unchanged (fixture %s)\n", front == pid ? "foreground" : "background");
    printf("30 throw/restore pairs CPU %.2f ms peak RSS %.2f MiB\n", cpu(r) - startCPU, r.ru_maxrss / 1048576.);
    const char *stages[] = {"Begin", "Preview", "Release + AX readback"};
    for (int i = 0; i < 3; i++) {
        qsort(times[i], 30, sizeof(double), compare);
        printf("%s p50 %.3f p95 %.3f ms\n", stages[i], times[i][14], times[i][28]);
    }
    managementIdle();
    if (getenv("ORBIT_THROW_MOVIE")) {
        assert(!mkdir("build/throw-review", 0755) || errno == EEXIST);
        id backdrop = pointerOverlay(stashFlip(CGRectInset(area, -10, -10)));
        ONE(void, backdrop, "setBackgroundColor:", id, clipRgba(.08, .20, .30, 1));
        ONE(void, backdrop, "setOpaque:", BOOL, YES);
        ONE(void, backdrop, "setLevel:", long, 3);
        MSG(void, backdrop, "orderFrontRegardless");
        id controller = GET(CLS("NSObject"), "new");
        openThrowSettings(controller, NULL, NULL);
        for (int dark = 0; dark < 2; dark++) {
            id ap = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                        STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
            ONE(void, throwUI.surface.panel, "setAppearance:", id, ap);
            throwUI.section = dark;
            drawThrowSettings();
            captureThrow(crop, dark ? "directions" : "settings");
        }
        closeThrowSettings();
        MSG(void, controller, "release");
        pump();
        // Leave the outer desktop edges clear of unrelated floating utilities.
        CGRect recording = area;
        recording.size.width -= 56;
        char region[96], movie[128];
        snprintf(region, sizeof region, "-R%.0f,%.0f,%.0f,%.0f", recording.origin.x, recording.origin.y,
                 recording.size.width, recording.size.height);
        snprintf(movie, sizeof movie, "build/throw-review/throw-%d.mov", getpid());
        char *args[] = {"/usr/sbin/screencapture", "-x", "-V8", region, movie, NULL};
        pid_t capture;
        assert(!posix_spawn(&capture, args[0], NULL, NULL, args, environ));
        pump();
        pump();
        CGPoint hover = CGPointMake(center.x + 55, center.y);
        assert(beginThrow(hover, 0));
        captureThrow(crop, "initial");
        pump();
        moveThrow(CGPointMake(hover.x - 54, hover.y));
        captureThrow(crop, "left");
        pump();
        pump();
        finishThrow(true);
        captureThrow(recording, "released");
        pump();
        CGPoint inside = CGPointMake(center.x - 100, center.y);
        assert(beginThrow(inside, 0));
        moveThrow(CGPointMake(inside.x, inside.y + 36));
        pump();
        pump();
        finishThrow(true);
        int status;
        assert(waitpid(capture, &status, 0) == capture && status == 0);
        assert(!rename(movie, "build/throw-review/throw.mov"));
        ONE(void, backdrop, "orderOut:", id, NULL);
        MSG(void, backdrop, "release");
    }
    stopTileMonitor();
    assert(!throwPicker.panel && !throwing.ax);
    snapHit = NULL;
    CFRelease(list);
    CFRelease(application);
    ONE(void, preferences, "removePersistentDomainForName:", id, suite);
}

static void benchmarkSnapping(AXUIElementRef ax, AXUIElementRef neighbour) {
    CGRect initial, other, actual;
    assert(frame(ax, &initial) && frame(neighbour, &other));
    snapFixture = ax;
    EventRef event;
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &event));
    double times[30];
    for (int i = 0; i < 30; i++) {
        ManualAction action = i % 2 ? ManualBottomRight : ManualTopLeft;
        EventHotKeyID key = {0x41455243, snappingEnabled ? manualIDs[action] : (unsigned)ManualBase + action};
        assert(!SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
        int writesBefore = positions + sizes;
        uint64_t begin = now();
        OSStatus status = hotkey(NULL, event, NULL);
        if (snappingEnabled) {
            assert(!status && positions + sizes > writesBefore);
        } else {
            assert(status == eventNotHandledErr && positions + sizes == writesBefore);
            if (!managementDisabled) {
                int index = find(ax, 0);
                assert(index >= 0);
                wins[index].last = CGRectZero;
                layout();
            }
        }
        assert(frame(ax, &actual));
        times[i] = (now() - begin) / 1e6;
    }
    ReleaseEvent(event);
    qsort(times, 30, sizeof(double), compare);
    if (snappingEnabled || !managementDisabled)
        printf("%s positioning p50 %.2f ms, p95 %.2f ms including frame read\n",
               snappingEnabled ? "Manual" : "Automatic", times[14], times[28]);
    else
        assert(CGRectEqualToRect(initial, actual));
    if (snappingEnabled) {
        assert(manualTile(ManualRestore));
        assert(frame(ax, &actual));
        CGRect originalFrame = actual;
        CGPoint grip = CGPointMake(actual.origin.x + 40, actual.origin.y + 10);
        CGRect screen = CGDisplayBounds(CGMainDisplayID());
        CGPoint leftEdge = CGPointMake(1, CGRectGetMidY(screen));
        CGPoint midScreen = CGPointMake(CGRectGetMidX(screen), CGRectGetMidY(screen));
        // Verify drag preview, move-away cancel, Esc cancel, modifier gating, snap and drag-away restore.
        snapHit = ax;
        assert(!snapPointerWithMods(kCGEventLeftMouseDown, grip, 0));
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, grip, 0));
        snapHit = NULL;
        assert(snapDrag.ax);
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, leftEdge, 0) && snapDrag.previewing);
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, midScreen, 0) && !snapDrag.previewing);
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, leftEdge, 0) && snapDrag.previewing);
        cancelSnapDrag();
        assert(!snapDrag.previewing && !snapDrag.ax);
        assert(!snapPointerWithMods(kCGEventLeftMouseUp, leftEdge, 0));

        // Modifier gating: require Option, confirm missing modifier skips preview and release.
        snapAreas.modifier = optionKey;
        snapHit = ax;
        assert(!snapPointerWithMods(kCGEventLeftMouseDown, grip, 0));
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, grip, 0));
        snapHit = NULL;
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, leftEdge, 0) && !snapDrag.previewing);
        assert(!snapPointerWithMods(kCGEventLeftMouseUp, leftEdge, 0));
        snapAreas.modifier = 0;

        // Real drag-to-edge snap + latency measurement across 20 snaps and drag-away unsnap.
        double snapTimes[20];
        for (int k = 0; k < 20; k++) {
            assert(frame(ax, &actual));
            CGPoint g = CGPointMake(actual.origin.x + 40, actual.origin.y + 10);
            CGPoint edge = (k % 2) ? CGPointMake(CGRectGetMaxX(screen) - 2, CGRectGetMidY(screen)) : leftEdge;
            snapHit = ax;
            assert(!snapPointerWithMods(kCGEventLeftMouseDown, g, 0));
            assert(!snapPointerWithMods(kCGEventLeftMouseDragged, g, 0));
            snapHit = NULL;
            assert(snapDrag.ax);
            Window source = {.ax = ax};
            assert(position(&source, CGPointMake(actual.origin.x + 15, actual.origin.y + 15)));
            uint64_t t0 = now();
            assert(!snapPointerWithMods(kCGEventLeftMouseDragged, edge, 0) && snapDrag.previewing);
            assert(snapPointerWithMods(kCGEventLeftMouseUp, edge, 0));
            snapTimes[k] = (now() - t0) / 1e6;
            assert(!snapDrag.ax && !snapDrag.previewing);
        }
        qsort(snapTimes, 20, sizeof(double), compare);
        printf("Snap area preview + release p50 %.2f ms, p95 %.2f ms\n", snapTimes[9], snapTimes[18]);

        // Verify drag-away restores original pre-snap size.
        assert(manualTile(ManualRestore));
        assert(frame(ax, &actual));
        originalFrame = actual;
        grip = CGPointMake(actual.origin.x + 40, actual.origin.y + 10);
        snapHit = ax;
        assert(!snapPointerWithMods(kCGEventLeftMouseDown, grip, 0));
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, grip, 0));
        snapHit = NULL;
        Window source = {.ax = ax};
        assert(position(&source, CGPointMake(actual.origin.x + 15, actual.origin.y + 15)));
        assert(snapPointerWithMods(kCGEventLeftMouseUp, leftEdge, 0));
        assert(frame(ax, &actual) && actual.origin.x < 100);
        grip = CGPointMake(actual.origin.x + 40, actual.origin.y + 10);
        snapHit = ax;
        assert(!snapPointerWithMods(kCGEventLeftMouseDown, grip, 0));
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, grip, 0));
        snapHit = NULL;
        assert(snapDrag.canUnsnap);
        assert(!snapPointerWithMods(kCGEventLeftMouseDragged, CGPointMake(grip.x + 60, grip.y + 40), 0));
        assert(!snapDrag.canUnsnap);
        assert(!snapPointerWithMods(kCGEventLeftMouseUp, CGPointMake(grip.x + 60, grip.y + 40), 0));
        assert(frame(ax, &actual) && fabs(actual.size.width - originalFrame.size.width) < 4 &&
               fabs(actual.size.height - originalFrame.size.height) < 4);
        pump();
        assert(frame(neighbour, &actual) && CGRectEqualToRect(other, actual));
    }
    snapFixture = NULL;
}
static void benchmarkLayouts(pid_t pid) {
    id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    assert(running);
    CGRect areas[SPACES];
    int total = screens(areas);
    assert(total > 0);
    id original = GET(CLS("NSMutableArray"), "array");
    collectLayoutWindows(original, NULL, running, STR("fixture"), areas, total, NULL);
    assert(countOf(original) == 3);
    double times[30];
    for (int iteration = 0; iteration < 30; iteration++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        id wanted = GET(CLS("NSMutableArray"), "array");
        for (long i = 2; i >= 0; i--) {
            id slot = mutableLayoutCopy(at(original, i));
            setLayoutRect(slot, positionRatio((i + iteration) % 2));
            put(slot, "display", STR("disconnected"));
            ONE(void, wanted, "addObject:", id, slot);
        }
        id missing = mutableLayoutCopy(at(original, 0));
        put(missing, "bundle", STR("absent"));
        ONE(void, wanted, "addObject:", id, missing);
        uint64_t start = now();
        id live = GET(CLS("NSMutableArray"), "array");
        CFMutableArrayRef elements = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        collectLayoutWindows(live, elements, running, STR("fixture"), areas, total, NULL);
        assert(countOf(positionLayout(NULL, wanted, live, elements, areas, total, false, false)) == 3);
        times[iteration] = (now() - start) / 1e6;
        for (int i = 0; i < 3; i++) {
            CGRect actual;
            assert(frame(CFArrayGetValueAtIndex(elements, i), &actual));
            for (int j = 0; j < 3; j++)
                if (integerField(at(live, i), "window") == integerField(at(wanted, j), "window")) {
                    CGRect expected = restoredFrame(layoutRect(at(wanted, j)), areas[0]);
                    assert(fabs(actual.origin.x - expected.origin.x) < 2 &&
                           fabs(actual.size.width - expected.size.width) < 2);
                }
        }
        if (iteration == 29) {
            MSG(void, live, "removeAllObjects");
            CFArrayRemoveAllValues(elements);
            collectLayoutWindows(live, elements, running, STR("fixture"), areas, total, NULL);
            id options = GET(CLS("NSMutableDictionary"), "dictionary");
            put(options, "titles", num(1));
            id slot = mutableLayoutCopy(at(original, 0));
            put(slot, "title", STR("This fixture title is absent"));
            id single = ONE(id, CLS("NSArray"), "arrayWithObject:", id, slot);
            assert(!countOf(positionLayout(options, single, live, elements, areas, total, false, false)));
            put(slot, "title", NULL);
            put(options, "all", num(1));
            assert(countOf(positionLayout(options, single, live, elements, areas, total, false, false)) == 3);
            MSG(void, live, "removeAllObjects");
            CFArrayRemoveAllValues(elements);
            collectLayoutWindows(live, elements, running, STR("fixture"), areas, total, NULL);
            assert(countOf(positionLayout(NULL, original, live, elements, areas, total, false, true)) == 3);
        }
        CFRelease(elements);
        MSG(void, pool, "drain");
    }
    qsort(times, 30, sizeof(double), compare);
    printf("Saved layout three windows, discovery + writes p50 %.2f ms p95 %.2f ms\n", times[14], times[28]);
}
static void benchmarkManagement(pid_t pid) {
    assert(load(NULL, &cfg));
    managementDisabled = !getenv("ORBIT_MANAGEMENT_START_ENABLED");
    uint64_t start = now();
    assert(bindMode(&cfg, "main"));
    menu();
    if (!managementDisabled) {
        assert(startRecovery(stop));
        startManagement(NULL);
        observe(pid);
        while (pending && now() - start < NSEC_PER_SEC)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, false);
        assert(n == 3 && nw == 1);
    }
    printf("%s fixture initialization %.2f ms\n", managementDisabled ? "disabled" : "enabled", (now() - start) / 1e6);
    if (!managementDisabled) {
        assert(restoreForDisable() && stopRecovery());
        releaseTracking();
        stopTileMonitor();
        return;
    }
    assert(changeManagement(NULL, false) && managementDisabled && channel < 0);
    AXUIElementRef fixture = AXUIElementCreateApplication(pid);
    CFArrayRef list = readAttr(fixture, kAXWindowsAttribute);
    assert(list && CFArrayGetCount(list) == 3);
    for (int enabled = 0; enabled < 2; enabled++) {
        setSnapping(enabled);
        managementIdle();
        benchmarkSnapping(CFArrayGetValueAtIndex(list, 0), CFArrayGetValueAtIndex(list, 1));
    }
    CFRelease(list);
    CFRelease(fixture);
    benchmarkLayouts(pid);
    setSnapping(false);
    double elapsed = 0;
    for (int i = 0; i < 100; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        tilingPaused = i % 2;
        start = now();
        // Never enumerate the desktop. Only the validated child may be observed.
        assert(!changeManagement(NULL, true));
        observe(pid);
        observe(pid);
        while (pending && now() - start < NSEC_PER_SEC)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, false);
        elapsed += (now() - start) / 1e6;
        assert(!quitting && !pending && nw == 1 && n == 3 && channel >= 0);
        if (!i) {
            moveToSpace(&wins[0], 1, false);
            layout();
            managementIdle();
            benchmarkSnapping(wins[1].ax, wins[2].ax);
        }
        int parked = 0;
        for (int k = 0; k < n; k++)
            parked += wins[k].hidden;
        assert(parked == 1);
        assert(!changeManagement(NULL, false));
        assert(ONE(BOOL, preferences, "boolForKey:", id, STR("DisableWindowManagement")));
        assert(tilingPaused == (bool)(i % 2) && managementDisabled && channel < 0 && !n && !nw &&
               (tileMonitor != NULL) == snappingEnabled && !windowMap.monitor && !pending && !checkPending &&
               !strip.pending);
        setSnapping(true);
        assert(tileMonitor);
        setSnapping(false);
        schedule();
        assert(!pending);
        MSG(void, pool, "drain");
    }
    setSnapping(false);
    assert(!tileMonitor && !snapCount && !snapDrag.ax);
    managementIdle();
    printf("100 cycles passed, mean enable through discovery %.2f ms\n", elapsed / 100);
    CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV2"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("DisableWindowManagement"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("WindowSnapping"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("StartPaused"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
}

#endif

static void benchmarkStash(pid_t pid) {
    validateFixture(pid);
    managementDisabled = snappingEnabled = true;
    id suite = GET(GET(CLS("NSUUID"), "UUID"), "UUIDString");
    preferences = ONE(id, GET(CLS("NSUserDefaults"), "alloc"), "initWithSuiteName:", id, suite);
    AXUIElementRef appAX = AXUIElementCreateApplication(pid);
    CFArrayRef list = readAttr(appAX, kAXWindowsAttribute);
    assert(list && CFArrayGetCount(list) == 3);
    AXUIElementRef first = CFArrayGetValueAtIndex(list, 0), second = CFArrayGetValueAtIndex(list, 1);
    CGRect original, actual, areas[SPACES];
    assert(screens(areas) && frame(first, &original));
    CGRect area = areas[0];
    snapAreasDefaults(&snapAreas);
    updatePointerMonitor();
    puts("Snapping baseline");
    managementIdle();
    double times[30];
    startProfile();
    for (int i = 0; i < 30; i++) {
        CGRect target = CGRectOffset(original, i % 2 ? -20 : 20, 0);
        uint64_t begin = now();
        assert(applySnapshotFrame(first, original, target, area) && frame(first, &actual));
        times[i] = (now() - begin) / 1e6;
        assert(applySnapshotFrame(first, actual, original, area) && frame(first, &actual));
    }
    qsort(times, 30, sizeof(double), compare);
    printf("Direct move p50 %.2f p95 %.2f ms. 30 move/restore pairs %d reads, %d moves, %d resizes\n", times[14],
           times[28], reads, positions, sizes);
    stashSave("enabled", num(1));
    updatePointerMonitor();
    assert(stashDrag);
    for (int i = 0; i < 12; i++) {
        stashWindow(first, CGRectZero, area, i % 4);
        assert(stash.count == 1);
        assert(restoreStash(0, false) && frame(first, &actual) && CGRectEqualToRect(original, actual));
    }
    stashWindow(first, CGRectZero, area, 1);
    stashWindow(second, CGRectZero, area, 1);
    assert(stash.count == 2 && !CGRectIntersectsRect(stash.windows[0].tab, stash.windows[1].tab));
    puts("Two tabs");
    managementIdle();
    id workspace = GET(CLS("NSWorkspace"), "sharedWorkspace");
    pid_t before = MSG(pid_t, GET(workspace, "frontmostApplication"), "processIdentifier");
    startProfile();
    for (int i = 0; i < 30; i++) {
        uint64_t begin = now();
        showStash(&stash.windows[0], false);
        times[i] = (now() - begin) / 1e6;
        assert(stash.windows[0].visible && hideStash(&stash.windows[0]));
    }
    qsort(times, 30, sizeof(double), compare);
    printf("Reveal including frame verification p50 %.2f p95 %.2f ms. 30 reveal/hide pairs %d reads, %d moves, %d "
           "resizes\n",
           times[14], times[28], reads, positions, sizes);
    assert(before == MSG(pid_t, GET(workspace, "frontmostApplication"), "processIdentifier"));
    uint64_t scheduled = now();
    CGPoint tab = CGPointMake(CGRectGetMidX(stash.windows[0].tab), CGRectGetMidY(stash.windows[0].tab));
    stashPointer(5, tab);
    while (!stash.windows[0].visible && now() - scheduled < NSEC_PER_SEC)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, false);
    assert(stash.windows[0].visible && !stash.windows[0].pinned && now() - scheduled >= 300 * NSEC_PER_MSEC);
    printf("Scheduled preview including 300 ms hover delay %.2f ms\n", (now() - scheduled) / 1e6);
    scheduled = now();
    stashPointer(5, area.origin);
    while (stash.windows[0].visible && now() - scheduled < NSEC_PER_SEC)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, false);
    assert(!stash.windows[0].visible && now() - scheduled >= 300 * NSEC_PER_MSEC);
    printf("Scheduled hide including 300 ms delay %.2f ms\n", (now() - scheduled) / 1e6);
    stashPointer(1, tab);
    stashPointer(2, tab);
    assert(stash.windows[0].visible && stash.windows[0].pinned);
    CGPoint other = CGPointMake(CGRectGetMidX(stash.windows[1].tab), CGRectGetMidY(stash.windows[1].tab));
    stashPointer(1, tab);
    stashPointer(6, other);
    stashPointer(2, other);
    assert(CFEqual(stash.windows[1].ax, first) && stash.windows[1].pinned);
    StashedWindow *entry = &stash.windows[1];
    id originalTab = entry->surface.panel;
    for (int edge = 1; edge >= 0; edge--) {
        CGPoint drop = CGPointMake(edge ? CGRectGetMaxX(area) - 1 : area.origin.x + 1, CGRectGetMidY(area));
        assert(handleStashDrag(first, entry->shown, drop, optionKey, true, NULL, &area, 1));
        assert(stash.count == 2 && entry->surface.panel == originalTab && entry->edge == edge);
        assert(!entry->visible && !entry->pinned && CGRectEqualToRect(entry->original, original));
        if (edge)
            showStash(entry, true);
    }
    assert(restoreStashes(true) && !stash.local && !stash.global);
    assert(frame(first, &actual) && CGRectEqualToRect(original, actual));
    // Deliver EOF without the clean shutdown record, exactly as on manager death.
    stashWindow(first, CGRectZero, area, 1);
    assert(stash.count == 1 && channel >= 0);
    workerGeneration++;
    close(channel);
    channel = -1;
    stash.worker = false;
    for (int i = 0; i < 5; i++) {
        pump();
        if (frame(first, &actual) && CGRectEqualToRect(original, actual))
            break;
    }
    assert(frame(first, &actual) && CGRectEqualToRect(original, actual));
    removeStash(0);
    puts("Recovery worker restored the parked fixture after EOF");
    if (getenv("ORBIT_STASH_MOVIE")) {
        assert(!mkdir("build/stash-review", 0755) || errno == EEXIST);
        CGRect crop = CGRectMake(CGRectGetMaxX(area) - 640, CGRectGetMidY(area) - 210, 638, 420);
        OrbitPanel backdrop = makeOrbitSurface(CGRectMake(0, 0, 638, 420));
        ONE(void, backdrop.panel, "setLevel:", long, 3);
        ONE(void, backdrop.panel, "setOpaque:", BOOL, YES);
        ONE(void, backdrop.panel, "setBackgroundColor:", id, clipRgba(.09, .19, .32, 1));
        ONE(void, backdrop.panel, "setContentView:", id, GET(GET(CLS("NSView"), "new"), "autorelease"));
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(backdrop.panel, sel_registerName("setFrame:display:"),
                                                        stashFlip(crop), YES);
        MSG(void, backdrop.panel, "orderFrontRegardless");
        CGRect start = CGRectMake(crop.origin.x + 48, crop.origin.y + 60, 340, 270);
        assert(applySnapshotFrame(first, original, start, area));
        pump();
        char region[96];
        snprintf(region, sizeof region, "-R%.0f,%.0f,638,420", crop.origin.x, crop.origin.y);
        char movie[128];
        snprintf(movie, sizeof movie, "build/stash-review/recording-%d.mov", getpid());
        char *args[] = {"/usr/sbin/screencapture", "-x", "-V6", region, movie, NULL};
        pid_t capture;
        assert(!posix_spawn(&capture, args[0], NULL, NULL, args, environ));
        pump();
        pump();
        CGPoint point = CGPointMake(CGRectGetMaxX(area) - 2, CGRectGetMidY(area));
        CGRect preview = CGRectZero;
        assert(handleStashDrag(first, start, point, optionKey, false, &preview, &area, 1));
        updateTileOverlay(preview, true);
        pump();
        updateTileOverlay(CGRectZero, true);
        assert(handleStashDrag(first, start, point, optionKey, true, NULL, &area, 1) && stash.count == 1);
        pump();
        pump();
        stashDelay(&stash.windows[0], false);
        pump();
        pump();
        pump();
        stashDelay(&stash.windows[0], true);
        pump();
        pump();
        showStash(&stash.windows[0], true);
        pump();
        pump();
        assert(restoreStashes(false));
        int status;
        assert(waitpid(capture, &status, 0) == capture && status == 0);
        assert(!rename(movie, "build/stash-review/stash.mov"));
        ONE(void, backdrop.panel, "orderOut:", id, NULL);
        MSG(void, backdrop.panel, "release");
    }
    stopTileMonitor();
    ONE(void, preferences, "removePersistentDomainForName:", id, suite);
    CFRelease(list);
    CFRelease(appAX);
}

static void benchmark(pid_t pid) {
    validateFixture(pid);
    assert(startRecovery(stop));
    assert(load("tests/fixtures/latency.toml", &cfg));
    // Stay clear of the bottom edge where AppKit can trim a point from the frame.
    cfg.bottom = 2;
    menu();
    if (!getenv("ORBIT_SCROLL_LATENCY") && !getenv("ORBIT_MASTER_REVIEW"))
        profileFixture(pid);
    observe(pid);
    pump();
    if (getenv("ORBIT_SCROLL_LATENCY") && (displayCount != 1 || n != fixtureCount())) {
        fprintf(stderr, "Scroll needs an unlocked single display and readable AX frames (got %d of %d windows).\n", n,
                fixtureCount());
        restore();
        exit(2);
    }
    assert(n == fixtureCount() && cfg.count == 4);
    if (getenv("ORBIT_MASTER_REVIEW"))
        benchmarkMaster();
    if (getenv("ORBIT_SCROLL_LATENCY")) {
        recordFocus(0);
        if (getenv("ORBIT_SCROLL_WINDOWS"))
            scrollLoad();
        benchmarkScroll();
    }
    raiseWindow(0);
    pump();
    for (int i = 0; i < samples; i++) {
        CFTypeRef p = readAttr(wins[0].ax, kAXPositionAttribute);
        CFTypeRef s = readAttr(wins[0].ax, kAXSizeAttribute);
        assert(p && s);
        CFRelease(p);
        CFRelease(s);
    }
    printCalls();
    recordFocus(0);
    const void *numbers[3];
    for (int i = 0; i < 3; i++)
        numbers[i] = (void *)(uintptr_t)wins[i].id;
    ids = CFArrayCreate(NULL, numbers, 3, NULL);
    assert(matches());
    EventTypeSpec spec = {kEventClassKeyboard, kEventHotKeyPressed};
    assert(!InstallApplicationEventHandler(measure, 1, &spec, NULL, NULL));
    iteration = -warmup;
    dispatch_async(dispatch_get_main_queue(), ^{
      postNext();
    });
    alarm(120);
    MSG(void, app, "run");
}
