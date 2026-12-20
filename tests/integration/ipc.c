#include <assert.h>
#include "orbit.h"
static int lists, ids, writes, failures;
static CFArrayRef failedList;
static AXError listMock(AXUIElementRef app, CFStringRef attr, CFTypeRef *out) {
    assert(app && CFEqual(attr, kAXWindowsAttribute));
    lists++;
    if (lists <= failures) {
        if (failedList)
            *out = CFRetain(failedList);
        return kAXErrorCannotComplete;
    }
    const void *items[] = {kCFBooleanTrue, kCFBooleanFalse};
    *out = CFArrayCreate(NULL, items, 2, &kCFTypeArrayCallBacks);
    return kAXErrorSuccess;
}
static AXError idMock(AXUIElementRef ax, CGWindowID *id) {
    ids++;
    *id = (CFTypeRef)ax == kCFBooleanTrue ? 2 : 1;
    return kAXErrorSuccess;
}
static AXError restoreMock(AXUIElementRef ax, CFStringRef attr, CFTypeRef value) {
    assert((CFTypeRef)ax == (writes < 2 ? kCFBooleanFalse : kCFBooleanTrue));
    if (writes % 2) {
        CGPoint p;
        assert(CFEqual(attr, kAXPositionAttribute) && AXValueGetValue(value, kAXValueCGPointType, &p));
        assert(p.x == 1 + writes / 2);
    } else
        assert(CFEqual(attr, kAXSizeAttribute));
    writes++;
    return kAXErrorSuccess;
}
#define AXUIElementCopyAttributeValue listMock
#define _AXUIElementGetWindow idMock
#define AXUIElementSetAttributeValue restoreMock
#include "recovery.c"

static void checkRecovery(void) {
    Record batch[] = {{getpid(), 1, CGRectMake(1, 0, 10, 10)},
                      {getpid(), 2, CGRectMake(2, 0, 10, 10)},
                      {getpid(), 3, CGRectMake(3, 0, 10, 10)}};
    for (failures = 0; failures <= 2; failures++) {
        lists = ids = writes = 0;
        recover(batch, 3);
        assert(lists == (failures ? 2 : 1));
        assert(ids == (failures == 2 ? 0 : 2));
        assert(writes == (failures == 2 ? 0 : 4));
    }
    failedList = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    failures = 1;
    lists = ids = writes = 0;
    recover(batch, 1);
    assert(lists == 2 && ids == 2 && writes == 2 && CFGetRetainCount(failedList) == 1);
    failures = 2;
    for (int n = 1; n <= 2; n++) {
        lists = ids = writes = 0;
        recover(batch, n);
        assert(lists == 2 && !ids && !writes && CFGetRetainCount(failedList) == 1);
    }
    CFRelease(failedList);
    failedList = NULL;
}

// The child never drains stdin. A full pipe must not trap the event loop.
static void failed(void) {
    assert(!remember(1, 1, CGRectMake(0, 0, 1, 1)));
    puts("Recovery failure delivered on the main queue");
    exit(0);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--recovery-worker")) {
        if (getenv("ORBIT_WORKER_EXIT"))
            return 1;
        char c;
        sleep(2);
        while (read(STDIN_FILENO, &c, 1) > 0) {
        }
        return 0;
    }
    checkRecovery();
    alarm(5);
    assert(startRecovery(failed));
    if (!getenv("ORBIT_WORKER_EXIT")) {
        double start = CFAbsoluteTimeGetCurrent();
        int i;
        for (i = 1; i <= 100000; i++)
            if (!remember(1, i, CGRectMake(1, 1, 1, 1)))
                break;
        assert(i > 1 && i <= 100000 && CFAbsoluteTimeGetCurrent() - start < 1.5);
    }
    dispatch_main();
}
