// Only the latency executable includes this file. Keys are constant AX strings.
typedef struct {
    const char *op;
    CFStringRef key;
    int count;
    double us[8192];
} Series;
static Series calls[64];
static int used;
static void sampleAX(const char *op, CFStringRef key, uint64_t ns) {
    int i = 0;
    while (i < used && (calls[i].key != key || strcmp(calls[i].op, op)))
        i++;
    if (i == used) {
        assert(used < 64);
        used++;
        calls[i].op = op;
        calls[i].key = key;
        calls[i].count = 0;
    }
    Series *s = &calls[i];
    assert(s->count < 8192);
    s->us[s->count++] = ns / 1000.;
}
#define PROFILE(fn, key, ...)                                                                                          \
    ({                                                                                                                 \
        uint64_t beginAX = now();                                                                                      \
        __auto_type resultAX = fn(__VA_ARGS__);                                                                        \
        sampleAX(#fn, key, now() - beginAX);                                                                           \
        resultAX;                                                                                                      \
    })
#define AXObserverAddNotification(o, e, k, c) PROFILE(AXObserverAddNotification, k, o, e, k, c)
#define AXUIElementIsAttributeSettable(e, k, v) PROFILE(AXUIElementIsAttributeSettable, k, e, k, v)
#define AXUIElementPerformAction(e, k) PROFILE(AXUIElementPerformAction, k, e, k)
#define AXObserverCreate(...) PROFILE(AXObserverCreate, NULL, __VA_ARGS__)
#define AXObserverGetRunLoopSource(...) PROFILE(AXObserverGetRunLoopSource, NULL, __VA_ARGS__)
#define AXUIElementCreateApplication(...) PROFILE(AXUIElementCreateApplication, NULL, __VA_ARGS__)
#define AXUIElementCreateSystemWide(...) PROFILE(AXUIElementCreateSystemWide, NULL, __VA_ARGS__)
#define AXUIElementSetMessagingTimeout(...) PROFILE(AXUIElementSetMessagingTimeout, NULL, __VA_ARGS__)
#define AXValueCreate(...) PROFILE(AXValueCreate, NULL, __VA_ARGS__)
#define AXValueGetTypeID(...) PROFILE(AXValueGetTypeID, NULL, __VA_ARGS__)
#define AXValueGetValue(...) PROFILE(AXValueGetValue, NULL, __VA_ARGS__)
#define _AXUIElementGetWindow(...) PROFILE(_AXUIElementGetWindow, NULL, __VA_ARGS__)
#define AXIsProcessTrustedWithOptions(...) PROFILE(AXIsProcessTrustedWithOptions, NULL, __VA_ARGS__)
#define AXUIElementCopyMultipleAttributeValues(...) PROFILE(AXUIElementCopyMultipleAttributeValues, NULL, __VA_ARGS__)
