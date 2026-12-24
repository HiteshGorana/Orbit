#pragma once
static struct {
    id panel, glass, line, monitor, icons[WINDOWS];
    uint32_t tokens[WINDOWS], pressed;
    int count, focus;
    bool visible[WINDOWS];
    double slot;
    uint64_t expires;
    bool waiting, fading;
} windowMap;

static void hideWindowMap(void) {
    if (windowMap.panel)
        ONE(void, windowMap.panel, "orderOut:", id, NULL);
    windowMap.expires = 0;
    windowMap.pressed = 0;
    windowMap.focus = -1;
}
static void mapTimeout(void) {
    windowMap.waiting = false;
    if (!windowMap.expires)
        return;
    uint64_t now = clock_gettime_nsec_np(CLOCK_MONOTONIC);
    if (windowMap.pressed)
        windowMap.expires = now + NSEC_PER_SEC;
    if (now >= windowMap.expires) {
        if (windowMap.fading || !uiMotionEnabled()) {
            hideWindowMap();
            return;
        }
        windowMap.fading = true;
        windowMap.expires = now + 150 * NSEC_PER_MSEC;
        MSG(void, CLS("NSAnimationContext"), "beginGrouping");
        ONE(void, GET(CLS("NSAnimationContext"), "currentContext"), "setDuration:", double, .15);
        ONE(void, GET(windowMap.panel, "animator"), "setAlphaValue:", double, 0);
        MSG(void, CLS("NSAnimationContext"), "endGrouping");
    }
    windowMap.waiting = true;
    uint64_t generation = windowGeneration;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, windowMap.expires - now), dispatch_get_main_queue(), ^{
      if (generation == windowGeneration)
          mapTimeout();
    });
}
// Resolve titles only on hover. A window can change documents without changing its token.
static void mapHover(id self, SEL action, id event) {
    (void)action;
    (void)event;
    if (!windowMap.expires)
        return;
    windowMap.expires = clock_gettime_nsec_np(CLOCK_MONOTONIC) + NSEC_PER_SEC;
    for (int j = 0; j < windowMap.count; j++)
        if (windowMap.icons[j] == self) {
            CFStringRef title = copyScrollTitle(windowMap.tokens[j]);
            ONE(void, self, "setToolTip:", id, title ? (id)title : GET(self, "accessibilityLabel"));
            if (title)
                CFRelease(title);
            break;
        }
}
static void mapMouse(id self, SEL action, id event) {
    (void)self;
    CGPoint pt = MSG(CGPoint, event, "locationInWindow");
    int j = (int)floor((pt.x - 8) / windowMap.slot);
    uint32_t token = j >= 0 && j < windowMap.count ? windowMap.tokens[j] : 0;
    if (action == sel_registerName("mouseDown:"))
        windowMap.pressed = token;
    else {
        uint32_t source = windowMap.pressed;
        windowMap.pressed = 0;
        if (source && token)
            scrollSelect(source, token);
    }
}
// A slot owns one view in addition to the glass view's reference.
static void trimMapIcons(int keep) {
    while (windowMap.count > keep) {
        int j = --windowMap.count;
        MSG(void, windowMap.icons[j], "removeFromSuperview");
        MSG(void, windowMap.icons[j], "release");
        windowMap.icons[j] = NULL;
        windowMap.tokens[j] = 0;
    }
}
static void showWindowMap(const ScrollItem *items, int count) {
    if (!items && windowMap.monitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, windowMap.monitor);
        windowMap.monitor = NULL;
    }
    if (items && scrollMap && !windowMap.monitor) {
        uint64_t generation = windowGeneration;
        windowMap.monitor = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
            1UL << kCGEventScrollWheel, ^(id event) {
              if (generation == windowGeneration && !sessionLocked && !quitting &&
                  (MSG(unsigned long, event, "modifierFlags") & (1UL << 19)))
                  scrollPan(-MSG(double, event, "scrollingDeltaX"));
            });
    }
    if (count < 2 || quitting || sessionLocked) {
        hideWindowMap();
        trimMapIcons(0);
        return;
    }
    bool same = windowMap.expires && !windowMap.fading && count == windowMap.count;
    for (int j = 0; same && j < count; j++)
        same = windowMap.tokens[j] == items[j].token && windowMap.visible[j] == items[j].visible &&
               items[j].focused == (windowMap.focus == j);
    if (same) {
        windowMap.expires = clock_gettime_nsec_np(CLOCK_MONOTONIC) + NSEC_PER_SEC;
        return;
    }
    CGRect screen = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    double slot = fmin(54, (screen.size.width - 32) / count);
    bool resized = slot != windowMap.slot || count != windowMap.count;
    windowMap.slot = slot;
    double width = 16 + windowMap.slot * count;
    CGRect frame = CGRectMake(round(CGRectGetMidX(screen) - width / 2), screen.origin.y + 32, width, 44);
    if (!windowMap.panel) {
        Class cls = objc_allocateClassPair(CLS("NSImageView"), "OrbitMapIcon", 0);
        class_addMethod(cls, sel_registerName("mouseEntered:"), (IMP)mapHover, "v@:@");
        class_addMethod(cls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
        class_addMethod(cls, sel_registerName("mouseDown:"), (IMP)mapMouse, "v@:@");
        class_addMethod(cls, sel_registerName("mouseUp:"), (IMP)mapMouse, "v@:@");
        class_addMethod(cls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
        objc_registerClassPair(cls);
        id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
            GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame,
            1UL << 7, 2, NO);
        windowMap.panel = panel;
        ONE(void, panel, "setAnimationBehavior:", long, 2);
        ONE(void, panel, "setOpaque:", BOOL, NO);
        ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
        ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
        ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
        windowMap.glass = newGlassView(CGRectMake(0, 0, width, 44), UIPopover, BehindWindow, 22);
        ONE(void, panel, "setContentView:", id, windowMap.glass);
        windowMap.line = GET(CLS("NSView"), "new");
        ONE(void, windowMap.line, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(windowMap.line, "layer"), "setCornerRadius:", double, 1);
        ONE(void, windowMap.glass, "addSubview:", id, windowMap.line);
        windowMap.focus = -1;
    }
    if (!CGRectEqualToRect(rect(windowMap.panel, "frame"), frame))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(windowMap.panel, sel_registerName("setFrame:display:"), frame,
                                                        YES);
    bool reordered = false;
    int focus = -1;
    for (int j = 0; j < count; j++) {
        bool replaced = windowMap.tokens[j] != items[j].token;
        // Move the image and tooltip with the registration on a reorder.
        if (replaced)
            for (int k = j + 1; k < windowMap.count; k++) {
                if (windowMap.tokens[k] != items[j].token)
                    continue;
                reordered = true;
                id old = windowMap.icons[j];
                windowMap.icons[j] = windowMap.icons[k];
                windowMap.icons[k] = old;
                windowMap.tokens[k] = windowMap.tokens[j];
                windowMap.tokens[j] = items[j].token;
                break;
            }
        if (!windowMap.icons[j]) {
            windowMap.icons[j] = GET(CLS("OrbitMapIcon"), "new");
            ONE(void, windowMap.glass, "addSubview:", id, windowMap.icons[j]);
        }
        id icon = windowMap.icons[j];
        double size = fmin(24, windowMap.slot);
        CGRect r = CGRectMake(8 + windowMap.slot * (j + .5) - size / 2, 22 - size / 2, size, size);
        if (resized || replaced || reordered)
            ONE(void, icon, "setFrame:", CGRect, r);
        if (windowMap.tokens[j] != items[j].token) {
            windowMap.tokens[j] = items[j].token;
            id app =
                ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, items[j].pid);
            ONE(void, icon, "setImage:", id, GET(app, "icon"));
            id name = GET(app, "localizedName");
            ONE(void, icon, "setToolTip:", id, name);
            ONE(void, icon, "setAccessibilityLabel:", id, name);
        }
        if (replaced || reordered || items[j].focused || j == windowMap.focus || !windowMap.expires)
            ONE(void, icon, "setAccessibilitySelected:", BOOL, items[j].focused);
        if (replaced || reordered || windowMap.visible[j] != items[j].visible) {
            windowMap.visible[j] = items[j].visible;
            ONE(void, icon, "setAlphaValue:", double, items[j].visible ? 1. : .4);
        }
        if (items[j].focused)
            focus = j;
    }
    trimMapIcons(count);
    windowMap.count = count;
    if (focus != windowMap.focus || !windowMap.expires)
        ONE(void, windowMap.line, "setHidden:", BOOL, focus < 0);
    if (focus >= 0) {
        if (!windowMap.expires) {
            id color = uiInkColor(.92);
            ONE(void, GET(windowMap.line, "layer"), "setBackgroundColor:", CGColorRef,
                MSG(CGColorRef, color, "CGColor"));
        }
        if (resized || focus != windowMap.focus)
            ONE(void, windowMap.line, "setFrame:", CGRect, CGRectMake(8 + windowMap.slot * (focus + .5) - 9, 5, 18, 2));
        if (focus != windowMap.focus)
            uiReveal(windowMap.line, .12);
    }
    windowMap.focus = focus;
    if (!windowMap.expires || windowMap.fading) {
        windowMap.fading = false;
        ONE(void, windowMap.panel, "setAlphaValue:", double, 1.);
        MSG(void, windowMap.panel, "orderFrontRegardless");
    }
    windowMap.expires = clock_gettime_nsec_np(CLOCK_MONOTONIC) + NSEC_PER_SEC;
    if (!windowMap.waiting)
        mapTimeout();
}
