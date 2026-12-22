// Included by live.c. Only manage a sibling with the launcher's random title.
static id validateApp(pid_t pid, long policy) {
    struct proc_bsdinfo info;
    assert(pid > 1 && proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, sizeof info) == sizeof info);
    assert(info.pbi_ppid == (unsigned)getppid());
    id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    assert(running && MSG(long, running, "activationPolicy") == policy);
    AXUIElementRef target = AXUIElementCreateApplication(pid);
    CFStringRef token = CFStringCreateWithCString(NULL, getenv("FIXTURE_ID"), kCFStringEncodingUTF8);
    for (int j = 0; j < 80; j++) {
        CFArrayRef list = readAttr(target, kAXWindowsAttribute);
        bool ready = list && CFArrayGetCount(list) == 3;
        for (int i = 0; ready && i < 3; i++)
            ready = eq(CFArrayGetValueAtIndex(list, i), kAXTitleAttribute, token);
        if (list)
            CFRelease(list);
        if (ready) {
            CFRelease(target);
            CFRelease(token);
            return running;
        }
        usleep(50000);
    }
    fprintf(stderr, "Three tagged AX windows unavailable\n");
    exit(2);
}
static CGRect actual(int i) {
    CGRect r;
    assert(i < n && frame(wins[i].ax, &r));
    return r;
}
static void geometry(void) {
    pump();
    assert(n == 3);
    const void *numbers[3];
    for (int i = 0; i < n; i++)
        numbers[i] = (void *)(uintptr_t)wins[i].id;
    ids = CFArrayCreate(NULL, numbers, 3, NULL);
    bool serverMatches = matches();
    CFRelease(ids);
    for (int i = 0; i < n; i++) {
        CGRect r = actual(i);
        Window *w = &wins[i];
        if (w->hidden)
            assert(r.origin.x == w->parked.x);
        else {
            if (!CGRectEqualToRect(r, w->last))
                fprintf(stderr, "window %d actual %.0f %.0f %.0f %.0f expected %.0f %.0f %.0f %.0f\n", i, r.origin.x,
                        r.origin.y, r.size.width, r.size.height, w->last.origin.x, w->last.origin.y, w->last.size.width,
                        w->last.size.height);
            assert(CGRectEqualToRect(r, w->last));
        }
    }
    assert(serverMatches);
}
static int focusFailures;
static void focused(int i) {
    AXUIElementRef system = AXUIElementCreateSystemWide();
    CFTypeRef frontApp = NULL;
    AXError frontErr = AXUIElementCopyAttributeValue(system, kAXFocusedApplicationAttribute, &frontApp);
    bool front = frontApp && CFEqual(frontApp, wins[i].application);
    CFTypeRef value = readAttr(wins[i].application, kAXFocusedWindowAttribute);
    int index = value ? find(value, wins[i].pid) : -1;
    if (!front || index != i || selected() != i) {
        pid_t frontPid = 0;
        if (frontApp && CFGetTypeID(frontApp) == AXUIElementGetTypeID())
            AXUIElementGetPid(frontApp, &frontPid);
        bool laterFront = false;
        AXError laterErr = kAXErrorSuccess;
        if (!front) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.15, false);
            CFTypeRef retry = NULL;
            laterErr = AXUIElementCopyAttributeValue(system, kAXFocusedApplicationAttribute, &retry);
            laterFront = retry && CFEqual(retry, wins[i].application);
            if (retry)
                CFRelease(retry);
        }
        CGWindowID wid = 0;
        if (value && CFGetTypeID(value) == AXUIElementGetTypeID())
            _AXUIElementGetWindow(value, &wid);
        printf("Focus mismatch expected=%d id=%u pid=%d selected=%d front=%d err=%d frontPid=%d later=%d laterErr=%d "
               "AX=%d id=%u main=%d\n",
               i, wins[i].id, wins[i].pid, selected(), front, (int)frontErr, frontPid, laterFront, (int)laterErr, index,
               wid, eq(wins[i].application, kAXMainWindowAttribute, wins[i].ax));
        focusFailures++;
    }
    if (frontApp)
        CFRelease(frontApp);
    CFRelease(system);
    if (value)
        CFRelease(value);
}
static void verifyRecovery(pid_t pid) {
    Record saved[3];
    assert(fread(saved, sizeof saved, 1, stdin) == 1);
    AXUIElementRef target = AXUIElementCreateApplication(pid);
    for (int j = 0; j < 60; j++) {
        CFArrayRef list = readAttr(target, kAXWindowsAttribute);
        int matches = 0;
        for (CFIndex k = 0; list && k < CFArrayGetCount(list); k++) {
            AXUIElementRef ax = CFArrayGetValueAtIndex(list, k);
            CGWindowID wid;
            CGRect r;
            if (!_AXUIElementGetWindow(ax, &wid) && frame(ax, &r))
                for (int i = 0; i < 3; i++)
                    if (saved[i].pid == pid && saved[i].id == wid && CGRectEqualToRect(saved[i].rect, r))
                        matches |= 1 << i;
        }
        if (list)
            CFRelease(list);
        if (matches == 7) {
            puts("Restored all three original frames by ID");
            CFRelease(target);
            return;
        }
        usleep(50000);
    }
    exit(3);
}
// Capture the real worker protocol without letting a worker consume the evidence.
static void expectRecord(int fd, pid_t pid, CGWindowID wid, CGRect rect) {
    Record r;
    assert(read(fd, &r, sizeof r) == sizeof r);
    assert(r.pid == pid && r.id == wid && CGRectEqualToRect(r.rect, rect));
}
static void regularLifecycle(void) {
    MSG(void, app, "finishLaunching");
    assert(load("tests/fixtures/latency.toml", &cfg));
    int fds[2];
    assert(!pipe(fds) && !fcntl(fds[0], F_SETFL, O_NONBLOCK));
    channel = fds[1];
    static pid_t pids[3];
    __block unsigned notices = 0;
    AXUIElementRef held = NULL, application = NULL;
    for (int round = 0; round <= 3; round++) {
        pid_t pid;
        assert(scanf("%d", &pid) == 1);
        // The previous exit is queued while the launcher starts the next app.
        if (round < 3) {
            pids[round] = pid;
            track(validateApp(pid, 0));
        } else
            assert(!pid);
        pump();
        if (round) {
            expectRecord(fds[0], pids[round - 1], 0, CGRectZero);
            assert(CFGetRetainCount(held) == 1 && CFGetRetainCount(application) == 1);
            CFRelease(held);
            CFRelease(application);
        }
        // Miss the first termination deliberately. Later notices are diagnostic only.
        if (round == 1) {
            id center = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
            listenNotification(center, "NSWorkspaceDidTerminateApplicationNotification", ^(id note) {
              id running = ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey);
              for (int i = 0; i < 3; i++)
                  if (MSG(pid_t, running, "processIdentifier") == pids[i])
                      notices |= 1u << i;
            });
        }
        if (!pid)
            break;
        assert(nw == 1 && n == 3 && watches[0].pid == pid);
        for (int i = 0; i < n; i++)
            expectRecord(fds[0], pid, wins[i].id, wins[i].original);
        if (round == 1) {
            // Simulate PID reuse with the same AX identities, the worst case
            // for a late callback. Keep the retired observer alive for replay.
            AXObserverRef old = (AXObserverRef)CFRetain(watches[0].observer);
            assert(watches[0].started);
            watches[0].started--;
            observe(pid);
            pump();
            assert(nw == 1 && n == 3 && watches[0].observer != old);
            expectRecord(fds[0], pid, 0, CGRectZero);
            for (int i = 0; i < n; i++)
                expectRecord(fds[0], pid, wins[i].id, wins[i].original);
            event(old, wins[0].ax, kAXUIElementDestroyedNotification, NULL);
            event(old, wins[0].ax, kAXWindowCreatedNotification, NULL);
            assert(n == 3 && !pending && !watches[0].dirty);
            CFRelease(old);
        }
        if (!round) {
            // A successful but incomplete list must preserve valid AX elements.
            omitWindows = true;
            observe(pid);
            pump();
            omitWindows = false;
            assert(n == 3);
            CGWindowID wid = wins[0].id;
            recordFocus(2);
            recordFocus(0);
            AXUIElementRef closed = CFRetain(wins[0].ax);
            AXObserverRef observer = watches[0].observer;
            assert(!AXObserverRemoveNotification(observer, closed, kAXUIElementDestroyedNotification));
            AXUIElementRef button = readAttr(closed, kAXCloseButtonAttribute);
            assert(button && !AXUIElementPerformAction(button, kAXPressAction));
            CFRelease(button);
            pump();
            observe(pid);
            pump();
            assert(n == 2 && selected() == 1 && CFGetRetainCount(closed) == 1);
            event(observer, closed, kAXUIElementDestroyedNotification, NULL);
            event(observer, closed, kAXUIElementDestroyedNotification, NULL);
            assert(n == 2 && !pending && !watches[0].dirty);
            expectRecord(fds[0], pid, wid, CGRectZero);
            CFRelease(closed);
        }
        Node *root = &spaces[current].root;
        for (int i = 0; i < n; i++) {
            Node *leaf = wins[i].leaf;
            assert(wins[i].pid == pid && leaf && leaf->index == i && leaf->parent == root);
            assert(leaf->prev ? leaf->prev->next == leaf : root->first == leaf);
            assert(leaf->next ? leaf->next->prev == leaf : root->last == leaf);
        }
        recordFocus(0);
        held = CFRetain(wins[0].ax);
        application = CFRetain(wins[0].application);
        puts("Ready");
    }
    assert(!nw && !n && selected() == -1);
    for (int k = 0; k < SPACES; k++)
        assert(!spaces[k].focus && !spaces[k].root.first && !spaces[k].root.last);
    Record extra;
    assert(read(fds[0], &extra, sizeof extra) < 0 && errno == EAGAIN);
    fprintf(stderr, "Automatic cleanup passed, first exit unobserved, later notices %d/2\n",
            !!(notices & 2) + !!(notices & 4));
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--recovery-worker"))
        return recoveryWorker();
    assert(argc == 3 && getenv("FIXTURE_ID"));
    alarm(45);
    setbuf(stdout, NULL);
    GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    pid_t pid = atoi(argv[2]);
    configureAX();
    if (!strcmp(argv[1], "regular")) {
        regularLifecycle();
        return 0;
    }
    validateApp(pid, 1);
    if (!strcmp(argv[1], "verify")) {
        verifyRecovery(pid);
        return 0;
    }
    assert(load("tests/fixtures/latency.toml", &cfg) && startRecovery(stop));
    observe(pid);
    geometry();
    if (!strcmp(argv[1], "scroll")) {
        assert(displayCount == 1);
        CGRect original[3];
        for (int i = 0; i < 3; i++)
            original[i] = actual(i);
        scrollMap = showWindowMap;
        scrollMotion = uiMotionEnabled;
        raiseWindow(0);
        pump();
        command("scroll smart");
        for (int i = 0; i < 3; i++) {
            command("scroll width 60");
            if (i < 2)
                command("focus right");
            pump();
            focused(i < 2 ? i + 1 : i);
        }
        command("scroll center");
        command("focus left");
        pump();
        focused(1);
        assert(fabs(CGRectGetMidX(actual(1)) - CGRectGetMidX(strip.area)) <= 2);
        double offset = spaces[current].offset;
        switchTo(1);
        pump();
        switchTo(0);
        pump();
        assert(fabs(spaces[current].offset - offset) < 1);
        scrollMotion = noMotion;
        for (int j = 0; j < 1000; j++) {
            id pool = GET(CLS("NSAutoreleasePool"), "new");
            if (!(j % 20))
                used = 0;
            command(j % 2 ? "focus left" : "focus right");
            assert(selected() == (j % 2 ? 1 : 2));
            if (j % 20 == 19)
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, false);
            MSG(void, pool, "drain");
        }
        pump();
        focused(1);
        command("move left");
        pump();
        assert(wins[1].rank == 1);
        command("resize width -50");
        pump();
        assert(fabs(actual(1).size.width - wins[1].stripWidth) <= 2);
        command("scroll off");
        geometry();
        for (int i = 0; i < 3; i++)
            assert(CGRectEqualToRect(actual(i), original[i]));
        printf("Scroll 1000 steps, focus failures %d\n", focusFailures);
        restore();
        return focusFailures != 0;
    }
    if (!strcmp(argv[1], "terminate")) {
        MSG(void, app, "finishLaunching");
        raiseWindow(0);
        command("layout floating");
        command("workspace 2");
        pump();
        id center = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
        __block bool noticed = false;
        listenNotification(center, "NSWorkspaceDidTerminateApplicationNotification", ^(id note) {
          id running = ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey);
          if (MSG(pid_t, running, "processIdentifier") == pid)
              noticed = true;
        });
        puts("Terminate fixture");
        assert(getchar() == 'x');
        for (int i = 0; i < 5 && (nw || !noticed); i++)
            pump();
        printf("Workspace termination notice %d\n", noticed);
        assert(!n && !nw && selected() == -1);
        for (int k = 0; k < SPACES; k++)
            assert(!spaces[k].focus && !spaces[k].root.first && !spaces[k].root.last);
        puts("Termination cleanup passed");
        return 0;
    }
    assert(!strcmp(argv[1], "exercise"));
    Record saved[3];
    for (int i = 0; i < 3; i++)
        saved[i] = (Record){pid, wins[i].id, wins[i].original};
    assert(fwrite(saved, sizeof saved, 1, stdout) == 1);
    puts("Discovery");
    printCalls();
    raiseWindow(0);
    pump();
    focused(0);
    CGRect tile = actual(0);
    for (int i = 0; i < 50; i++) {
        command(i % 2 ? "resize width -12" : "resize width +12");
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.035, false);
        assert(actual(0).size.width == tile.size.width + (i % 2 ? 0 : 12));
    }
    geometry();
    puts("Resize");
    printCalls();
    for (int i = 0; i < 10; i++) {
        command("focus right");
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.15, false);
        focused(1);
        command("focus left");
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.15, false);
        focused(0);
    }
    puts("Focus");
    printCalls();
    command("workspace 2");
    assert(current == 1);
    geometry();
    command("workspace 1");
    geometry();
    focused(0);
    command("fullscreen on");
    geometry();
    assert(wins[0].full && actual(0).size.width > tile.size.width);
    command("fullscreen off");
    geometry();
    assert(CGRectEqualToRect(actual(0), tile));
    puts("Workspace and tiled fullscreen");
    printCalls();
    startProfile();
    command("resize width -2000");
    pump();
    CGRect first = actual(0), second = actual(1), third = actual(2);
    double overlap = fmax(CGRectIntersection(first, second).size.width, CGRectIntersection(first, third).size.width);
    printf("Minimum target %.0f observed %.0f overlap %.0f layouts %d position %d size %d reads %d\n",
           wins[0].last.size.width, first.size.width, overlap, layouts, positions, sizes, reads);
    printCalls();
    assert(first.size.width >= 240 && !checkPending);
    assert(overlap == 0 && CGRectEqualToRect(first, wins[0].last));
    assert(!CGRectIntersectsRect(second, third));
    geometry();
    startProfile();
    for (int j = 0; j < 100; j++)
        command("resize width -12");
    pump();
    assert(!checkPending && !positions && !sizes && !costs.alloc && !costs.zero && !costs.grow && !costs.release);
    geometry();
    command("balance-sizes");
    geometry();
    assert(CGRectEqualToRect(actual(0), tile));
    command("layout v_tiles");
    geometry();
    command("resize height -2000");
    geometry();
    CGRect top = actual(0);
    printf("Height requested 1 settled %.0f learned %.0f\n", top.size.height, wins[0].minimum.height);
    assert(top.size.height >= 160 && top.size.height == wins[0].minimum.height);
    assert(!CGRectIntersectsRect(top, actual(1)) && !CGRectIntersectsRect(top, actual(2)) &&
           !CGRectIntersectsRect(actual(1), actual(2)));
    startProfile();
    command("resize height -12");
    geometry();
    assert(!checkPending && !positions && !sizes);
    command("balance-sizes");
    command("layout h_tiles");
    geometry();
    assert(CGRectEqualToRect(actual(0), tile));
    command("layout floating");
    geometry();
    assert(wins[0].floating);
    assert(setSize(&wins[0], CGSizeMake(380, 260)));
    pump();
    CGRect manual = actual(0);
    assert(manual.size.width == 380);
    command("fullscreen on");
    geometry();
    command("fullscreen off");
    geometry();
    assert(CGRectEqualToRect(actual(0), manual));
    command("layout tiling");
    geometry();
    command("workspace 2");
    geometry();
    puts("Rebalance, floating and parking");
    printCalls();
    printf("Focus failures %d\n", focusFailures);
    kill(getpid(), SIGKILL);
    return 1;
}
