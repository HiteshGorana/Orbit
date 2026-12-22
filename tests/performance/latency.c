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
static void benchmark(pid_t pid) {
    validateFixture(pid);
    assert(startRecovery(stop));
    assert(load("tests/fixtures/latency.toml", &cfg));
    // Stay clear of the bottom edge where AppKit can trim a point from the frame.
    cfg.bottom = 2;
    menu();
    if (!getenv("ORBIT_SCROLL_LATENCY"))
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
