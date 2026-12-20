// Exercise the toolbar click without requesting access to real screen contents.
static void skipShareableContent(id self, SEL cmd, BOOL desktop, BOOL onScreen, void (^reply)(id, id)) {
    (void)self;
    (void)cmd;
    (void)desktop;
    (void)onScreen;
    (void)reply;
}
static OSStatus sendScrollKey(unsigned token, bool escape) {
    EventRef event;
    EventHotKeyID key = {0x41534352, token * 2 + escape};
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, GetCurrentEventTime(), 0, &event));
    assert(!SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    OSStatus status = SendEventToEventTarget(event, GetApplicationEventTarget());
    ReleaseEvent(event);
    return status;
}
static void checkScroll(void) {
    perform(Text);
    assert(editor.formatPanel && !MSG(BOOL, editor.formatPanel, "isHidden"));
    int format = currentFormat();
    double size = currentSize();
    CGRect bar = editor.bar, crop = editor.crop;
    assert(CGRectGetMaxX(buttonRect(Number)) < CGRectGetMinX(buttonRect(ScrollCapture)));
    assert(CGRectGetMaxX(buttonRect(ScrollCapture)) < CGRectGetMinX(buttonRect(Undo)));
    if (__builtin_available(macOS 14.0, *)) {
        Method request = class_getClassMethod(
            CLS("SCShareableContent"),
            sel_registerName("getShareableContentExcludingDesktopWindows:onScreenWindowsOnly:completionHandler:"));
        assert(request);
        IMP original = method_setImplementation(request, (IMP)skipShareableContent);
        CGRect button = buttonRect(ScrollCapture);
        clickCanvas(editor.active, CGPointMake(CGRectGetMidX(button), CGRectGetMidY(button)));
        method_setImplementation(request, original);
    } else
        assert(startScrollController());
    id other = editor.screens[0].window;
    assert(!MSG(BOOL, other, "isVisible"));
    assert(MSG(BOOL, scrolling.window, "isVisible"));
    unsigned long behavior = MSG(unsigned long, editor.active->window, "collectionBehavior");
    assert((MSG(unsigned long, scrolling.window, "collectionBehavior") & behavior) == behavior);
    assert(GET(scrolling.window, "parentWindow") == editor.active->window);
    assert(!MSG(BOOL, scrolling.window, "ignoresMouseEvents"));
    assert(scrolling.window && MSG(BOOL, editor.toolbar, "isHidden"));
    assert(!editor.formatPanel || MSG(BOOL, editor.formatPanel, "isHidden"));
    assert(scrolling.data.length == 800 && scrolling.data.width == 1400);
    assert(CGRectContainsRect(editor.active->frame, rect(scrolling.window, "frame")));
    assert(GET(scrolling.arrow, "image") && GET(scrolling.done, "image") && GET(scrolling.cancel, "image"));
    assert(rect(scrolling.window, "frame").size.height == 44);
    assert(MSG(BOOL, editor.active->window, "ignoresMouseEvents"));
    assert(!editor.active->bgShown && !GET(GET(editor.active->view, "layer"), "contents"));
    if (__builtin_available(macOS 14.0, *)) {
        assert(scrolling.handler && scrolling.keys[0] && scrolling.keys[1]);
        MSG(void, scrolling.window, "resignKeyWindow");
        assert(sendScrollKey(generation - 1, true) == eventNotHandledErr && scrolling.window);
        assert(!sendScrollKey(generation, true));
        assert(!scrolling.handler && !scrolling.keys[0] && !scrolling.keys[1]);
    } else
        checkKey(kVK_Escape, 0);
    assert(!scrolling.window && !scrolling.data.pixels && !MSG(BOOL, editor.toolbar, "isHidden"));
    assert(editor.active->bgShown && GET(GET(editor.active->view, "layer"), "contents") == (id)editor.active->image);
    assert(editor.tool == Text && editor.formatPanel && !MSG(BOOL, editor.formatPanel, "isHidden"));
    assert(currentFormat() == format && currentSize() == size);
    perform(SelectTool);
    assert(!MSG(BOOL, editor.active->window, "ignoresMouseEvents"));
    assert(MSG(BOOL, other, "isVisible"));
    assert(CGRectEqualToRect(bar, editor.bar) && CGRectEqualToRect(crop, editor.crop));
}
static void checkAmbiguousScroll(void) {
    uint32_t a[64], b[64];
    for (int i = 0; i < 64; i++) {
        a[i] = i % 2 ? 0xff : 0;
        b[i] = a[i] ^ 0xff;
    }
    bool horizontal = false, reverse = false;
    for (int axis = 0; axis < 2; axis++) {
        ScrollPixels pixels = {.width = axis ? 64 : 1, .height = axis ? 1 : 64, .pixels = a, .length = axis ? 1 : 64};
        assert(scrollOffset(&pixels, b, &horizontal, &reverse) == SIZE_MAX);
    }
    scrolling = (ScrollCaptureState){0};
}
static void waitForScroll(void) {
    // Follow the image tasks and their main-queue callbacks in FIFO order.
    __block bool drained = false;
    dispatch_async(scrollQueue(), ^{
      dispatch_async(dispatch_get_main_queue(), ^{
        drained = true;
      });
    });
    double deadline = CFAbsoluteTimeGetCurrent() + 3;
    while (!drained && CFAbsoluteTimeGetCurrent() < deadline)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, true);
    assert(drained);
}
static void clickDone(void) {
    CGRect frame = rect(scrolling.done, "frame");
    clickWindow(scrolling.window, CGPointMake(CGRectGetMidX(frame), CGRectGetMidY(frame)));
}
static CMSampleBufferRef makeScrollSample(CGImageRef image) {
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    CVPixelBufferRef buffer;
    assert(!CVPixelBufferCreate(NULL, w, h, kCVPixelFormatType_32BGRA, NULL, &buffer));
    assert(!CVPixelBufferLockBaseAddress(buffer, 0));
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx =
        CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buffer), w, h, 8, CVPixelBufferGetBytesPerRow(buffer), space,
                              kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), image);
    CGContextRelease(ctx);
    CGColorSpaceRelease(space);
    CVPixelBufferUnlockBaseAddress(buffer, 0);
    CMVideoFormatDescriptionRef format;
    assert(!CMVideoFormatDescriptionCreateForImageBuffer(NULL, buffer, &format));
    CMSampleBufferRef sample;
    CMSampleTimingInfo time = {kCMTimeInvalid, kCMTimeZero, kCMTimeInvalid};
    assert(!CMSampleBufferCreateReadyWithImageBuffer(NULL, buffer, format, &time, &sample));
    CFRelease(format);
    CVPixelBufferRelease(buffer);
    return sample;
}
static void sendScrollSample(CGImageRef image) {
    CMSampleBufferRef sample = makeScrollSample(image);
    scrollSample(scrolling.output, NULL, scrolling.stream, sample, 0);
    CFRelease(sample);
}
static bool appendScrollFrame(CGImageRef image) {
    ScrollPixels *p = &scrolling.data;
    if (!p->viewport && !prepareScroll(p))
        return false;
    CGContextDrawImage(p->viewport, CGRectMake(0, 0, p->width, p->height), image);
    return matchScrollFrame(p);
}
static void checkScrollChrome(bool horizontal, bool reverse) {
    const int side = 400, step = 57;
    ScrollPixels p = {.width = side, .height = side};
    assert(prepareScroll(&p));
    uint32_t *frame = CGBitmapContextGetData(p.viewport);
    for (int n = 0; n <= 3; n++) {
        int offset = (reverse ? 3 - n : n) * step;
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side; x++) {
                int line = horizontal ? x : y, cross = horizontal ? y : x;
                uint32_t pixel = (line + offset) * 375827u + cross * 139u;
                if (line < 44 || line >= side - 36)
                    pixel = 0xff000000u + line;
                if (cross >= side - 12)
                    pixel = n;
                if (cross > 80 && cross < 108 && line > 90 && line < 120)
                    pixel = 0xaaaaaa;
                frame[y * side + x] = pixel;
            }
        assert(matchScrollFrame(&p) && !p.unmatched);
        assert(p.length == (size_t)(side + n * step));
    }
    assert(p.horizontal == horizontal && p.reverse == reverse);
    for (int i = 0; i < (int)p.length; i++) {
        int line = i < 44 ? i : i >= (int)p.length - 36 ? i - 3 * step : -1;
        uint32_t expected = line >= 0 ? 0xff000000u + line : i * 375827u + 200 * 139u;
        size_t index = horizontal ? 200 * scrollStride(&p) + i : i * scrollStride(&p) + 200;
        assert(scrollOrigin(&p)[index] == expected);
    }
    CGContextRelease(p.viewport);
    free(p.pixels);
}
static void checkScrollContrast(void) {
    ScrollPixels p = {.width = 128, .height = 128};
    assert(prepareScroll(&p));
    uint32_t *frame = CGBitmapContextGetData(p.viewport);
    for (int n = 0; n < 3; n++) {
        for (int i = 0; i < 128 * 128; i++)
            frame[i] = n == 2 ? 0xffffff : 0xeeeeee + ((i + n * 128) % 7);
        assert(matchScrollFrame(&p) && !p.grown && p.length == 128);
    }
    memcpy(frame, p.pixels, 128 * 128 * 4);
    for (int y = 60; y < 80; y++)
        for (int x = 60; x < 80; x++)
            frame[y * 128 + x] = (x + y) * 1723;
    assert(matchScrollFrame(&p) && !p.grown && !p.unmatched);
    CGContextRelease(p.viewport);
    free(p.pixels);
}
static void checkScrollLines(void) {
    // Regular lines used to fall between all 32 rows of sample points.
    const int w = 480, h = 1500;
    CGContextRef ctx = bitmap(w, h + 1800);
    ink(ctx, 6, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h + 1800));
    ink(ctx, 7, 1);
    for (int i = 0; i < h + 1800; i += 33)
        CGContextFillRect(ctx, CGRectMake(4, i, 100 + (i * 73) % 370, 13));
    CGImageRef page = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    scrolling.data = (ScrollPixels){.width = w, .height = h};
    for (int y = 0; y <= 1800; y += 60) {
        CGImageRef frame = CGImageCreateWithImageInRect(page, CGRectMake(0, y, w, h));
        assert(appendScrollFrame(frame));
        assert(scrolling.data.length == (size_t)(h + y));
        CGImageRelease(frame);
    }
    CGImageRelease(page);
    endScroll(false);
}
static void checkScrollOutput(bool horizontal, bool reverse) {
    editor = (Editor){.finished = finished, .screens = calloc(1, sizeof(Surface)), .count = 1, .hover = -1};
    Surface *screen = editor.screens;
    screen->bounds = CGRectMake(0, 0, 900, 600);
    screen->frame = CGRectOffset(screen->bounds, -20000, 0);
    screen->scale = 1;
    CGContextRef ctx = bitmap(1200, 900);
    for (int y = 0; y < (horizontal ? 1200 : 900); y++) {
        CGContextSetRGBFillColor(ctx, (y * 37 % 256) / 255., (y / 256) / 5., 0, 1);
        CGContextFillRect(ctx, horizontal ? CGRectMake(y, 0, 1, 900) : CGRectMake(0, y, 1200, 1));
    }
    CGImageRef page = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    CGRect start = CGRectMake(horizontal && reverse ? 300 : 0, !horizontal && reverse ? 300 : 0, 900, 600);
    CGImageRef first = fixture(1); // Deliberately unrelated frozen desktop.
    prepareEditor();
    startSelection();
    received(++generation, 0, first);
    CGImageRelease(first);
    id board = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    gesture(screen, CGPointMake(0, 0), CGPointMake(900, 600));
    perform(Box);
    gesture(screen, CGPointMake(70, 70), CGPointMake(200, 200));
    assert(editor.drawing.first);
    editor.drawing.first->shape.style = (InkStyle){.color = 6, .opacity = 100, .width = 2};
    addMark(&editor.drawing, (Shape){.tool = Pixelate, .privacy = {Redact, 0}, .box = CGRectMake(250, 110, 40, 40)});
    addMark(&editor.drawing, (Shape){.tool = Text,
                                     .text = CFRetain(CFSTR("one\ntwo")),
                                     .textSize = 16,
                                     .style = {6, 1, 100},
                                     .box = CGRectMake(310, 110, 70, 50)});
    assert(startScrollController());
    assert(!scrolling.data.pixels);
    clickDone();
    assert(!scrolling.window && editor.scrollError && !MSG(BOOL, editor.toolbar, "isHidden"));
    assert(captureActive() && !scrolling.data.grown && !ONE(id, board, "dataForType:", id, STR("public.png")));
    assert(startScrollController());
    // Fail while drawing, transferring pixels, encoding and writing to the pasteboard.
    for (int fault = LabelFailure; fault <= BoardFailure; fault++) {
        if ((horizontal || reverse) && fault != LabelFailure && fault != BoardFailure)
            continue;
        CGImageRef seed = CGImageCreateWithImageInRect(page, start);
        CGImageRef next = CGImageCreateWithImageInRect(
            page, CGRectMake(horizontal ? (reverse ? 200 : 100) : 0, horizontal ? 0 : (reverse ? 200 : 100), 900, 600));
        assert(appendScrollFrame(seed) && appendScrollFrame(next) && scrolling.data.grown);
        CGImageRelease(seed);
        CGImageRelease(next);
        unsigned token = generation;
        exportFault = fault;
        if (fault == LabelFailure)
            failLine = 3;
        if (fault == BoardFailure)
            editor.board = NULL;
        clickDone();
        waitForScroll();
        editor.board = board;
        exportFault = NoFault;
        assert(!failLine && generation != token && editor.scrollError && !scrolling.window && !scrolling.data.grown);
        assert(CFEqual(editor.scrollError, fault <= ImageFailure ? CFSTR("Export failed") : CFSTR("Copy failed")));
        assert(!scrolling.data.pixels && !scrolling.exporting && !MSG(BOOL, editor.toolbar, "isHidden"));
        assert(captureActive() && editor.drawing.first && startScrollController());
    }
    if (horizontal && reverse) {
        CGImageRef frame = CGImageCreateWithImageInRect(page, CGRectMake(200, 0, 900, 600));
        sendScrollSample(frame);
        sendScrollSample(frame);
        CVPixelBufferRef pending = scrolling.pending;
        assert(scrolling.busy && pending);
        CMSampleBufferRef latest = makeScrollSample(frame);
        // A late callback from either old object must leave the waiting frame intact.
        scrollSample(board, NULL, scrolling.stream, latest, 0);
        scrollSample(scrolling.output, NULL, board, latest, 0);
        assert(scrolling.pending == pending);
        scrollSample(scrolling.output, NULL, scrolling.stream, latest, 0);
        assert(scrolling.pending == CMSampleBufferGetImageBuffer(latest));
        CFRelease(latest);
        CGImageRelease(frame);
        assert(scrolling.busy && scrolling.pending);
        CGRect cancel = rect(scrolling.cancel, "frame");
        clickWindow(scrolling.window, CGPointMake(CGRectGetMidX(cancel), CGRectGetMidY(cancel)));
        assert(!scrolling.window && !scrolling.pending && !MSG(BOOL, editor.toolbar, "isHidden"));
        assert(!MSG(BOOL, screen->window, "ignoresMouseEvents"));
        assert(startScrollController());
        waitForScroll();
        assert(!scrolling.busy && !scrolling.pending && !scrolling.data.grown);
    }
    for (int y = 0; y <= 300; y += 100) {
        int offset = reverse ? 300 - y : y;
        CGRect viewport = CGRectMake(horizontal ? offset : 0, horizontal ? 0 : offset, 900, 600);
        CGImageRef frame = CGImageCreateWithImageInRect(page, viewport);
        sendScrollSample(frame);
        sendScrollSample(frame);
        assert(scrolling.busy && scrolling.pending);
        waitForScroll();
        waitForScroll();
        assert(!scrolling.busy && !scrolling.pending);
        assert(scrolling.data.length == (horizontal && y ? 900u : 600u) + y);
        CGImageRelease(frame);
    }
    assert(ONE(BOOL, GET(scrolling.dimensions, "stringValue"), "isEqual:", id,
               STR(horizontal ? "1200 × 600" : "900 × 900")));
    CGRect pill = rect(scrolling.window, "frame");
    assert(!strcmp(scrolling.direction,
                   horizontal ? (reverse ? "arrow.left" : "arrow.right") : (reverse ? "arrow.up" : "arrow.down")));
    CGImageRef back = CGImageCreateWithImageInRect(page, start);
    assert(appendScrollFrame(back) && scrolling.data.unmatched);
    CGImageRelease(back);
    scrollStatus(NULL);
    assert(!strcmp(scrolling.direction,
                   horizontal ? (reverse ? "arrow.right" : "arrow.left") : (reverse ? "arrow.down" : "arrow.up")));
    CGSize fit = MSG(CGSize, scrolling.dimensions, "fittingSize");
    assert(fit.width <= rect(scrolling.dimensions, "frame").size.width);
    assert(ONE(BOOL, GET(scrolling.dimensions, "stringValue"), "isEqual:", id, STR("Scroll back slowly")));
    assert(CGRectEqualToRect(pill, rect(scrolling.window, "frame")));
    if (!horizontal && !reverse) {
        clickDone();
        assert(scrolling.exporting && !scrolling.data.pixels);
        checkKey(kVK_Escape, 0);
        waitForScroll();
        assert(captureActive() && !scrolling.window && !ONE(id, board, "dataForType:", id, STR("public.png")));
        assert(startScrollController());
        CGImageRef seed = CGImageCreateWithImageInRect(page, start);
        assert(appendScrollFrame(seed));
        CGImageRelease(seed);
        CGImageRef last = CGImageCreateWithImageInRect(page, CGRectMake(0, 300, 900, 600));
        assert(appendScrollFrame(last) && scrolling.data.grown);
        CGImageRelease(last);
    }
    if (horizontal && reverse) {
        CGImageRef last = CGImageCreateWithImageInRect(page, CGRectMake(0, 0, 900, 600));
        sendScrollSample(last);
        CGImageRelease(last);
        registerScrollKeys();
        MSG(void, scrolling.window, "resignKeyWindow");
        assert(!sendScrollKey(generation, false));
        assert(scrolling.finishing);
        waitForScroll();
    } else {
        clickDone();
        assert(scrolling.exporting);
        checkKey(kVK_Return, 0); // Repeated Done must not start a second export.
    }
    waitForScroll();
    assert(!captureActive() && !scrolling.window && !scrolling.data.viewport);
    id png = ONE(id, board, "dataForType:", id, STR("public.png"));
    CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)png, NULL);
    CGImageRef result = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    assert(CGImageGetWidth(result) == (horizontal ? 1200 : 900) &&
           CGImageGetHeight(result) == (horizontal ? 600 : 900));
    unsigned char mark[4];
    sample(result, 70 + (horizontal && reverse ? 300 : 0), 130 + (!horizontal && !reverse ? 300 : 0), mark);
    assert(mark[0] > 245 && mark[1] > 245 && mark[2] > 245);
    sample(result, 270 + (horizontal && reverse ? 300 : 0), 130 + (!horizontal && !reverse ? 300 : 0), mark);
    assert(!mark[0] && !mark[1] && !mark[2] && mark[3] == 255);
    for (int y = 0; y < (horizontal ? 1200 : 900); y += 13) {
        unsigned char actual[4], expected[4];
        sample(page, horizontal ? y : 450, horizontal ? 450 : y, expected);
        sample(result, horizontal ? y : 450, horizontal ? 350 : y, actual);
        assert(!memcmp(actual, expected, 4));
    }
    CGImageRelease(result);
    CFRelease(source);
    CGImageRelease(page);
    MSG(void, board, "releaseGlobally");
}
