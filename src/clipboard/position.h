#pragma once

static bool clipCaretAnchor(CGRect r, double mainH, CGPoint *out) {
    // A collapsed text selection can have a height but no width.
    if (!isfinite(r.origin.x) || !isfinite(r.origin.y) || !isfinite(r.size.width) || !isfinite(r.size.height) ||
        r.size.width < 0 || r.size.height <= 0)
        return false;
    double y = mainH - CGRectGetMaxY(r);
    if (!isfinite(y))
        return false;
    *out = CGPointMake(r.origin.x, y);
    return true;
}

static bool clipCaretPoint(CGPoint *out) {
    AXUIElementRef sys = AXUIElementCreateSystemWide();
    AXUIElementRef focused = NULL;
    bool ok = false;
    if (AXUIElementCopyAttributeValue(sys, kAXFocusedUIElementAttribute, (CFTypeRef *)&focused) == kAXErrorSuccess &&
        focused) {
        CFTypeRef range = NULL;
        if (AXUIElementCopyAttributeValue(focused, kAXSelectedTextRangeAttribute, &range) == kAXErrorSuccess && range) {
            CFTypeRef boundsVal = NULL;
            if (AXUIElementCopyParameterizedAttributeValue(focused, kAXBoundsForRangeParameterizedAttribute, range,
                                                           &boundsVal) == kAXErrorSuccess &&
                boundsVal && CFGetTypeID(boundsVal) == AXValueGetTypeID()) {
                CGRect r = CGRectZero;
                if (AXValueGetValue((AXValueRef)boundsVal, kAXValueCGRectType, &r))
                    ok = clipCaretAnchor(r, CGDisplayBounds(CGMainDisplayID()).size.height, out);
            }
            if (boundsVal)
                CFRelease(boundsVal);
            CFRelease(range);
        }
        CFRelease(focused);
    }
    CFRelease(sys);
    return ok;
}

static CGRect clipPanelFrame(double height) {
    CGPoint anchor;
    if (!clipCaretPoint(&anchor))
        anchor = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    CGRect vis = clipVisibleFrameFor(anchor);
    double x = anchor.x;
    double y = anchor.y - height - 6;
    if (y < CGRectGetMinY(vis))
        y = anchor.y + 18;
    if (x + ClipW > CGRectGetMaxX(vis))
        x = CGRectGetMaxX(vis) - ClipW - 8;
    if (x < CGRectGetMinX(vis))
        x = CGRectGetMinX(vis) + 8;
    if (y + height > CGRectGetMaxY(vis))
        y = CGRectGetMaxY(vis) - height - 8;
    if (y < CGRectGetMinY(vis))
        y = CGRectGetMinY(vis) + 8;
    return CGRectMake(round(x), round(y), ClipW, height);
}
