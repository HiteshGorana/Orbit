#pragma once

static bool frame(AXUIElementRef e, CGRect *r) {
    // AppKit exposes both coordinates in one reply. Other providers may
    // support only AXPosition and AXSize. Avoid retrying a timed-out app.
    CFTypeRef value = NULL;
    AXError error = AXUIElementCopyAttributeValue(e, CFSTR("AXFrame"), &value);
    if (value) {
        bool ok = !error && CFGetTypeID(value) == AXValueGetTypeID() && AXValueGetValue(value, kAXValueCGRectType, r);
        CFRelease(value);
        if (ok)
            return true;
    }
    if (unavailable(error))
        return false;
    AXValueRef p = readAttr(e, kAXPositionAttribute);
    if (!p)
        return false;
    AXValueRef s = readAttr(e, kAXSizeAttribute);
    bool ok = s && CFGetTypeID(p) == AXValueGetTypeID() && CFGetTypeID(s) == AXValueGetTypeID() &&
              AXValueGetValue(p, kAXValueCGPointType, &r->origin) && AXValueGetValue(s, kAXValueCGSizeType, &r->size);
    CFRelease(p);
    if (s)
        CFRelease(s);
    return ok;
}
static bool position(Window *w, CGPoint point) {
    AXValueRef p = AXValueCreate(kAXValueCGPointType, &point);
    AXError error = AXUIElementSetAttributeValue(w->ax, kAXPositionAttribute, p);
    CFRelease(p);
    return !error;
}
static bool setSize(Window *w, CGSize target) {
    AXValueRef size = AXValueCreate(kAXValueCGSizeType, &target);
    AXError error = AXUIElementSetAttributeValue(w->ax, kAXSizeAttribute, size);
    CFRelease(size);
    return !error;
}
