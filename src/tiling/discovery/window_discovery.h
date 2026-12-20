#pragma once

// A discovery snapshot lasts only until registration. Some providers
// implement individual attributes but not the multi-attribute request.
static bool discover(AXUIElementRef ax, CGRect *r, bool *minimized) {
    const void *keys[] = {kAXSubroleAttribute, CFSTR("AXFullScreen"), CFSTR("AXFrame"), kAXMinimizedAttribute};
    CFArrayRef attrs = CFArrayCreate(NULL, keys, 4, &kCFTypeArrayCallBacks), values = NULL;
    AXError error = AXUIElementCopyMultipleAttributeValues(ax, attrs, 0, &values);
    CFRelease(attrs);
    if (!error && values && CFArrayGetCount(values) == 4) {
        // Partial replies can carry an AX error in an individual slot.
        for (int i = 0; i < 4; i++) {
            CFTypeRef v = CFArrayGetValueAtIndex(values, i);
            AXError slot;
            if (CFGetTypeID(v) == AXValueGetTypeID() && AXValueGetValue(v, kAXValueAXErrorType, &slot) &&
                unavailable(slot)) {
                CFRelease(values);
                return false;
            }
        }
        CFTypeRef role = CFArrayGetValueAtIndex(values, 0), full = CFArrayGetValueAtIndex(values, 1),
                  rect = CFArrayGetValueAtIndex(values, 2), mini = CFArrayGetValueAtIndex(values, 3);
        // Keep usable fields from a partial reply. Each fallback is a synchronous app call.
        bool standard = CFGetTypeID(role) == CFStringGetTypeID()
                            ? CFEqual(role, kAXStandardWindowSubrole)
                            : eq(ax, kAXSubroleAttribute, kAXStandardWindowSubrole);
        bool manage =
            standard && !(CFGetTypeID(full) == CFBooleanGetTypeID() ? CFEqual(full, kCFBooleanTrue)
                                                                    : eq(ax, CFSTR("AXFullScreen"), kCFBooleanTrue));
        if (manage && !(CFGetTypeID(rect) == AXValueGetTypeID() && AXValueGetValue(rect, kAXValueCGRectType, r) &&
                        usableFrame(*r)))
            manage = frame(ax, r);
        if (manage)
            *minimized = CFGetTypeID(mini) == CFBooleanGetTypeID() ? CFEqual(mini, kCFBooleanTrue)
                                                                   : eq(ax, kAXMinimizedAttribute, kCFBooleanTrue);
        CFRelease(values);
        return manage;
    }
    if (values)
        CFRelease(values);
    if (unavailable(error) || !eq(ax, kAXSubroleAttribute, kAXStandardWindowSubrole) ||
        eq(ax, CFSTR("AXFullScreen"), kCFBooleanTrue) || !frame(ax, r))
        return false;
    *minimized = eq(ax, kAXMinimizedAttribute, kCFBooleanTrue);
    return true;
}
typedef struct {
    bool retryDesktop, rescan;
} ScanResult;
static ScanResult scan(pid_t pid, AXObserverRef observer) {
    ScanResult result = {0};
    // Reconcile before resolving the insertion anchor. A transfer detaches
    // its old leaf and can invalidate the batch's cached weight total.
    if (windowSpaces)
        for (int i = 0; i < n; i++)
            if (wins[i].pid == pid)
                reconcileWindow(&wins[i]);
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    CFArrayRef windows = readAttr(app, kAXWindowsAttribute);
    if (windows && CFGetTypeID(windows) == CFArrayGetTypeID()) {
        bool seen[WINDOWS] = {0};
        int existing = n;
        AttachBatch batch = {0};
        for (CFIndex j = 0; j < CFArrayGetCount(windows); j++) {
            AXUIElementRef ax = CFArrayGetValueAtIndex(windows, j);
            CGRect r;
            bool minimized;
            int index = find(ax, pid);
            if (index >= 0) {
                seen[index] = true;
                continue;
            }
            if (n == WINDOWS || !discover(ax, &r, &minimized))
                continue;
            Boolean can = false;
            if (AXUIElementIsAttributeSettable(ax, kAXSizeAttribute, &can) || !can ||
                AXUIElementIsAttributeSettable(ax, kAXPositionAttribute, &can) || !can)
                continue;
            CGWindowID id;
            if (_AXUIElementGetWindow(ax, &id) || !id)
                continue;
            int slot = ownerDesktop(id, -1);
            if (slot < 0) {
                result.retryDesktop = true;
                continue;
            }
            if (!remember(pid, id, r))
                continue;
            wins[n++] = (Window){.ax = CFRetain(ax),
                                 .application = CFRetain(app),
                                 .id = id,
                                 .floatingFrame = r,
                                 .pid = pid,
                                 .desktop = slot,
                                 .ws = slot == activeDesktop ? current : desktops[slot].active,
                                 .original = r,
                                 .minimized = minimized};
            // Insert beside the previous focus before AX reports the new key window.
            if (slot == activeDesktop && !wins[n - 1].minimized && spaces[current].initialized)
                attach(n - 1, &batch);
            CFStringRef events[] = {kAXUIElementDestroyedNotification,   kAXWindowMiniaturizedNotification,
                                    kAXWindowDeminiaturizedNotification, kAXResizedNotification,
                                    kAXWindowResizedNotification,        kAXMovedNotification,
                                    kAXWindowMovedNotification};
            for (size_t k = 0; k < sizeof events / sizeof *events; k++)
                AXObserverAddNotification(observer, ax, events[k], NULL);
        }
        bool full = n == WINDOWS;
        // A partial list alone cannot prove destruction. Probe only missing windows.
        for (int i = existing - 1; i >= 0; i--) {
            if (wins[i].pid != pid || seen[i])
                continue;
            CFTypeRef role = NULL;
            AXError error = AXUIElementCopyAttributeValue(wins[i].ax, kAXRoleAttribute, &role);
            if (role)
                CFRelease(role);
            if (error == kAXErrorInvalidUIElement)
                drop(i);
        }
        result.rescan = full && n < WINDOWS;
    }
    if (windows)
        CFRelease(windows);
    CFRelease(app);
    return result;
}
