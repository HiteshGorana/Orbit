#pragma once

// Some providers expose a placeholder AXFrame before their window has settled.
static bool usableFrame(CGRect r) {
    return isfinite(r.origin.x) && isfinite(r.origin.y) && isfinite(r.size.width) && isfinite(r.size.height) &&
           r.size.width > 0 && r.size.height > 0;
}

static bool frame(AXUIElementRef e, CGRect *out) {
    CGRect candidate;
    // AppKit exposes both coordinates in one reply. Other providers may
    // support only AXPosition and AXSize. Avoid retrying a timed-out app.
    CFTypeRef value = NULL;
    AXError error = AXUIElementCopyAttributeValue(e, CFSTR("AXFrame"), &value);
    if (value) {
        bool ok = !error && CFGetTypeID(value) == AXValueGetTypeID() &&
                  AXValueGetValue(value, kAXValueCGRectType, &candidate);
        CFRelease(value);
        if (ok && usableFrame(candidate)) {
            *out = candidate;
            return true;
        }
    }
    if (unavailable(error))
        return false;
    AXValueRef p = readAttr(e, kAXPositionAttribute);
    if (!p)
        return false;
    AXValueRef s = readAttr(e, kAXSizeAttribute);
    bool ok = s && CFGetTypeID(p) == AXValueGetTypeID() && CFGetTypeID(s) == AXValueGetTypeID() &&
              AXValueGetValue(p, kAXValueCGPointType, &candidate.origin) &&
              AXValueGetValue(s, kAXValueCGSizeType, &candidate.size);
    CFRelease(p);
    if (s)
        CFRelease(s);
    if (!ok || !usableFrame(candidate))
        return false;
    *out = candidate;
    return true;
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
