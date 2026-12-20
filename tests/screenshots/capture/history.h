static void waitForShots(void) {
    // Follow the image tasks and their main-queue callbacks in FIFO order.
    __block bool drained = false;
    dispatch_async(shotQueue(), ^{
      dispatch_async(dispatch_get_main_queue(), ^{
        drained = true;
      });
    });
    double deadline = CFAbsoluteTimeGetCurrent() + 3;
    while (!drained && CFAbsoluteTimeGetCurrent() < deadline)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .01, true);
    assert(drained);
}
static void clickHistory(int control) {
    CGRect box = historyFrame(historyRect(control));
    clickCanvas(editor.active, CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box)));
}
// Supply the pointer position on the disposable capture window without moving the user's mouse.
static CGPoint galleryMouse(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    CGRect cell = historyFrame(historyRect(9));
    return CGPointMake(CGRectGetMidX(cell), CGRectGetMidY(cell));
}
static void historyWheel(int x, int y) {
    CGEventRef wheel = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 2, y, x);
    // Synthetic CGEvents have no AppKit window. Give just this event a window
    // while leaving its native wheel deltas and the local monitor intact.
    id event = ONE(id, CLS("NSEvent"), "eventWithCGEvent:", CGEventRef, wheel);
    Class original = object_getClass(event);
    static Class testWheel;
    if (!testWheel) {
        testWheel = objc_allocateClassPair(original, "OrbitTestWheel", 0);
        class_addMethod(testWheel, sel_registerName("window"),
                        imp_implementationWithBlock((id) ^
                                                    id(id self) {
                                                        (void)self;
                                                        return editor.active->window;
                                                    }),
                        "@@:");
        objc_registerClassPair(testWheel);
    }
    assert(class_getSuperclass(testWheel) == original);
    object_setClass(event, testWheel);
    ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "sendEvent:", id, event);
    object_setClass(event, original);
    CFRelease(wheel);
}
static void checkComposition(void) {
    CGContextRef ctx = bitmap(1, 1);
    CGImageRef thumb = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    Shot shots[] = {{.slot = 7, .thumbnail = thumb, .size = {13, 5}},
                    {.slot = 4, .thumbnail = thumb, .size = {10, 8}},
                    {.slot = 2, .thumbnail = thumb, .size = {5, 12}}};
    int order[] = {2, 0, 1};
    Montage m = composeShots(shots, order, 3, GridShots);
    assert(m.count == 3 && m.slots[0] == 2 && m.slots[1] == 7 && m.slots[2] == 4);
    assert(CGSizeEqualToSize(m.size, CGSizeMake(23, 20)));
    assert(CGRectEqualToRect(m.frames[0], CGRectMake(2, 8, 5, 12)));
    assert(CGRectEqualToRect(m.frames[1], CGRectMake(10, 11, 13, 5)));
    assert(CGRectEqualToRect(m.frames[2], CGRectMake(0, 0, 10, 8)));
    shots[0].thumbnail = NULL;
    assert(!composeShots(shots, order, 3, GridShots).count);
    CGImageRelease(thumb);
}

static void checkHistoryLayout(CGRect visible) {
    historyLayout.visible = visible;
    for (int count = 0; count <= ShotLimit; count++) {
        gallery.count = count;
        for (int selected = 0; selected <= count && selected <= 2; selected++) {
            gallery.selected = selected;
            layoutHistory();
            CGRect body = historyLayout.body;
            CGRect group = CGRectUnion(body, CGRectUnion(historyLayout.title, historyRect(ExitHistory)));
            assert(!CGRectIntersectsRect(historyLayout.title, historyRect(SelectAllShots)) || !count);
            assert(historyLayout.title.origin.y - CGRectGetMaxY(body) == 12);
            if (selected) {
                assert(body.origin.y - CGRectGetMaxY(historyLayout.bar) == 16);
                group = CGRectUnion(group, historyLayout.bar);
            }
            CGRect frame = historyFrame(group);
            assert(CGRectContainsRect(historyLayout.visible, frame));
            assert(fabs(CGRectGetMidX(frame) - CGRectGetMidX(historyLayout.visible)) < .01);
            assert(fabs(CGRectGetMidY(frame) - CGRectGetMidY(historyLayout.visible)) < .01);
            CGRect occupied = CGRectNull;
            for (int i = 0; i < count; i++) {
                CGRect cell = historyRect(i);
                assert(cell.size.width == 184 && cell.size.height == 150);
                occupied = CGRectUnion(occupied, cell);
                if (i) {
                    CGRect prev = historyRect(i - 1);
                    if (cell.origin.y == prev.origin.y)
                        assert(cell.origin.x - CGRectGetMaxX(prev) == 12);
                    else
                        assert(prev.origin.y - CGRectGetMaxY(cell) == 12);
                }
                CGRect actual = historyFrame(cell);
                assert(historyHit(historyPoint(CGPointMake(CGRectGetMidX(actual), CGRectGetMidY(actual)))) == i);
            }
            if (count)
                assert(CGRectEqualToRect(CGRectInset(body, 16, 16), occupied));
        }
    }
}

// Layer-backed views can consume needsDisplay immediately. Observe the request.
static bool requestedHistoryRedraw;
static void trackHistoryRedraw(id view, SEL cmd, BOOL needed) {
    if (needed && gallery.open && editor.active && view == editor.active->view)
        requestedHistoryRedraw = true;
    struct objc_super parent = {view, CLS("NSView")};
    ((void (*)(struct objc_super *, SEL, BOOL))objc_msgSendSuper)(&parent, cmd, needed);
}
static void checkGallery(const char *home, const char *library) {
    Shot shots[ShotLimit];
    assert(listShots(shots) == 1); // Only the completed capture was recorded.
    // Reuse a deleted slot before replacing any surviving screenshot.
    int slot = shots[0].slot;
    CFDataRef savedPNG = copyShotPNG(slot);
    assert(savedPNG);
    char hidden[PATH_MAX];
    snprintf(hidden, sizeof hidden, "%s/Unavailable", home);
    assert(!rename(library, hidden));
    assert(!initShotFolder(home) && !shotFolder[0]);
    assert(!rename(hidden, library) && initShotFolder(home));
    CFDataRef recovered = copyShotPNG(slot);
    assert(recovered && CFEqual(recovered, savedPNG));
    CFRelease(recovered);
    failSlotRead = 1;
    beginHistory(finished);
    assert(gallery.open && !gallery.count && gallery.error);
    CFStringRef error = gallery.error;
    checkKey(kVK_ANSI_A, kCGEventFlagMaskCommand);
    checkKey(kVK_Delete, 0);
    checkKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
    assert(gallery.error == error && !gallery.selected);
    checkKey(kVK_Escape, 0);
    assert(!gallery.open);
    failSlotRead = 1;
    CFDataRef replacement = CFDataCreate(NULL, (const UInt8 *)"bad", 3);
    storeShot(replacement);
    CFRelease(replacement);
    CFDataRef unchanged = copyShotPNG(slot);
    assert(unchanged && CFEqual(unchanged, savedPNG));
    CFRelease(unchanged);
    assert(!failSlotRead && listShots(shots) == 1);
    storeShot(savedPNG);
    assert(deleteShot(slot) && !deleteShot(slot) && !copyShotPNG(slot));
    storeShot(savedPNG);
    CFDataRef restoredPNG = copyShotPNG(slot);
    assert(restoredPNG && CFEqual(savedPNG, restoredPNG) && listShots(shots) == 2);
    CFRelease(restoredPNG);
    CFRelease(savedPNG);
    for (int i = 0; i < 11; i++) {
        CGContextRef ctx = bitmap(i == 1 ? 1200 : 20 + i, 10);
        ink(ctx, i % 2 ? 7 : 6, 1);
        CGContextFillRect(ctx, CGRectMake(0, 0, 30, 10));
        CGImageRef image = CGBitmapContextCreateImage(ctx);
        CFDataRef png = encodePNG(image);
        storeShot(png);
        CFRelease(png);
        CGImageRelease(image);
        CGContextRelease(ctx);
    }
    beginHistory(finished);
    assert(gallery.open && gallery.count == 10 && !gallery.error && editor.monitor);
    assert(class_addMethod(object_getClass(editor.active->window),
                           sel_registerName("mouseLocationOutsideOfEventStream"), (IMP)galleryMouse, "{CGPoint=dd}@:"));
    assert(!historyVisible(StackShots) && !historyVisible(CopyShots) && !historyVisible(ClearShots));
    assert(MSG(BOOL, editor.history.bar, "isHidden") && MSG(BOOL, editor.history.copy, "isHidden"));
    double offset = 1e6;
    CGRect tall = previewBox(CGSizeMake(100, 3000), &offset);
    assert(offset > 0 && CGRectGetMinY(tall) == CGRectGetMinY(previewArea));
    CGRect wide = previewBox(CGSizeMake(3000, 100), &offset);
    assert(offset > 0 && CGRectGetMaxX(wide) == CGRectGetMaxX(previewArea));
    previewBox(CGSizeMake(600, 400), &offset);
    assert(offset == 0);
    checkKey(kVK_Space, 0);
    assert(gallery.peek == 10 && !gallery.selected);
    checkKeyEvent(KeyUp, kVK_Space, 0);
    waitForShots();
    assert(!gallery.peek && !gallery.enlarged);
    for (int i = 0; i < 10; i++) {
        assert(gallery.shots[i].thumbnail && gallery.shots[i].size.width == (i == 9 ? 1200 : 30 - i));
        CGRect cell = historyRect(i);
        assert(historyHit(CGPointMake(CGRectGetMidX(cell), CGRectGetMidY(cell))) == i);
        for (int j = 0; j < i; j++)
            assert(!CGRectIntersectsRect(cell, historyRect(j)));
    }
    // Simulate a late focus notification after detaching the active surface.
    Surface *active = editor.active;
    editor.active = NULL;
    MSG(void, active->window, "resignKeyWindow");
    editor.active = active;

    // Resume a deferred copy after the last load with a missing selected thumbnail.
    CGImageRef saved = gallery.shots[0].thumbnail;
    gallery.shots[0].thumbnail = NULL;
    gallery.selected = 1;
    gallery.order[0] = 0;
    gallery.pending = 1;
    copyShots();
    assert(gallery.busy);
    assert(class_addMethod(object_getClass(editor.active->view), sel_registerName("setNeedsDisplay:"),
                           (IMP)trackHistoryRedraw, "v@:c"));
    requestedHistoryRedraw = false;
    gallery.pending = 0;
    copyShots();
    assert(!gallery.busy && gallery.error);
    assert(requestedHistoryRedraw);
    gallery.shots[0].thumbnail = saved;
    gallery.error = NULL;
    gallery.selected = 0;

    CGRect visible = historyLayout.visible;
    checkHistoryLayout(CGRectMake(20, 40, 1440, 900));
    assert(historyTransform.a == 1);
    checkHistoryLayout(CGRectMake(30, 15, 640, 360));
    assert(historyTransform.a < 1);
    historyLayout.visible = visible;
    gallery.selected = 0;
    layoutHistory();
    syncHistory();
    CGRect tile = historyFrame(historyRect(0));
    mouseEvent(editor.active->window, Moved, CGPointMake(CGRectGetMidX(tile), CGRectGetMidY(tile)));
    assert(editor.hover == 0 && !gallery.selected);
    MSG(void, editor.active->view, "displayIfNeeded");
    mouseEvent(editor.active->window, Moved, CGPointZero);
    assert(editor.hover == -1);

    // Exercise both axes through the AppKit event monitor using the same two thumbnails.
    CGSize originalSize = gallery.shots[9].size;
    gallery.shots[9].size = CGSizeMake(100, 3000);
    clickHistory(9);
    clickHistory(0);
    clickHistory(StackShots);
    clickHistory(PreviewShots);
    historyWheel(0, -40);
    assert(gallery.scroll > 0);
    historyWheel(0, 80);
    assert(gallery.scroll == 0);
    historyWheel(0, -40);
    clickHistory(SideShots);
    assert(gallery.preview && gallery.scroll == 0);
    gallery.shots[9].size = originalSize;
    historyWheel(-40, 0);
    assert(gallery.scroll > 0);
    historyWheel(-30000, 0);
    double end = gallery.scroll;
    historyWheel(-40, 0);
    assert(end > 40 && gallery.scroll == end);
    clickHistory(StackShots);
    assert(gallery.scroll == 0);
    clickHistory(ClearShots);
    clickHistory(1);
    assert(!historyVisible(GridShots) && historyVisible(CopyShots));
    assert(!MSG(BOOL, editor.history.bar, "isHidden") && !MSG(BOOL, editor.history.copy, "isHidden"));
    double singleWidth = rect(editor.history.bar, "frame").size.width;
    CFDataRef original = combinedPNG(montage(), generation);
    char path[PATH_MAX];
    assert(shotPath(gallery.shots[1].slot, path));
    id bytes = ONE(id, CLS("NSData"), "dataWithContentsOfFile:", id, STR(path));
    assert(original && CFEqual(original, (CFDataRef)bytes));
    CFRelease(original);
    clickHistory(2);
    clickHistory(0);
    clickHistory(2);
    assert(shotRank(1) == 1 && shotRank(0) == 2 && !shotRank(2));
    assert(historyVisible(GridShots) && rect(editor.history.bar, "frame").size.width > singleWidth);
    checkKey(kVK_Space, 0);
    waitForShots();
    assert(gallery.peek == 10 && gallery.enlarged && !gallery.preview);
    clickHistory(2);
    for (int dark = 0; dark <= 1; dark++) {
        id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                            STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
        assert(appearance);
        ONE(void, editor.active->window, "setAppearance:", id, appearance);
        MSG(void, editor.active->view, "display");
    }
    checkKeyEvent(KeyUp, kVK_Space, 0);
    assert(!gallery.peek && !gallery.enlarged && gallery.selected == 2 && shotRank(1) == 1 && shotRank(0) == 2);

    checkKey(kVK_Space, 0);
    waitForShots();
    assert(gallery.peek && gallery.enlarged);
    MSG(void, editor.active->window, "resignKeyWindow");
    assert(!gallery.peek && !gallery.enlarged);

    // Finish decoding but leave the result queued on the main thread until after focus loss.
    checkKey(kVK_Space, 0);
    dispatch_sync(shotQueue(), ^{
                  });
    assert(gallery.peek && !gallery.enlarged);
    MSG(void, editor.active->window, "resignKeyWindow");
    assert(!gallery.peek);
    waitForShots();
    assert(!gallery.peek && !gallery.enlarged);
    assert(gallery.selected == 2 && shotRank(1) == 1 && shotRank(0) == 2);

    Montage m = montage();
    assert(m.size.width == 30 && m.size.height == 20 && m.frames[0].origin.y == 10);
    clickHistory(SideShots);
    m = montage();
    assert(m.size.width == 59 && m.size.height == 10 && m.frames[1].origin.x == 29);
    clickHistory(2);
    clickHistory(GridShots);
    m = montage();
    assert(m.size.width == 59 && m.size.height == 20 && m.frames[2].origin.y == 0);
    clickHistory(PreviewShots);
    assert(gallery.preview);
    MSG(void, editor.active->view, "display");
    clickHistory(ClearShots);
    assert(!gallery.preview && !gallery.selected);
    clickHistory(1);
    clickHistory(0);
    clickHistory(StackShots);
    id board = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    checkKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
    waitForShots();
    assert(!captureActive() && !gallery.open && !editor.monitor);
    assert(!editor.history.body && !editor.history.bar && !editor.history.copy && !editor.history.select &&
           !editor.history.header && !editor.history.close && !editor.history.exit);
    id png = ONE(id, board, "dataForType:", id, STR("public.png"));
    CGImageSourceRef src = CGImageSourceCreateWithData((CFDataRef)png, NULL);
    assert(src);
    CGImageRef image = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    assert(CGImageGetWidth(image) == 30 && CGImageGetHeight(image) == 20);
    CGContextRef ctx = bitmap(30, 20);
    CGContextDrawImage(ctx, CGRectMake(0, 0, 30, 20), image);
    unsigned char *pixels = CGBitmapContextGetData(ctx);
    assert(pixels[4] == 0 && pixels[10 * CGBitmapContextGetBytesPerRow(ctx) + 4] == 255);
    CGContextRelease(ctx);
    CGImageRelease(image);
    CFRelease(src);
    beginHistory(finished);
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    clickHistory(1);
    clickHistory(CopyShots);
    assert(gallery.busy);
    waitForShots();
    waitForShots();
    assert(!gallery.open);
    assert(CFEqual((CFDataRef)bytes, (CFDataRef)ONE(id, board, "dataForType:", id, STR("public.png"))));
    beginHistory(finished);
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    assert(gallery.count == 10);
    clickHistory(0);
    checkKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
    assert(gallery.busy);
    checkKey(kVK_Escape, 0);
    beginHistory(finished);
    checkKey(kVK_Space, 0);
    checkKey(kVK_Escape, 0);
    beginHistory(finished);
    waitForShots();
    assert(!gallery.peek && !gallery.enlarged);
    id body = editor.history.body;
    assert(body && editor.history.bar && editor.history.copy && editor.history.select && editor.history.header &&
           editor.history.close && editor.history.exit);
    clickHistory(3);
    checkKey(kVK_Delete, 0);
    assert(editor.history.body == body);
    assert(gallery.count == 9 && !gallery.selected);
    checkKey(kVK_ANSI_A, kCGEventFlagMaskCommand);
    assert(gallery.selected == 9);
    clickHistory(TrashShots);
    assert(!gallery.count && !listShots(shots));
    assert(MSG(BOOL, editor.history.bar, "isHidden") && MSG(BOOL, editor.history.select, "isHidden"));
    checkKey(kVK_Escape, 0);
    waitForShots();
    assert(!captureActive() && !gallery.open && !editor.monitor);
    assert(!editor.history.body && !editor.history.bar && !editor.history.copy && !editor.history.select &&
           !editor.history.header && !editor.history.close && !editor.history.exit);
    MSG(void, board, "releaseGlobally");
    assert(!rmdir(shotFolder));
}
