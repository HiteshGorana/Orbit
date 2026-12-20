#pragma once

static void captureFailure(const char *reason, bool offerSettings) {
    // Ignore late frames, but finish the worker only after the alert closes.
    generation++;
    stopCaptureTap();
    if (editor.monitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, editor.monitor);
        editor.monitor = NULL;
        aimAt(NULL, CGPointZero);
        for (size_t i = 0; i < editor.count; i++)
            ONE(void, editor.screens[i].window, "orderOut:", id, NULL);
    }
    id alert = GET(CLS("NSAlert"), "new");
    ONE(void, alert, "setMessageText:", id, STR("Unable to capture the screen"));
    ONE(void, alert, "setInformativeText:", id, STR(reason));
    ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", BOOL, YES);
    if (offerSettings) {
        ONE(id, alert, "addButtonWithTitle:", id, STR("Open System Settings"));
        ONE(id, alert, "addButtonWithTitle:", id, STR("Cancel"));
    }
    long response = MSG(long, alert, "runModal");
    if (offerSettings && response == 1000) { // NSAlertFirstButtonReturn
        id url = ONE(id, CLS("NSURL"), "URLWithString:", id,
                     STR("x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"));
        ONE(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "openURL:", id, url);
    }
    MSG(void, alert, "release");
    cancelCapture();
}

static void failure(const char *reason) { captureFailure(reason, false); }

// All callbacks cross back to the main queue before touching the editor.
// A display change or dismissal invalidates every outstanding completion.
static void received(unsigned token, size_t index, CGImageRef image) {
    if (token != generation)
        return;
    if (!image) {
        captureFailure("Check Screen & System Audio Recording access for Orbit in System Settings, then try again.",
                       true);
        return;
    }
    editor.screens[index].image = CGImageRetain(image);
    if (++editor.ready != editor.count)
        return;
    editor.awaitingFrames = false;
    for (size_t i = 0; i < editor.count; i++) {
        ONE(void, editor.screens[i].window, "setOpaque:", BOOL, YES);
        redraw(&editor.screens[i]);
    }
    // ScreenCaptureKit can still be asking for consent after preflight succeeds.
    // Only take focus and intercept clicks once every display has delivered an image.
    showEditor();
}
static void captureDisplays(id content, unsigned token) {
    if (token != generation)
        return;
    id displays = GET(content, "displays");
    for (size_t i = 0; i < editor.count; i++) {
        Surface *screen = &editor.screens[i];
        id display = NULL;
        for (unsigned long j = 0; j < MSG(unsigned long, displays, "count"); j++) {
            id candidate = ONE(id, displays, "objectAtIndex:", unsigned long, j);
            if (MSG(CGDirectDisplayID, candidate, "displayID") == screen->display) {
                display = candidate;
                break;
            }
        }
        if (!display) {
            received(token, i, NULL);
            return;
        }
        id filter = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("SCContentFilter"), "alloc"),
                                                            sel_registerName("initWithDisplay:excludingWindows:"),
                                                            display, GET(CLS("NSArray"), "array"));
        id config = GET(CLS("SCStreamConfiguration"), "new");
        ONE(void, config, "setWidth:", size_t, round(screen->bounds.size.width * screen->scale));
        ONE(void, config, "setHeight:", size_t, round(screen->bounds.size.height * screen->scale));
        ONE(void, config, "setPixelFormat:", unsigned int, 0x42475241u); // kCVPixelFormatType_32BGRA
        ONE(void, config, "setShowsCursor:", BOOL, NO);
        ((void (*)(id, SEL, id, id, void (^)(CGImageRef, id)))objc_msgSend)(
            (id)CLS("SCScreenshotManager"), sel_registerName("captureImageWithFilter:configuration:completionHandler:"),
            filter, config, ^(CGImageRef image, id error) {
              (void)error;
              CGImageRetain(image);
              dispatch_async(dispatch_get_main_queue(), ^{
                received(token, i, image);
                CGImageRelease(image);
              });
            });
        MSG(void, config, "release");
        MSG(void, filter, "release");
    }
}
static void requestDisplays(unsigned token) {
    ((void (*)(id, SEL, BOOL, BOOL, void (^)(id, id)))objc_msgSend)(
        (id)CLS("SCShareableContent"),
        sel_registerName("getShareableContentExcludingDesktopWindows:onScreenWindowsOnly:completionHandler:"), NO, YES,
        ^(id content, id error) {
          (void)error;
          MSG(void, content, "retain");
          dispatch_async(dispatch_get_main_queue(), ^{
            captureDisplays(content, token);
            MSG(void, content, "release");
          });
        });
}
// A single display needs no shareable-content lookup or AppKit coordinate conversion.
static id singleDisplayConfig(void) {
    if (editor.count != 1 || !CGRectEqualToRect(editor.screens->frame, editor.screens->bounds))
        return NULL;
    id config = GET(CLS("SCScreenshotConfiguration"), "new");
    Surface *screen = editor.screens;
    ONE(void, config, "setWidth:", long, lround(screen->bounds.size.width * screen->scale));
    ONE(void, config, "setHeight:", long, lround(screen->bounds.size.height * screen->scale));
    ONE(void, config, "setShowsCursor:", BOOL, NO);
    ONE(void, config, "setDynamicRange:", long, 0); // SCScreenshotDynamicRangeSDR
    return config;
}
static void receivedSingleDisplay(unsigned token, CGImageRef image) {
    if (token != generation)
        return;
    Surface *screen = editor.screens;
    if (!image || CGImageGetWidth(image) != round(screen->bounds.size.width * screen->scale) ||
        CGImageGetHeight(image) != round(screen->bounds.size.height * screen->scale)) {
        requestDisplays(token);
        return;
    }
    received(token, 0, image);
}
static bool captureSingleDisplay(unsigned token) {
    if (__builtin_available(macOS 26.0, *)) {
        id config = singleDisplayConfig();
        if (!config)
            return false;
        ((void (*)(id, SEL, CGRect, id, void (^)(id, id)))objc_msgSend)(
            (id)CLS("SCScreenshotManager"),
            sel_registerName("captureScreenshotWithRect:configuration:completionHandler:"), editor.screens->bounds,
            config, ^(id output, id error) {
              (void)error;
              CGImageRef image = CGImageRetain(MSG(CGImageRef, output, "sdrImage"));
              dispatch_async(dispatch_get_main_queue(), ^{
                receivedSingleDisplay(token, image);
                CGImageRelease(image);
              });
            });
        MSG(void, config, "release");
        return true;
    }
    return false;
}
void beginCapture(void (*finished)(void), id icon) {
    if (captureActive())
        return;
    editor = (Editor){.finished = finished, .icon = icon, .hover = -1};
    unsigned token = ++generation;
    if (__builtin_available(macOS 14.0, *)) {
        id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id,
                        STR("/System/Library/Frameworks/ScreenCaptureKit.framework"));
        if (!MSG(BOOL, bundle, "load") || !CLS("SCScreenshotManager")) {
            failure("ScreenCaptureKit is unavailable.");
            return;
        }
    } else {
        failure("Screenshot capture requires macOS 14 or later.");
        return;
    }
    bool authorized = CGPreflightScreenCaptureAccess();
    if (generation != token)
        return;
    if (!authorized) {
        captureFailure("Allow Orbit in System Settings → Privacy & Security → Screen & System Audio Recording, "
                       "then reopen Orbit.",
                       true);
        return;
    }
    id screens = GET(CLS("NSScreen"), "screens");
    size_t count = MSG(unsigned long, screens, "count");
    editor.screens = calloc(count, sizeof *editor.screens);
    if (!count || !editor.screens) {
        failure("No screen is available for capture.");
        return;
    }
    editor.count = count;
    for (size_t i = 0; i < count; i++) {
        id screen = ONE(id, screens, "objectAtIndex:", unsigned long, i);
        id number = ONE(id, GET(screen, "deviceDescription"), "objectForKey:", id, STR("NSScreenNumber"));
        CGRect frame = rect(screen, "frame");
        editor.screens[i] = (Surface){.frame = frame,
                                      .bounds = {CGPointZero, frame.size},
                                      .display = MSG(unsigned, number, "unsignedIntValue"),
                                      .scale = MSG(double, screen, "backingScaleFactor")};
    }
    // Bound the time that a stalled capture can suspend mode bindings.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      if (token == generation && editor.awaitingFrames) {
          // A system consent prompt may still be open. Never take focus from it.
          fprintf(stderr, "Screen capture timed out. Try again.\n");
          cancelCapture();
      }
    });
    if (!captureSingleDisplay(token))
        requestDisplays(token);
    prepareEditor();
}
