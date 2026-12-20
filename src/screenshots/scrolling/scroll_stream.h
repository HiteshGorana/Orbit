#pragma once

// The stream delivers BGRA. Match the editor's sRGB RGBA bitmap without
// creating a CGImage for every frame. The bitmap is reused for the session.
static bool consumeScrollBuffer(ScrollPixels *p, CVPixelBufferRef buffer) {
    if (CVPixelBufferGetPixelFormatType(buffer) != kCVPixelFormatType_32BGRA ||
        CVPixelBufferGetWidth(buffer) != p->width || CVPixelBufferGetHeight(buffer) != p->height ||
        CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return false;
    const uint32_t *src = CVPixelBufferGetBaseAddress(buffer);
    size_t stride = CVPixelBufferGetBytesPerRow(buffer) / 4;
    uint32_t *dst = CGBitmapContextGetData(p->viewport);
    for (size_t y = 0; y < p->height; y++) {
        for (size_t x = 0; x < p->width; x++) {
            uint32_t v = src[y * stride + x];
            dst[y * p->width + x] = (v & 0xff00ff00u) | ((v & 255) << 16) | ((v >> 16) & 255);
        }
    }
    CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    return matchScrollFrame(p);
}
static void processScrollBuffer(CVPixelBufferRef buffer) {
    // Transfer ownership for one frame. No pixel storage is shared with UI
    // teardown. A cancelled job releases its own buffers on completion.
    ScrollPixels input = scrolling.data;
    scrolling.data.pixels = NULL;
    scrolling.data.viewport = NULL;
    scrolling.busy = true;
    unsigned token = generation;
    CVPixelBufferRetain(buffer);
    dispatch_async(scrollQueue(), ^{
      ScrollPixels result = input;
      bool ok = token == generation && consumeScrollBuffer(&result, buffer);
      CVPixelBufferRelease(buffer);
      dispatch_async(dispatch_get_main_queue(), ^{
        if (token != generation) {
            free(result.pixels);
            CGContextRelease(result.viewport);
            return;
        }
        scrolling.busy = false;
        scrolling.data = result;
        if (!ok)
            scrollStatus("No frame");
        else if (input.unmatched != result.unmatched || input.length != result.length || input.grown != result.grown)
            scrollStatus(NULL);
        if (scrolling.pending) {
            CVPixelBufferRef latest = scrolling.pending;
            scrolling.pending = NULL;
            processScrollBuffer(latest);
            CVPixelBufferRelease(latest);
        } else if (scrolling.finishing)
            finishScroll();
      });
    });
}
// SCStream delivers on the main queue. Keep at most the latest waiting
// frame so a burst of wheel events cannot build a backlog.
static void scrollSample(id self, SEL cmd, id stream, CMSampleBufferRef sample, long type) {
    (void)cmd;
    if (self != scrolling.output || stream != scrolling.stream || type || scrolling.finishing || scrolling.exporting ||
        !CMSampleBufferDataIsReady(sample))
        return;
    CVPixelBufferRef buffer = CMSampleBufferGetImageBuffer(sample);
    if (!buffer)
        return;
    if (!scrolling.busy)
        processScrollBuffer(buffer);
    else {
        CVPixelBufferRelease(scrolling.pending);
        scrolling.pending = CVPixelBufferRetain(buffer);
    }
}
static void startScrollStream(id filter, id config) {
    static Class outputClass;
    if (!outputClass) {
        outputClass = objc_allocateClassPair(CLS("NSObject"), "OrbitScrollOutput", 0);
        class_addProtocol(outputClass, objc_getProtocol("SCStreamOutput"));
        class_addMethod(outputClass, sel_registerName("stream:didOutputSampleBuffer:ofType:"), (IMP)scrollSample,
                        "v@:@@q");
        objc_registerClassPair(outputClass);
    }
    ONE(void, config, "setPixelFormat:", unsigned, kCVPixelFormatType_32BGRA);
    ONE(void, config, "setColorSpaceName:", CFStringRef, kCGColorSpaceSRGB);
    ONE(void, config, "setQueueDepth:", long, 3);
    ONE(void, config, "setMinimumFrameInterval:", CMTime, CMTimeMake(1, 12));
    scrolling.output = GET(outputClass, "new");
    scrolling.stream = ((id (*)(id, SEL, id, id, id))objc_msgSend)(
        GET(CLS("SCStream"), "alloc"), sel_registerName("initWithFilter:configuration:delegate:"), filter, config,
        NULL);
    BOOL added = ((BOOL (*)(id, SEL, id, long, dispatch_queue_t, id *))objc_msgSend)(
        scrolling.stream, sel_registerName("addStreamOutput:type:sampleHandlerQueue:error:"), scrolling.output, 0,
        dispatch_get_main_queue(), NULL);
    if (!added) {
        scrollStatus("Scroll unavailable");
        return;
    }
    unsigned token = generation;
    void (^started)(id) = ^(id error) {
      if (error)
          dispatch_async(dispatch_get_main_queue(), ^{
            if (generation == token)
                scrollStatus("Scroll unavailable");
          });
    };
    ONE(void, scrolling.stream, "startCaptureWithCompletionHandler:", id, (id)started);
}
static void configureScroll(id content) {
    id displays = GET(content, "displays"), apps = GET(content, "applications");
    id display = NULL, worker = NULL;
    for (unsigned long i = 0; i < MSG(unsigned long, displays, "count"); i++) {
        id d = ONE(id, displays, "objectAtIndex:", unsigned long, i);
        if (MSG(CGDirectDisplayID, d, "displayID") == editor.active->display)
            display = d;
    }
    for (unsigned long i = 0; i < MSG(unsigned long, apps, "count"); i++) {
        id app = ONE(id, apps, "objectAtIndex:", unsigned long, i);
        if (MSG(pid_t, app, "processID") == getpid())
            worker = app;
    }
    if (!display || !worker) {
        scrollStatus("No capture");
        return;
    }
    id filter = ((id (*)(id, SEL, id, id, id))objc_msgSend)(
        GET(CLS("SCContentFilter"), "alloc"),
        sel_registerName("initWithDisplay:excludingApplications:exceptingWindows:"), display,
        ONE(id, CLS("NSArray"), "arrayWithObject:", id, worker), GET(CLS("NSArray"), "array"));
    id config = GET(CLS("SCStreamConfiguration"), "new");
    CGRect pixels = pixelRect(editor.active, editor.crop);
    pixels.origin.y = CGImageGetHeight(editor.active->image) - CGRectGetMaxY(pixels);
    double scale = editor.active->scale;
    CGRect crop = CGRectApplyAffineTransform(pixels, CGAffineTransformMakeScale(1 / scale, 1 / scale));
    ONE(void, config, "setSourceRect:", CGRect, crop);
    ONE(void, config, "setWidth:", size_t, scrolling.data.width);
    ONE(void, config, "setHeight:", size_t, scrolling.data.height);
    ONE(void, config, "setShowsCursor:", BOOL, NO);
    startScrollStream(filter, config);
    MSG(void, config, "release");
    MSG(void, filter, "release");
}

static void requestScrollStream(unsigned token) {
    ((void (*)(id, SEL, BOOL, BOOL, void (^)(id, id)))objc_msgSend)(
        (id)CLS("SCShareableContent"),
        sel_registerName("getShareableContentExcludingDesktopWindows:onScreenWindowsOnly:completionHandler:"), NO, YES,
        ^(id content, id error) {
          (void)error;
          MSG(void, content, "retain");
          dispatch_async(dispatch_get_main_queue(), ^{
            if (generation == token)
                configureScroll(content);
            MSG(void, content, "release");
          });
        });
}
