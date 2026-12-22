#pragma once
// Included only by the live latency fixture. Keep probes out of shipping code.
static struct {
    uint64_t begin, previous, map;
    int frames, late, stalls;
    double gaps[4096];
} trace;
static CFArrayRef probeIDs;

static double windowServerX(void) {
    CFArrayRef list = CGWindowListCreateDescriptionFromArray(probeIDs);
    assert(list && CFArrayGetCount(list) == 1);
    CGRect r;
    assert(CGRectMakeWithDictionaryRepresentation(
        CFDictionaryGetValue(CFArrayGetValueAtIndex(list, 0), kCGWindowBounds), &r));
    CFRelease(list);
    return r.origin.x;
}
static void profileMap(const ScrollItem *items, int count) {
    uint64_t start = now();

    if (trace.begin && trace.previous && trace.frames < 4096) {
        double gap = (start - trace.previous) / 1e6;
        trace.gaps[trace.frames++] = gap;
        trace.late += gap > 25;
        trace.stalls += gap > 50;
    }
    trace.previous = start;
    uint64_t t = now();
    showWindowMap(items, count);
    trace.map += now() - t;
}
static double footprint(void) {
    struct rusage_info_v4 info;
    assert(!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&info));
    return info.ri_phys_footprint / 1048576.;
}
static bool noMotion(void) { return false; }
static void distribution(const char *name, double *values, int count) {
    if (!count)
        return;
    qsort(values, count, sizeof(double), compare);
    printf("%s n=%d p50/p95/p99 %.3f %.3f %.3f ms\n", name, count, values[(count - 1) / 2],
           values[(95 * count - 1) / 100], values[(99 * count - 1) / 100]);
}
static void scrollProfile(void) {
    assert(displayCount == 1);
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("off %.3f MiB\n", footprint());
    const void *key = (void *)(uintptr_t)wins[0].id;
    probeIDs = CFArrayCreate(NULL, &key, 1, NULL);
    scrollMap = profileMap;
    scrollMotion = noMotion;
    command("scroll center");
    pump();
    printf("enabled %.3f MiB\n", footprint());
    dispatch_group_t probe = dispatch_group_create();
    enum { reps = 60 };
    for (int pass = 0; pass < 2; pass++) {
        scrollMotion = pass ? noMotion : uiMotionEnabled;
        trace = (__typeof__(trace)){0};
        double queue[reps], handler[reps], first[reps], done[reps];
        used = reads = positions = sizes = 0;
        costs = (struct Costs){0};
        int moved = 0;
        for (int j = 0; j < reps; j++) {
            id pool = GET(CLS("NSAutoreleasePool"), "new");
            double initialX = windowServerX();
            trace.previous = 0;
            __block uint64_t seen = 0;
            uint64_t sentAt = now();
            __block uint64_t returned = 0;
            dispatch_async(dispatch_get_main_queue(), ^{
              trace.begin = now();
              // Observe the fixture from a worker, including time blocked in AX.
              uint64_t deadline = trace.begin + 250 * NSEC_PER_MSEC;
              dispatch_group_async(probe, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                while (now() < deadline) {
                    if (windowServerX() != initialX) {
                        seen = now();
                        break;
                    }
                    usleep(1000);
                }
              });
              command(j % 2 ? "focus left" : "focus right");
              returned = now();
            });
            while ((!returned || strip.began) && now() - sentAt < NSEC_PER_SEC)
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, false);
            assert(returned && !strip.began && selected() == !(j % 2));
            CGRect actual;
            assert(frame(wins[selected()].ax, &actual) && fabs(CGRectGetMidX(actual) - CGRectGetMidX(strip.area)) <= 2);
            queue[j] = (trace.begin - sentAt) / 1e6;
            handler[j] = (returned - trace.begin) / 1e6;
            done[j] = (now() - trace.begin) / 1e6;
            dispatch_group_wait(probe, DISPATCH_TIME_FOREVER);
            if (seen)
                first[moved++] = (seen - trace.begin) / 1e6;
            trace.begin = 0;
            MSG(void, pool, "drain");
        }
        printf("motion=%d reads=%d position=%d size=%d direct alloc=%u map=%.3fms/step >25=%d >50=%d\n", scrollMotion(),
               reads, positions, sizes, costs.alloc + costs.zero + costs.grow, trace.map / 1e6 / reps, trace.late,
               trace.stalls);
        for (int k = 0; k < used; k++) {
            double total = 0;
            for (int j = 0; j < calls[k].count; j++)
                total += calls[k].us[j];
            char keyName[128] = "";
            if (calls[k].key)
                CFStringGetCString(calls[k].key, keyName, sizeof keyName, kCFStringEncodingUTF8);
            if (total > 1000)
                printf("%s %s n=%d %.3fms/step\n", calls[k].op, keyName, calls[k].count, total / 1000 / reps);
        }
        distribution("queue", queue, reps);
        distribution("handler", handler, reps);
        distribution("first", first, moved);
        distribution("complete", done, reps);
        distribution("gap", trace.gaps, trace.frames);
    }
    dispatch_release(probe);
    scrollMap = NULL;
    uint64_t t = now();
    for (int j = 0; j < 10000; j++)
        stripLayout(strip.area, selected());
    printf("unchanged layout %.3fus\n", (now() - t) / 1e7);
    ScrollItem items[3];
    for (int j = 0; j < 3; j++)
        items[j] = (ScrollItem){wins[j].token, wins[j].pid, true, j == 0};
    for (int changed = 0; changed < 2; changed++) {
        t = now();
        for (int j = 0; j < 1000; j++) {
            id pool = GET(CLS("NSAutoreleasePool"), "new");
            items[1].focused = changed && (j % 2);
            items[0].focused = !items[1].focused;
            showWindowMap(items, 3);
            MSG(void, pool, "drain");
        }
        printf("map changed=%d %.3fus\n", changed, (now() - t) / 1e6);
    }
    scrollMap = showWindowMap;
    for (int batch = 0; batch < 2; batch++) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.4, false);
        printf("pre %d %.3f MiB\n", batch, footprint());
        used = 0;
        for (int j = 0; j < 1000; j++) {
            id pool = GET(CLS("NSAutoreleasePool"), "new");
            command(j % 2 ? "focus left" : "focus right");
            if (j % 20 == 19)
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, false);
            MSG(void, pool, "drain");
        }
        printf("active %.3f MiB\n", footprint());
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.6, false);
        printf("dismissed %.3f MiB pending=%d map=%d\n", footprint(), strip.pending, windowMap.waiting);
    }
    CFRelease(probeIDs);
    stripStop();
    restore();
    exit(0);
}

static void scrollLoad(void) {
    assert(displayCount == 1);
    scrollMotion = noMotion;
    scrollMap = showWindowMap;
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *modes[] = {"scroll off", "scroll smart", "scroll center"};
    for (int m = 0; m < 3; m++) {
        command(modes[m]);
        if (m)
            for (int i = 0; i < n; i++) {
                recordFocus(i);
                command("scroll width 60");
            }
        recordFocus(0);
        layout();
        int dir = 1, miss = 0;
        double ms[1000];
        positions = sizes = reads = 0;
        double base = footprint();
        for (int j = 0; j < 1000; j++) {
            id pool = GET(CLS("NSAutoreleasePool"), "new");
            if (!(j % 40))
                used = 0;
            int old = selected();
            if (j % 20 < 6)
                dir = -dir;
            if (old + dir < 0 || old + dir >= n)
                dir = -dir;
            uint64_t start = now();
            command(dir > 0 ? "focus right" : "focus left");
            ms[j] = (now() - start) / 1e6;
            if (n > 1 && old == selected())
                miss++;
            if (j % 20 == 19)
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, .005, false);
            MSG(void, pool, "drain");
        }
        double active = footprint();
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.5, false);
        printf("windows=%d mode=%d stationary=%d reads=%d pos=%d sizes=%d MiB=%.2f/%.2f/%.2f ", n, m, miss, reads,
               positions, sizes, base, active, footprint());
        distribution("command", ms, 1000);
    }
    stripStop();
    restore();
    exit(0);
}
