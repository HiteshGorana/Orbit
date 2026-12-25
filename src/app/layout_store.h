#pragma once

// Only property-list values cross the session boundary. AX elements live for
// one capture/apply pass, in a separate CF array parallel to the metadata.
static id layoutLibrary(void) {
    id list = ONE(id, preferences, "arrayForKey:", id, STR("SavedLayoutsV1"));
    return list ? list : GET(CLS("NSArray"), "array");
}
static long countOf(id list) { return MSG(long, list, "count"); }
static id at(id list, long index) {
    return index >= 0 && index < countOf(list) ? ONE(id, list, "objectAtIndex:", long, index) : NULL;
}
static id field(id obj, const char *key) { return ONE(id, obj, "objectForKey:", id, STR(key)); }
static void put(id obj, const char *key, id value) {
    if (value)
        ((void (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName("setObject:forKey:"), value, STR(key));
    else
        ONE(void, obj, "removeObjectForKey:", id, STR(key));
}
static id num(long value) { return ONE(id, CLS("NSNumber"), "numberWithLong:", long, value); }
static long integerField(id obj, const char *key) { return MSG(long, field(obj, key), "longValue"); }
static id mutableLayoutCopy(id obj) { return GET(GET(obj, "mutableCopy"), "autorelease"); }
static void setLayoutRect(id row, CGRect r) {
    CFDictionaryRef data = CGRectCreateDictionaryRepresentation(r);
    put(row, "rect", (id)data);
    CFRelease(data);
}
static CGRect layoutRect(id row) {
    CGRect r = CGRectZero;
    if (field(row, "rect"))
        CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)field(row, "rect"), &r);
    return r;
}
static id screenIdentifier(int index) {
    id screen = at(GET(CLS("NSScreen"), "screens"), index);
    CGDirectDisplayID display = (CGDirectDisplayID)integerField(GET(screen, "deviceDescription"), "NSScreenNumber");
    CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(display);
    if (!uuid)
        return num(index);
    CFStringRef value = CFUUIDCreateString(NULL, uuid);
    CFRelease(uuid);
    return GET((id)value, "autorelease");
}
static CGRect relativeFrame(CGRect frame, CGRect area) {
    return CGRectMake((frame.origin.x - area.origin.x) / area.size.width,
                      (frame.origin.y - area.origin.y) / area.size.height, frame.size.width / area.size.width,
                      frame.size.height / area.size.height);
}
static CGRect restoredFrame(CGRect ratio, CGRect area) {
    double w = fmin(area.size.width, fmax(1, round(area.size.width * ratio.size.width)));
    double h = fmin(area.size.height, fmax(1, round(area.size.height * ratio.size.height)));
    return CGRectMake(area.origin.x + fmin(area.size.width - w, fmax(0, round(area.size.width * ratio.origin.x))),
                      area.origin.y + fmin(area.size.height - h, fmax(0, round(area.size.height * ratio.origin.y))), w,
                      h);
}
static bool layoutContains(id rows, id bundle) {
    for (long i = 0; i < countOf(rows); i++)
        if (ONE(BOOL, field(at(rows, i), "bundle"), "isEqual:", id, bundle) && !integerField(at(rows, i), "excluded"))
            return true;
    return false;
}
static int stashIndex(AXUIElementRef ax);
static void collectLayoutWindows(id rows, CFMutableArrayRef elements, id running, id bundle, CGRect *areas, int total,
                                 CFSetRef visible) {
    pid_t pid = MSG(pid_t, running, "processIdentifier");
    if (pid == getpid() || pid <= 0)
        return;
    id launched = GET(running, "launchDate");
    AXUIElementRef application = AXUIElementCreateApplication(pid);
    CFTypeRef windows = NULL;
    AXUIElementSetMessagingTimeout(application, .35);
    AXUIElementCopyAttributeValue(application, kAXWindowsAttribute, &windows);
    CFRelease(application);
    if (!windows)
        return;
    if (CFGetTypeID(windows) != CFArrayGetTypeID()) {
        CFRelease(windows);
        return;
    }
    for (CFIndex i = 0; i < CFArrayGetCount(windows); i++) {
        AXUIElementRef ax = CFArrayGetValueAtIndex(windows, i);
        CGRect actual;
        CGWindowID wid;
        CFStringRef title = NULL;
        bool minimized = false;
        if (stashIndex(ax) >= 0 || !snapshotFrame(ax, &actual, &wid, &title, &minimized))
            continue;
        id nameOfWindow = GET((id)title, "autorelease");
        if (visible && (minimized || !CFSetContainsValue(visible, num(wid))))
            continue;
        int best = displayForFrame(actual, areas, total);
        if (best < 0)
            continue;
        id row = GET(CLS("NSMutableDictionary"), "dictionary");
        put(row, "bundle", bundle);
        id name = GET(running, "localizedName");
        put(row, "name", name ? name : bundle);
        if (minimized)
            put(row, "minimized", num(1));
        put(row, "pid", num(pid));
        put(row, "started", launched);
        put(row, "window", num(wid));
        put(row, "display", screenIdentifier(best));
        setLayoutRect(row, relativeFrame(actual, areas[best]));
        if (nameOfWindow)
            put(row, "title", nameOfWindow);
        ONE(void, rows, "addObject:", id, row);
        if (elements)
            CFArrayAppendValue(elements, ax);
    }
    CFRelease(windows);
}
static bool layoutRaises(id layout) { return !field(layout, "raise") || integerField(layout, "raise"); }
static id captureLayoutRows(id wanted, CFMutableArrayRef elements, CGRect *areas, int total) {
    id rows = GET(CLS("NSMutableArray"), "array");
    CFMutableSetRef visible = NULL;
    id owners = NULL;
    if (!wanted) {
        CFArrayRef info = CGWindowListCopyWindowInfo(
            kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
        if (!info)
            return rows;
        visible = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
        owners = GET(CLS("NSMutableSet"), "set");
        for (CFIndex i = 0; i < CFArrayGetCount(info); i++) {
            CFDictionaryRef win = CFArrayGetValueAtIndex(info, i);
            if (MSG(int, CFDictionaryGetValue(win, kCGWindowLayer), "intValue"))
                continue;
            CFSetAddValue(visible, CFDictionaryGetValue(win, kCGWindowNumber));
            ONE(void, owners, "addObject:", id, (id)CFDictionaryGetValue(win, kCGWindowOwnerPID));
        }
        CFRelease(info);
    }
    id apps = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "runningApplications");
    for (long i = 0; i < countOf(apps); i++) {
        id running = at(apps, i), bundle = GET(running, "bundleIdentifier");
        if (!bundle)
            continue;
        if (wanted && !layoutContains(wanted, bundle))
            continue;
        if (owners && !ONE(BOOL, owners, "containsObject:", id, num(MSG(pid_t, running, "processIdentifier"))))
            continue;
        collectLayoutWindows(rows, elements, running, bundle, areas, total, visible);
    }
    if (visible)
        CFRelease(visible);
    return rows;
}

static id undoRows;
static unsigned applyGeneration;
static int layoutDisplay(id row, id *identifiers, int total) {
    for (int i = 0; i < total; i++)
        if (ONE(BOOL, identifiers[i], "isEqual:", id, field(row, "display")))
            return i;
    return 0;
}
// Reserve surviving identities before matching titles and finally new app windows.
// An excluded or already matched window can never satisfy another slot.
static id positionLayout(id options, id wanted, id live, CFArrayRef elements, CGRect *areas, int total, bool raise,
                         bool undo) {
    id identifiers[SPACES];
    for (int i = 0; i < total; i++)
        identifiers[i] = screenIdentifier(i);
    id before = GET(CLS("NSMutableArray"), "array");
    id used = GET(CLS("NSMutableIndexSet"), "indexSet");
    id matched = GET(CLS("NSMutableIndexSet"), "indexSet");
    bool all = integerField(options, "all");
    for (int pass = 0; pass < (undo ? 1 : all ? 4 : 3); pass++) {
        for (long i = 0; i < countOf(wanted); i++) {
            id slot = at(wanted, i);
            if (pass < 3 && ONE(BOOL, matched, "containsIndex:", long, i))
                continue;
            for (long j = 0; j < countOf(live); j++) {
                id row = at(live, j);
                if (ONE(BOOL, used, "containsIndex:", long, j) ||
                    !ONE(BOOL, field(row, "bundle"), "isEqual:", id, field(slot, "bundle")))
                    continue;
                bool minimized = integerField(row, "minimized");
                if (minimized && !undo && !integerField(options, "restore"))
                    continue;
                id title = field(slot, "title");
                bool exact = title && ONE(BOOL, field(row, "title"), "isEqual:", id, title);
                if (!undo && integerField(options, "titles") && MSG(long, title, "length") && !exact)
                    continue;
                bool sameProcess = integerField(slot, "pid") == integerField(row, "pid") &&
                                   (!field(slot, "started") ||
                                    ONE(BOOL, field(slot, "started"), "isEqual:", id, field(row, "started")));
                if (pass == 0 && (!sameProcess || integerField(slot, "window") != integerField(row, "window")))
                    continue;
                if (pass == 1 && !exact)
                    continue;
                if (pass == 2 && sameProcess)
                    continue;
                if (pass == 3 && integerField(slot, "excluded"))
                    continue;
                ONE(void, used, "addIndex:", long, j);
                ONE(void, matched, "addIndex:", long, i);
                if (integerField(slot, "excluded"))
                    break;
                CGRect area =
                    areas[layoutDisplay(integerField(options, "currentScreen") ? row : slot, identifiers, total)];
                CGRect target = restoredFrame(layoutRect(slot), area);
                CGRect source = areas[layoutDisplay(row, identifiers, total)], r = layoutRect(row);
                CGRect actual =
                    CGRectMake(source.origin.x + round(r.origin.x * source.size.width),
                               source.origin.y + round(r.origin.y * source.size.height),
                               round(r.size.width * source.size.width), round(r.size.height * source.size.height));
                AXUIElementRef ax = CFArrayGetValueAtIndex(elements, j);
                if (minimized && AXUIElementSetAttributeValue(ax, kAXMinimizedAttribute, kCFBooleanFalse)) {
                    if (pass == 3)
                        continue;
                    break;
                }
                ONE(void, before, "addObject:", id, row);
                if (!applySnapshotFrame(ax, actual, target, area))
                    fprintf(stderr, "Orbit could not apply saved window frame\n");
                if (undo && integerField(slot, "minimized"))
                    AXUIElementSetAttributeValue(ax, kAXMinimizedAttribute, kCFBooleanTrue);
                if (raise) {
                    id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t,
                                     (pid_t)integerField(row, "pid"));
                    if (running && MSG(BOOL, running, "isHidden"))
                        MSG(BOOL, running, "unhide");
                    if (running)
                        ONE(BOOL, running, "activateWithOptions:", unsigned long, 1UL << 1);
                    AXUIElementPerformAction(ax, kAXRaiseAction);
                }
                if (pass != 3)
                    break;
            }
        }
    }
    return before;
}
static bool layoutsActive(void) { return managementDisabled && snappingEnabled && !sessionLocked && !quitting; }
static id hiddenByLayout;
static void restoreLayoutRows(id options, id rows, bool raise, bool undo) {
    if (!layoutsActive())
        return;
    if (!AXIsProcessTrusted()) {
        snappingPermissionError();
        return;
    }
    CGRect areas[SPACES];
    int total = screens(areas);
    if (!total)
        return;
    CFMutableArrayRef elements = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    id live = captureLayoutRows(rows, elements, areas, total);
    id before = positionLayout(options, rows, live, elements, areas, total, raise, undo);
    CFRelease(elements);
    if (countOf(before) || (undo && countOf(hiddenByLayout))) {
        if (undo)
            for (long i = 0; i < countOf(hiddenByLayout); i++)
                MSG(BOOL, at(hiddenByLayout, i), "unhide");
        MSG(void, hiddenByLayout, "release");
        hiddenByLayout = NULL;
        if (integerField(options, "hide")) {
            hiddenByLayout = GET(CLS("NSMutableArray"), "new");
            id apps = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "runningApplications");
            for (long i = 0; i < countOf(apps); i++) {
                id running = at(apps, i), bundle = GET(running, "bundleIdentifier");
                if (bundle && MSG(pid_t, running, "processIdentifier") != getpid() &&
                    !MSG(long, running, "activationPolicy") && !MSG(BOOL, running, "isHidden") &&
                    !layoutContains(rows, bundle) && MSG(BOOL, running, "hide"))
                    ONE(void, hiddenByLayout, "addObject:", id, running);
            }
        }
        MSG(void, undoRows, "release");
        undoRows = undo ? NULL : GET(before, "retain");
    } else
        MSG(void, CLS("NSSound"), "beep");
}
static id layoutAppURL(id bundle) {
    return ONE(id, GET(CLS("NSWorkspace"), "sharedWorkspace"), "URLForApplicationWithBundleIdentifier:", id, bundle);
}
static id launchingBundles;
static void applySaved(id layout) {
    if (!layout || !layoutsActive())
        return;
    if (!AXIsProcessTrusted()) {
        snappingPermissionError();
        return;
    }
    unsigned generation = ++applyGeneration;
    id rows = field(layout, "windows");
    bool raise = layoutRaises(layout);
    dispatch_group_t launches = NULL;
    MSG(void, launchingBundles, "release");
    launchingBundles = NULL;
    if (integerField(layout, "launch")) {
        id seen = GET(CLS("NSMutableSet"), "set");
        for (long i = 0; i < countOf(rows); i++) {
            id row = at(rows, i), bundle = field(row, "bundle");
            if (integerField(row, "excluded") || ONE(BOOL, seen, "containsObject:", id, bundle))
                continue;
            ONE(void, seen, "addObject:", id, bundle);
            if (countOf(ONE(id, CLS("NSRunningApplication"), "runningApplicationsWithBundleIdentifier:", id, bundle)))
                continue;
            id url = layoutAppURL(bundle);
            if (!url)
                continue;
            if (!launches)
                launches = dispatch_group_create();
            if (!launchingBundles)
                launchingBundles = GET(CLS("NSMutableSet"), "new");
            ONE(void, launchingBundles, "addObject:", id, bundle);
            dispatch_group_enter(launches);
            id config = GET(CLS("NSWorkspaceOpenConfiguration"), "configuration");
            ONE(void, config, "setActivates:", BOOL, raise);
            ((void (*)(id, SEL, id, id, void (^)(id, id)))objc_msgSend)(
                GET(CLS("NSWorkspace"), "sharedWorkspace"),
                sel_registerName("openApplicationAtURL:configuration:completionHandler:"), url, config,
                ^(id running, id error) {
                  (void)running;
                  (void)error;
                  dispatch_group_leave(launches);
                });
        }
    }
    if (!launches) {
        restoreLayoutRows(layout, rows, raise, false);
        return;
    }
    id pending = GET(launchingBundles, "retain");
    id retained = GET(layout, "retain");
    dispatch_group_notify(launches, dispatch_get_main_queue(), ^{
      // Give newly launched applications one main-loop settling interval.
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        if (launchingBundles == pending) {
            MSG(void, launchingBundles, "release");
            launchingBundles = NULL;
        }
        MSG(void, pending, "release");
        if (generation == applyGeneration)
            restoreLayoutRows(retained, field(retained, "windows"), raise, false);
        MSG(void, retained, "release");
      });
    });
    dispatch_release(launches);
}

enum {
    LayoutOnDemand,
    LayoutConnected,
    LayoutDisconnected,
    LayoutWake,
    LayoutOpened,
    LayoutStartup,
    LayoutTriggerCount
};
static id triggeredLayout(long event, id bundle) {
    if (!layoutsActive() || event == LayoutOnDemand ||
        (bundle && ONE(BOOL, launchingBundles, "containsObject:", id, bundle)))
        return NULL;
    id layouts = layoutLibrary();
    for (long i = 0; i < countOf(layouts); i++) {
        id layout = at(layouts, i);
        if (integerField(layout, "trigger") == event &&
            (event != LayoutOpened || layoutContains(field(layout, "windows"), bundle)))
            return layout;
    }
    return NULL;
}
static void scheduleLayout(long event, id bundle) {
    id layout = triggeredLayout(event, bundle);
    if (!layout)
        return;
    unsigned generation = ++applyGeneration;
    id retained = GET(layout, "retain");
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 400 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (generation == applyGeneration && layoutsActive() && AXIsProcessTrusted())
          applySaved(retained);
      MSG(void, retained, "release");
    });
}
static id layoutDisplays;
static void updateLayoutDisplays(bool notify) {
    if (!managementDisabled || !snappingEnabled) {
        MSG(void, layoutDisplays, "release");
        layoutDisplays = NULL;
        return;
    }
    id screensList = GET(CLS("NSScreen"), "screens"), current = GET(CLS("NSMutableSet"), "new");
    for (long i = 0; i < countOf(screensList); i++)
        ONE(void, current, "addObject:", id, screenIdentifier((int)i));
    if (notify && layoutDisplays && layoutsActive()) {
        if (!ONE(BOOL, current, "isSubsetOfSet:", id, layoutDisplays))
            scheduleLayout(LayoutConnected, NULL);
        else if (!ONE(BOOL, layoutDisplays, "isSubsetOfSet:", id, current))
            scheduleLayout(LayoutDisconnected, NULL);
    }
    MSG(void, layoutDisplays, "release");
    layoutDisplays = current;
}
