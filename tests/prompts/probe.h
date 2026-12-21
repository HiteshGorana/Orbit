// Only replace an exact, seeded value in a disposable process supplied by the fixture runner.
static int probeExpansion(pid_t pid) {
    if (pid > 1 && MSG(pid_t, expansionApp(), "processIdentifier") != pid) {
        AXUIElementRef fixture = AXUIElementCreateApplication(pid);
        AXUIElementSetAttributeValue(fixture, kAXFrontmostAttribute, kCFBooleanTrue);
        CFRelease(fixture);
        pump(.3);
    }
    if (pid <= 1 || MSG(pid_t, expansionApp(), "processIdentifier") != pid) {
        puts("Fixture does not have focus");
        return 2;
    }
    AXUIElementRef field = expansionFocus(pid);
    if (!field) {
        puts("No supported editable AX field");
        return 3;
    }
    CFTypeRef value = expansionAttr(field, kAXValueAttribute);
    if (!value || !CFEqual(value, CFSTR(":orbitprobe"))) {
        puts("Unexpected fixture value");
        return 4;
    }
    CFRelease(value);
    CFRelease(field);
    int i = promptsCreateItem(&pm.store, "Fixture", "", "Hello 😀\n{{cursor}}world", NULL, false, 1);
    assert(i >= 0);
    strlcpy(pm.store.items[i].trigger.keys, ":orbitprobe", 128);
    expansion.started = true;
    expansionRebuild();
    printf("tap %d, layout %d, observer %d, field %d\n", !!expansion.tap, expansion.layout, !!expansion.observer,
           !!expansion.field);
    if (!expansion.field)
        return 5;
    CGEventRef event = CGEventCreateKeyboardEvent(NULL, kVK_ANSI_A, true);
    CGEventSetFlags(event, 0);
    UniChar colon = 58;
    CGEventKeyboardSetUnicodeString(event, 1, &colon);
    assert(expansion.layout);
    expansionKey(NULL, kCGEventKeyDown, event, NULL);
    assert(!expansion.buffer.length);
    for (int pass = 0; pass < 12; pass++) {
        uint64_t start = 0;
        for (const char *s = ":orbitprobe"; *s; s++) {
            UniChar c = *s;
            CGEventKeyboardSetUnicodeString(event, 1, &c);
            start = clock_gettime_nsec_np(CLOCK_MONOTONIC);
            expansionCharacter(event);
        }
        if (pass < 2) {
            if (!pass)
                expansionKey(NULL, kCGEventLeftMouseDown, event, NULL);
            else {
                expansionDetach();
                expansionActivate();
            }
            pump(.05);
            assert(!expansion.original);
            continue;
        }
        while (!expansion.original && clock_gettime_nsec_np(CLOCK_MONOTONIC) - start < 500 * NSEC_PER_MSEC)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .001, true);
        if (!expansion.original) {
            puts("No verified replacement");
            return 6;
        }
        uint64_t elapsed = clock_gettime_nsec_np(CLOCK_MONOTONIC) - start;
        pump(.04);
        assert(expansionVerify(&expansion.undo));
        assert(CFEqual(expansion.undo.expected, CFSTR("Hello 😀\nworld")) && expansion.undo.caret == 9);
        expansionUndo(NULL, NULL, NULL);
        pump(.15);
        assert(!expansion.original);
        printf("expansion us %llu\n", elapsed / 1000);
        fflush(stdout);
    }
    CFRelease(event);
    return 0;
}

#include <libproc.h>
static void probeIdle(void) {
    pump(.5);
    struct rusage_info_v4 info;
    assert(proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&info) == 0);
    uint64_t cpu = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
    pump(2);
    printf("physical bytes %llu, idle cpu ns over 2s %llu\n", info.ri_phys_footprint,
           clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - cpu);
}
static int probeStore(void) {
    probeIdle();
    promptsStoreInit(&pm.store);
    for (int i = 0; i < 1000; i++) {
        char name[40];
        snprintf(name, sizeof name, "Item %04d", i);
        int item = promptsCreateItem(&pm.store, name, "", "Fixture content", NULL, false, 1);
        assert(item == i);
        snprintf(pm.store.items[i].trigger.keys, 128, ":orbitfixture%04d", i);
        strlcpy(pm.store.items[i].trigger.apps, "invalid.test.fixture", 128);
    }
    expansion.started = true;
    expansionRebuild();
    assert(expansion.tap && expansion.index.count == 1000 && !pm.panel);
    probeIdle();
    return 0;
}
