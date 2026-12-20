#pragma once

static void stopCaptureTap(void) {
    if (editor.tapSource) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), editor.tapSource, kCFRunLoopCommonModes);
        CFRelease(editor.tapSource);
        editor.tapSource = NULL;
    }
    if (editor.tap) {
        CGEventTapEnable(editor.tap, false);
        CFMachPortInvalidate(editor.tap);
        CFRelease(editor.tap);
        editor.tap = NULL;
    }
}
static CGEventRef captureTap(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *refcon) {
    (void)proxy;
    (void)refcon;
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        if (editor.tap)
            CGEventTapEnable(editor.tap, true);
        return event;
    }
    if (gallery.open || scrolling.window || !editor.screens)
        return event;
    bool aiming = CGRectIsEmpty(editor.crop) && editor.gesture == Idle;
    bool selecting = editor.gesture == SelectArea;
    if (!aiming && !selecting)
        return event;
    CGPoint q = CGEventGetLocation(event);
    CGPoint cocoa = CGPointMake(q.x, editor.mainHeight - q.y);
    CGPoint local = CGPointZero;
    Surface *screen = surfaceAtPoint(cocoa, &local);
    if (type == kCGEventMouseMoved && aiming) {
        editor.tapAimed = true;
        aimAt(screen, screen ? local : CGPointZero);
        if (screen) {
            MSG(void, captureCursor(), "set");
            double top = editor.mainHeight - CGRectGetMaxY(screen->frame);
            if (q.y >= top && q.y < top + 1.)
                CGEventSetLocation(event, CGPointMake(q.x, top + 1.));
        }
        return event;
    }
    if (type == kCGEventLeftMouseDown && aiming && screen) {
        pressAt(screen, local, false);
        return NULL;
    }
    if (type == kCGEventLeftMouseDragged && selecting) {
        if (editor.active)
            local = CGPointMake(cocoa.x - editor.active->frame.origin.x, cocoa.y - editor.active->frame.origin.y);
        drag(local, (CGEventGetFlags(event) & kCGEventFlagMaskShift) != 0);
        return NULL;
    }
    if (type == kCGEventLeftMouseUp && selecting) {
        Surface *target = editor.active ? editor.active : screen;
        if (target) {
            local = CGPointMake(cocoa.x - target->frame.origin.x, cocoa.y - target->frame.origin.y);
            releaseAt(target, local, (CGEventGetFlags(event) & kCGEventFlagMaskCommand) != 0);
        }
        return NULL;
    }
    return event;
}
