#pragma once

extern id const NSModalPanelRunLoopMode;

static bool setupHasAccess(void) { return isPreview() ? setup.granted : AXIsProcessTrusted(); }
static void checkAccess(void) {
    if (setup.page == Access && setup.granted != setupHasAccess())
        setupPage(Access);
}
static void stopAccessTimer(void) {
    MSG(void, setup.timer, "invalidate");
    setup.timer = NULL;
}
static void watchAccess(void) {
    setup.timer = ((id (*)(id, SEL, double, BOOL, void (^)(id)))objc_msgSend)(
        (id)CLS("NSTimer"), sel_registerName("timerWithTimeInterval:repeats:block:"), .6, YES, ^(id timer) {
          (void)timer;
          checkAccess();
        });
    ((void (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSRunLoop"), "mainRunLoop"),
                                              sel_registerName("addTimer:forMode:"), setup.timer,
                                              NSModalPanelRunLoopMode);
}

static void requestAccess(void) {
    CFDictionaryRef options =
        CFDictionaryCreate(NULL, (const void *[]){kAXTrustedCheckOptionPrompt}, (const void *[]){kCFBooleanTrue}, 1,
                           &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    AXIsProcessTrustedWithOptions(options);
    CFRelease(options);
    id url = ONE(id, CLS("NSURL"), "URLWithString:", id,
                 STR("x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"));
    ONE(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "openURL:", id, url);
}
