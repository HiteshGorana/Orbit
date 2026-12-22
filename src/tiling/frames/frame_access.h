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
// Chromium animates AX window moves/resizes while AXEnhancedUserInterface is enabled.
// One strip pass may move multiple windows owned by the same application.
// Reuse only negative answers, never an error or a flag we temporarily changed.
static pid_t stripPlainApp = -1;
static bool enhancedUI(Window *w) {
    if (stripPlainApp > 0 && w->pid == stripPlainApp)
        return false;
    if (!w->application)
        return false;
    CFTypeRef value = NULL;
    AXError error = AXUIElementCopyAttributeValue(w->application, CFSTR("AXEnhancedUserInterface"), &value);
    bool on = !error && value && CFGetTypeID(value) == CFBooleanGetTypeID() && CFBooleanGetValue((CFBooleanRef)value);
    if (stripPlainApp >= 0 && !on && (error == kAXErrorAttributeUnsupported || (!error && value == kCFBooleanFalse)))
        stripPlainApp = w->pid;
    if (value)
        CFRelease(value);
    return on;
}
static bool setWindowAttr(Window *w, CFStringRef key, CFTypeRef value) {
    bool restore = enhancedUI(w);
    if (restore)
        AXUIElementSetAttributeValue(w->application, CFSTR("AXEnhancedUserInterface"), kCFBooleanFalse);
    AXError error = AXUIElementSetAttributeValue(w->ax, key, value);
    if (restore)
        AXUIElementSetAttributeValue(w->application, CFSTR("AXEnhancedUserInterface"), kCFBooleanTrue);
    return !error;
}
static bool position(Window *w, CGPoint point) {
    AXValueRef p = AXValueCreate(kAXValueCGPointType, &point);
    bool ok = setWindowAttr(w, kAXPositionAttribute, p);
    CFRelease(p);
    return ok;
}
static bool setSize(Window *w, CGSize target) {
    AXValueRef size = AXValueCreate(kAXValueCGSizeType, &target);
    bool ok = setWindowAttr(w, kAXSizeAttribute, size);
    CFRelease(size);
    return ok;
}
