#pragma once

static struct {
    id panel, icon, chevrons[8];
    bool contrast, motion;
} throwPicker;
static struct {
    AXUIElementRef ax;
    CGRect actual, previous, target, area, displays[SPACES];
    CGPoint start, scroll;
    int count, selection, drag;
    bool restore;
} throwing;
static CFMachPortRef throwIdleTap, throwActiveTap;
// Keep consuming the matched drag/up after Escape, even after releasing the AX hit.
static int throwSwallowed = -1;

static void styleThrowDirection(int index, bool selected) {
    if (index < 0)
        return;
    id layer = throwPicker.chevrons[index % 8];
    id color = GET(CLS("NSColor"), selected ? "controlAccentColor" : "whiteColor");
    ONE(void, layer, "setStrokeColor:", CGColorRef, MSG(CGColorRef, color, "CGColor"));
    ONE(void, layer, "setLineWidth:", double,
        (throwPicker.contrast ? 1.9 : 1.35) + (selected ? .55 : 0) + (selected && index >= 8 ? .45 : 0));
}
static void showThrowPicker(pid_t pid) {
    CGRect area = throwing.area;
    double x = fmax(area.origin.x, fmin(throwing.start.x - 36, CGRectGetMaxX(area) - 72));
    double y = fmax(area.origin.y, fmin(throwing.start.y - 36, CGRectGetMaxY(area) - 72));
    CGRect box = stashFlip(CGRectMake(round(x), round(y), 72, 72));
    if (!throwPicker.panel) {
        id panel = throwPicker.panel = pointerOverlay(box);
        ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
        id view = GET(panel, "contentView");
        throwPicker.icon =
            ONE(id, GET(CLS("NSImageView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(26, 26, 20, 20));
        ONE(void, view, "addSubview:", id, throwPicker.icon);
        MSG(void, throwPicker.icon, "release");
        for (int i = 0; i < 8; i++) {
            id layer = throwPicker.chevrons[i] = GET(CLS("CAShapeLayer"), "layer");
            ONE(void, layer, "setFrame:", CGRect, CGRectMake(0, 0, 72, 72));
            CGAffineTransform t = CGAffineTransformRotate(CGAffineTransformMakeTranslation(36, 36), -i * M_PI_4);
            CGMutablePathRef path = CGPathCreateMutable();
            CGPathMoveToPoint(path, &t, 25, -4);
            CGPathAddLineToPoint(path, &t, 29, 0);
            CGPathAddLineToPoint(path, &t, 25, 4);
            ONE(void, layer, "setPath:", CGPathRef, path);
            CGPathRelease(path);
            ONE(void, layer, "setLineCap:", id, STR("round"));
            ONE(void, layer, "setLineJoin:", id, STR("round"));
            ONE(void, layer, "setFillColor:", CGColorRef, NULL);
            ONE(void, layer, "setShadowOffset:", CGSize, CGSizeMake(0, -.5));
            ONE(void, layer, "setShadowRadius:", double, 1.6);
            ONE(void, GET(view, "layer"), "addSublayer:", id, layer);
        }
    }
    id panel = throwPicker.panel;
    id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    ONE(void, throwPicker.icon, "setAccessibilityValue:", id, NULL);
    ONE(void, throwPicker.icon, "setImage:", id, GET(running, "icon"));
    ONE(void, throwPicker.icon, "setAccessibilityLabel:", id, GET(running, "localizedName"));
    ONE(void, panel, "setFrameOrigin:", CGPoint, box.origin);
    throwPicker.motion = uiMotionEnabled();
    throwPicker.contrast =
        MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
    MSG(void, CLS("CATransaction"), "begin");
    ONE(void, CLS("CATransaction"), "setDisableActions:", BOOL, YES);
    for (int i = 0; i < 8; i++) {
        ONE(void, throwPicker.chevrons[i], "setContentsScale:", double, MSG(double, panel, "backingScaleFactor"));
        ONE(void, throwPicker.chevrons[i], "setShadowOpacity:", float, throwPicker.contrast ? 1.f : .8f);
        styleThrowDirection(i, false);
    }
    MSG(void, CLS("CATransaction"), "commit");
    uiReveal(GET(panel, "contentView"), .12);
    MSG(void, panel, "orderFrontRegardless");
}
static void finishThrow(bool commit) {
    if (!throwing.ax)
        return;
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    if (throwActiveTap)
        CGEventTapEnable(throwActiveTap, false);
    ONE(void, throwPicker.panel, "orderOut:", id, NULL);
    if (throwPicker.icon)
        ONE(void, throwPicker.icon, "setImage:", id, NULL);
    if (!CGRectIsEmpty(throwing.target))
        updateTileOverlay(CGRectZero, true);
    if (commit && !throwOptions[ThrowPreview] && snappingEnabled && !sessionLocked && !quitting && !captureRunning()) {
        SnapAction act = SnapActNone;
        if (!throwing.drag && !throwing.restore && throwing.selection >= 0)
            act = snapActionFromManual((ManualAction)throwOptions[ThrowDirections + throwing.selection]);
        applyThrow(throwing.ax, throwing.target, throwing.restore, act, throwing.area);
    }
    CFRelease(throwing.ax);
    memset(&throwing, 0, sizeof throwing);
    MSG(void, pool, "drain");
    scheduleTrimMemory();
}
static bool beginThrow(CGPoint point, int drag) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    pid_t pid;
    throwing.count = screens(throwing.displays);
    int screen = displayForFrame(CGRectMake(point.x, point.y, 1, 1), throwing.displays, throwing.count);
    if (screen < 0) {
        MSG(void, pool, "drain");
        return false;
    }
    throwing.ax = copyThrowWindow(point, &throwing.actual, &throwing.previous, &pid);
    if (!throwing.ax) {
        MSG(void, pool, "drain");
        return false;
    }
    if (stashIndex(throwing.ax) >= 0) {
        finishThrow(false);
        MSG(void, pool, "drain");
        return false;
    }
    throwing.area = throwing.displays[screen];
    throwing.start = point;
    throwing.selection = -1;
    throwing.drag = drag;
    if (!drag)
        showThrowPicker(pid);
    if (throwActiveTap)
        CGEventTapEnable(throwActiveTap, true);
    MSG(void, pool, "drain");
    return true;
}
static void moveThrow(CGPoint point) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    CGPoint delta = CGPointMake(point.x - throwing.start.x, point.y - throwing.start.y);
    CGRect target = throwing.actual;
    if (throwing.drag) {
        if (throwing.drag == ThrowMove) {
            target = CGRectOffset(target, delta.x, delta.y);
            int screen = displayForFrame(CGRectMake(point.x, point.y, 1, 1), throwing.displays, throwing.count);
            CGRect area = screen < 0 ? throwing.area : throwing.displays[screen];
            target.origin.y = fmax(area.origin.y, fmin(target.origin.y, CGRectGetMaxY(area) - 32));
            target.origin.x =
                fmax(area.origin.x - target.size.width + 48, fmin(target.origin.x, CGRectGetMaxX(area) - 48));
        } else {
            target.size.width = fmax(80, target.size.width + delta.x);
            target.size.height = fmax(48, target.size.height + delta.y);
        }
    } else {
        int next = throwDirection(delta, 6 << throwOptions[ThrowSensitivity], throwOptions[ThrowLong]);
        if (next == throwing.selection) {
            MSG(void, pool, "drain");
            return;
        }
        MSG(void, CLS("CATransaction"), "begin");
        ONE(void, CLS("CATransaction"), "setDisableActions:", BOOL, !throwPicker.motion);
        ONE(void, CLS("CATransaction"), "setAnimationDuration:", double, .09);
        styleThrowDirection(throwing.selection, false);
        styleThrowDirection(next, true);
        MSG(void, CLS("CATransaction"), "commit");
        throwing.selection = next;
        ManualAction action = next < 0 ? ManualCount : (ManualAction)throwOptions[ThrowDirections + next];
        ONE(void, throwPicker.icon, "setAccessibilityValue:", id, next < 0 ? NULL : STR(throwActionNames[action]));
        throwing.restore = action == ManualRestore;
        target = next < 0           ? CGRectZero
                 : throwing.restore ? throwing.previous
                                    : manualTarget(action, throwing.actual, throwing.area);
    }
    if (CGRectEqualToRect(target, throwing.target)) {
        MSG(void, pool, "drain");
        return;
    }
    bool first = CGRectIsEmpty(throwing.target);
    throwing.target = target;
    // A continuous drag only changes the frame of the existing preview.
    if (throwing.drag && !first) {
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(borderPanel, sel_registerName("setFrame:display:"),
                                                        stashFlip(target), NO);
        MSG(void, pool, "drain");
        return;
    }
    updateTileOverlay(target, true);
    if (first && !CGRectIsEmpty(target) && snapAreas.animate)
        uiReveal(GET(borderPanel, "contentView"), .12);
    MSG(void, pool, "drain");
}
static CGEventRef throwEvent(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *context) {
    (void)proxy;
    (void)context;
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        finishThrow(false);
        throwSwallowed = -1;
        if (throwIdleTap)
            CGEventTapEnable(throwIdleTap, true);
        return event;
    }
    if (sessionLocked || quitting || !snappingEnabled || captureRunning() || throwUI.surface.panel) {
        finishThrow(false);
        throwSwallowed = -1;
        return event;
    }
    unsigned mods = cgEventModifiers(CGEventGetFlags(event));
    unsigned hold = throwMods[throwOptions[ThrowHold]];
    int input = throwOptions[ThrowInput];
    CGPoint point = CGEventGetLocation(event);
    if (type == kCGEventFlagsChanged) {
        if (throwing.ax) {
            unsigned required = throwing.drag ? throwMods[throwOptions[throwing.drag]] : hold;
            if (mods != required)
                finishThrow((mods & ~required) == 0);
        } else if (mods == hold && (input == 0 || input == 4) && throwSwallowed < 0 &&
                   !CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft))
            beginThrow(point, 0);
    } else if (throwing.ax && type == kCGEventKeyDown) {
        bool escape = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode) == kVK_Escape;
        finishThrow(false);
        if (escape)
            return NULL;
    } else if (type == kCGEventLeftMouseDown || type == kCGEventRightMouseDown || type == kCGEventOtherMouseDown) {
        finishThrow(false);
        int button = (int)CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber);
        int drag = mods && mods == throwMods[throwOptions[ThrowMove]]     ? ThrowMove
                   : mods && mods == throwMods[throwOptions[ThrowResize]] ? ThrowResize
                                                                          : 0;
        bool reserved = (stashDrag && (mods & stashModifier)) ||
                        (snapAreas.enabled && snapAreas.modifier && (mods & snapAreas.modifier) == snapAreas.modifier);
        if (throwSwallowed < 0 &&
            ((button == 0 && drag && !reserved) || (input >= 1 && input <= 3 && button == input + 1 && mods == hold)) &&
            beginThrow(point, button == 0 ? drag : 0)) {
            throwSwallowed = button;
            return NULL;
        }
    } else if (type == kCGEventLeftMouseUp || type == kCGEventOtherMouseUp) {
        if (CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber) == throwSwallowed) {
            throwSwallowed = -1;
            finishThrow(true);
            return NULL;
        }
    } else if (type == kCGEventLeftMouseDragged || type == kCGEventOtherMouseDragged) {
        if (CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber) == throwSwallowed) {
            if (throwing.ax)
                moveThrow(point);
            return NULL;
        }
    } else if (throwing.ax && type == kCGEventMouseMoved && input == 0)
        moveThrow(point);
    else if (throwing.ax && type == kCGEventScrollWheel && input == 4 && !throwing.drag &&
             CGEventGetIntegerValueField(event, kCGScrollWheelEventIsContinuous) &&
             !CGEventGetIntegerValueField(event, kCGScrollWheelEventMomentumPhase)) {
        throwing.scroll.x += CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis2);
        throwing.scroll.y -= CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis1);
        moveThrow(CGPointMake(throwing.start.x + throwing.scroll.x, throwing.start.y + throwing.scroll.y));
        return NULL;
    }
    return event;
}
static CFMachPortRef installThrowTap(CGEventMask mask, bool enabled) {
    CFMachPortRef tap =
        CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask, throwEvent, NULL);
    if (!tap)
        return NULL;
    CGEventTapEnable(tap, enabled);
    CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL, tap, 0);
    CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
    CFRelease(source);
    return tap;
}
static void removeThrowTaps(void) {
    if (throwIdleTap) {
        CFMachPortInvalidate(throwIdleTap);
        CFRelease(throwIdleTap);
        throwIdleTap = NULL;
    }
    if (throwActiveTap) {
        CFMachPortInvalidate(throwActiveTap);
        CFRelease(throwActiveTap);
        throwActiveTap = NULL;
    }
    throwSwallowed = -1;
}
static void configureThrow(bool enabled) {
    finishThrow(false);
    if (enabled)
        loadThrowOptions();
    if (!enabled || !throwOptions[ThrowEnabled]) {
        removeThrowTaps();
        MSG(void, throwPicker.panel, "release");
        memset(&throwPicker, 0, sizeof throwPicker);
        return;
    }
    // With the default pointer trigger only modifier changes wake the idle tap.
    CGEventMask idle = CGEventMaskBit(kCGEventFlagsChanged);
    if (throwOptions[ThrowMove] || throwOptions[ThrowResize])
        idle |= CGEventMaskBit(kCGEventLeftMouseDown) | CGEventMaskBit(kCGEventLeftMouseDragged) |
                CGEventMaskBit(kCGEventLeftMouseUp);
    if (throwOptions[ThrowInput] >= 1 && throwOptions[ThrowInput] <= 3)
        idle |= CGEventMaskBit(kCGEventOtherMouseDown) | CGEventMaskBit(kCGEventOtherMouseDragged) |
                CGEventMaskBit(kCGEventOtherMouseUp);
    static CGEventMask installed;
    if (throwIdleTap && idle == installed)
        return;
    removeThrowTaps();
    installed = idle;
    CGEventMask active = CGEventMaskBit(kCGEventMouseMoved) | CGEventMaskBit(kCGEventKeyDown) |
                         CGEventMaskBit(kCGEventScrollWheel) | CGEventMaskBit(kCGEventLeftMouseDown) |
                         CGEventMaskBit(kCGEventRightMouseDown) | CGEventMaskBit(kCGEventOtherMouseDown);
    throwActiveTap = installThrowTap(active & ~idle, false);
    if (throwActiveTap)
        throwIdleTap = installThrowTap(idle, true);
    if (!throwIdleTap) {
        removeThrowTaps();
        saveThrowOption(ThrowEnabled, 0);
        throwOptions[ThrowEnabled] = 0;
        managerError("Window Throw unavailable", "Allow Accessibility access for Orbit and try again.");
    }
}
