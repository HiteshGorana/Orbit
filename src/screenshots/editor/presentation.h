#pragma once

static BOOL canBecomeKey(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}
static void resignCaptureKey(id self, SEL cmd) {
    struct objc_super parent = {self, CLS("NSWindow")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&parent, cmd);
    if (gallery.open && editor.active && self == editor.active->window)
        dismissPeek();
}
static id noLayerActions(void) {
    static id actions;
    if (!actions) {
        id null = GET(CLS("NSNull"), "null");
        id keys[] = {STR("contents"), STR("path"), STR("hidden"), STR("bounds"), STR("position"), STR("frame")};
        id vals[] = {null, null, null, null, null, null};
        actions = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 6);
        MSG(id, actions, "retain");
    }
    return actions;
}
static void prepareEditor(void) {
    static Class windowClass, viewClass, hostClass, overlayClass;
    if (!windowClass) {
        windowClass = objc_allocateClassPair(CLS("NSWindow"), "OrbitCaptureWindow", 0);
        class_addMethod(windowClass, sel_registerName("canBecomeKeyWindow"), (IMP)canBecomeKey, "c@:");
        class_addMethod(windowClass, sel_registerName("resignKeyWindow"), (IMP)resignCaptureKey, "v@:");
        objc_registerClassPair(windowClass);
        viewClass = objc_allocateClassPair(CLS("NSView"), "OrbitCaptureView", 0);
        class_addMethod(viewClass, sel_registerName("drawRect:"), (IMP)drawView, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(viewClass, sel_registerName("resetCursorRects"), (IMP)resetCaptureCursor, "v@:");
        objc_registerClassPair(viewClass);
        hostClass = objc_allocateClassPair(CLS("NSView"), "OrbitCaptureHostView", 0);
        class_addMethod(hostClass, sel_registerName("resetCursorRects"), (IMP)resetCaptureCursor, "v@:");
        objc_registerClassPair(hostClass);
        overlayClass = objc_allocateClassPair(CLS("NSView"), "OrbitCaptureOverlayView", 0);
        class_addMethod(overlayClass, sel_registerName("drawRect:"), (IMP)drawOverlay,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        objc_registerClassPair(overlayClass);
    }
    editor.board = GET(GET(CLS("NSPasteboard"), "generalPasteboard"), "retain");
    for (size_t i = 0; i < editor.count; i++) {
        Surface *screen = &editor.screens[i];
        id window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
            GET(windowClass, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), screen->frame,
            0, 2, NO);
        screen->window = window;
        ONE(void, window, "setReleasedWhenClosed:", BOOL, NO);
        ONE(void, window, "setHasShadow:", BOOL, NO);
        ONE(void, window, "setOpaque:", BOOL, NO);
        ONE(void, window, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
        ONE(void, window, "setExcludedFromWindowsMenu:", BOOL, YES);
        ONE(void, window, "setAnimationBehavior:", long, 2);
        ONE(void, window, "setLevel:", long, CGWindowLevelForKey(kCGScreenSaverWindowLevelKey));
        ONE(void, window, "setCollectionBehavior:", unsigned long, (1ul << 0) | (1ul << 8));
        ONE(void, window, "setAcceptsMouseMovedEvents:", BOOL, YES);
        id view = ONE(id, GET(gallery.open ? viewClass : hostClass, "alloc"), "initWithFrame:", CGRect, screen->bounds);
        screen->view = view;
        if (gallery.open)
            installHistory(window, view);
        else {
            ONE(void, window, "setContentView:", id, view);
            ONE(void, view, "setWantsLayer:", BOOL, YES);
            id root = GET(view, "layer");
            ONE(void, root, "setActions:", id, noLayerActions());
            id dim = GET(CLS("CAShapeLayer"), "layer");
            ONE(void, dim, "setFrame:", CGRect, screen->bounds);
            ONE(void, dim, "setFillRule:", id, STR("even-odd"));
            id black = ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
                (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), 0., 0., 0., .46);
            ONE(void, dim, "setFillColor:", CGColorRef, MSG(CGColorRef, black, "CGColor"));
            ONE(void, dim, "setHidden:", BOOL, YES);
            ONE(void, dim, "setActions:", id, noLayerActions());
            ONE(void, root, "addSublayer:", id, dim);
            screen->dimLayer = dim;
            id overlay = ONE(id, GET(overlayClass, "alloc"), "initWithFrame:", CGRect, CGRectZero);
            ONE(void, overlay, "setWantsLayer:", BOOL, YES);
            ONE(void, GET(overlay, "layer"), "setActions:", id, noLayerActions());
            ONE(void, overlay, "setHidden:", BOOL, YES);
            ONE(void, view, "addSubview:", id, overlay);
            MSG(void, overlay, "release");
            screen->overlay = overlay;
        }
        MSG(void, view, "release");
    }
}
static void restoreCaptureCursor(void) {
    if (editor.aim)
        MSG(void, captureCursor(), "set");
}
static void showEditor(void) {
    editor.previous = GET(GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication"), "retain");
    CGPoint mouse = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    Surface *key = editor.screens;
    id app = GET(CLS("NSApplication"), "sharedApplication");
    if (!gallery.open) {
        // Activation can finish after makeKeyAndOrderFront: and reset a stationary pointer.
        editor.activationObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
            GET(CLS("NSNotificationCenter"), "defaultCenter"),
            sel_registerName("addObserverForName:object:queue:usingBlock:"),
            STR("NSApplicationDidBecomeActiveNotification"), app, NULL, ^(id notification) {
              (void)notification;
              restoreCaptureCursor();
            });
        ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
        editor.mainHeight = CGDisplayBounds(CGMainDisplayID()).size.height;
        CGEventMask tapMask = CGEventMaskBit(kCGEventMouseMoved) | CGEventMaskBit(kCGEventLeftMouseDown) |
                              CGEventMaskBit(kCGEventLeftMouseDragged) | CGEventMaskBit(kCGEventLeftMouseUp);
        editor.tap = CGEventTapCreate(kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, tapMask,
                                      captureTap, NULL);
        if (!editor.tap)
            editor.tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, tapMask,
                                          captureTap, NULL);
        if (editor.tap) {
            editor.tapSource = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, editor.tap, 0);
            CFRunLoopAddSource(CFRunLoopGetMain(), editor.tapSource, kCFRunLoopCommonModes);
            CGEventTapEnable(editor.tap, true);
        }
    }
    for (size_t i = 0; i < editor.count; i++) {
        Surface *screen = &editor.screens[i];
        if (CGRectContainsPoint(screen->frame, mouse))
            key = screen;
    }
    unsigned long mask = (1ul << LeftDown) | (1ul << LeftUp) | (1ul << Dragged) | (1ul << Moved) | (1ul << KeyDown);
    if (gallery.open)
        mask |= (1ul << KeyUp) | (1ul << HistoryWheel);
    editor.monitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), mask, ^id(id event) {
          return route(event);
        });
    if (gallery.open) {
        MSG(void, key->window, "orderFrontRegardless");
        ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    }
    ONE(void, key->window, "makeKeyAndOrderFront:", id, NULL);
    for (size_t i = 0; i < editor.count; i++)
        if (&editor.screens[i] != key)
            MSG(void, editor.screens[i].window, "orderFrontRegardless");
    if (!gallery.open)
        aimAtGlobalPoint(mouse);
}
