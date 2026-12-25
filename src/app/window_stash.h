#pragma once

// All geometry except the panel frames is in AX coordinates.
typedef struct {
    AXUIElementRef ax;
    AXObserverRef observer;
    pid_t pid;
    CGWindowID wid;
    CGRect original, area, shown, tab, parked;
    int edge;
    OrbitPanel surface;
    id button;
    bool visible, pinned, optionHid;
    uint64_t pending;
} StashedWindow;
static struct {
    StashedWindow windows[WINDOWS];
    int count;
    unsigned cycle;
    double height;
    bool worker;
    id local, global, pressed;
    uint64_t generation;
    bool reordered;
    pid_t peekingPid;
} stash;
static long stashOption(const char *key, long fallback) {
    id value = field(stashPrefs(), key);
    return value ? MSG(long, value, "longValue") : fallback;
}
static CGRect stashFlip(CGRect box) {
    box.origin.y = CGDisplayBounds(CGMainDisplayID()).size.height - CGRectGetMaxY(box);
    return box;
}
static int stashIndex(AXUIElementRef ax) {
    for (int i = 0; i < stash.count; i++)
        if (CFEqual(ax, stash.windows[i].ax))
            return i;
    return -1;
}
static CGRect stashTabRect(CGRect area, int edge, int index, int count, bool icons) {
    bool vertical = edge < 2;
    double length = vertical ? area.size.height : area.size.width;
    double step = fmin(40., (length - 80.) / count), thickness = icons ? 30 : 9;
    double offset = (length - step * count) / 2 + step * index + 2;
    double x = area.origin.x, y = area.origin.y;
    if (vertical)
        return CGRectMake(edge ? CGRectGetMaxX(area) - thickness - 3 : x + 3, y + offset, thickness, step - 4);
    return CGRectMake(x + offset, edge == 3 ? CGRectGetMaxY(area) - thickness - 3 : y + 3, step - 4, thickness);
}
static void layoutStashTabs(void) {
    stash.height = CGDisplayBounds(CGMainDisplayID()).size.height;
    bool icons = stashOption("icons", 1);
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        int rank = 0, total = 0;
        for (int j = 0; j < stash.count; j++)
            if (w->edge == stash.windows[j].edge && CGRectEqualToRect(w->area, stash.windows[j].area)) {
                total++;
                rank += j < i;
            }
        CGRect box = stashTabRect(w->area, w->edge, rank, total, icons);
        w->tab = box;
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(w->surface.panel, sel_registerName("setFrame:display:"),
                                                        stashFlip(box), YES);
        id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, w->pid);
        ONE(void, w->button, "setImagePosition:", long, icons ? 1 : 0);
        ONE(void, w->button, "setImage:", id, icons ? GET(running, "icon") : NULL);
        ONE(void, w->button, "setTitle:", id, icons ? STR("") : w->edge < 2 ? STR("│") : STR("─"));
        ONE(void, w->button, "setFrame:", CGRect,
            CGRectInset(((CGRect){CGPointZero, box.size}), icons ? 4 : 0, icons ? 4 : 0));
        refreshOrbitPanel(w->surface);
        MSG(void, w->surface.panel, "orderFrontRegardless");
    }
}
static void cancelStashDelay(void) {
    for (int i = 0; i < stash.count; i++)
        stash.windows[i].pending = 0;
}
static void removeStash(int index) {
    StashedWindow *w = &stash.windows[index];
    if (w->surface.panel == stash.pressed)
        stash.pressed = NULL;
    if (w->observer) {
        AXObserverRemoveNotification(w->observer, w->ax, kAXUIElementDestroyedNotification);
        bool shared = false;
        for (int i = 0; i < stash.count; i++)
            if (i != index && stash.windows[i].observer == w->observer)
                shared = true;
        if (!shared)
            CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(w->observer), kCFRunLoopCommonModes);
        CFRelease(w->observer);
    }
    discard(w->pid, w->wid);
    CFRelease(w->ax);
    ONE(void, w->surface.panel, "orderOut:", id, NULL);
    MSG(void, w->surface.panel, "autorelease");
    memmove(w, w + 1, (--stash.count - index) * sizeof *w);
    if (!stash.count) {
        stash.cycle = 0;
        if (stash.local)
            ONE(void, CLS("NSEvent"), "removeMonitor:", id, stash.local);
        if (stash.global)
            ONE(void, CLS("NSEvent"), "removeMonitor:", id, stash.global);
        stash.local = stash.global = NULL;
    } else
        layoutStashTabs();
}
static bool stashMove(StashedWindow *w, CGRect target, bool parking) {
    CGRect before, actual;
    if (!w->visible && !CGRectIsEmpty(w->parked))
        before = w->parked;
    else if (!readWindowFrame(w->ax, &before))
        return false;
    if (!CGRectEqualToRect(before, target) && !applySnapshotFrame(w->ax, before, target, w->area))
        return false;
    if (!readWindowFrame(w->ax, &actual))
        return false;
    // AppKit can clamp the title bar vertically. Only the outside x boundary matters.
    if (parking) {
        if (actual.origin.x < target.origin.x - 2)
            return false;
        w->parked = actual;
        return true;
    }
    w->parked = CGRectZero;
    w->shown = actual;
    return fabs(actual.origin.x - target.origin.x) < 4 && fabs(actual.origin.y - target.origin.y) < 4;
}
static bool hideStash(StashedWindow *w) {
    CGRect areas[SPACES], park = w->shown;
    int n = screens(areas);
    if (!n)
        return false;
    park.origin = parkingCorner(areas, n);
    if (!stashMove(w, park, true))
        return false;
    w->pending = 0;
    w->visible = w->pinned = false;
    if (stash.peekingPid == w->pid)
        stash.peekingPid = 0;
    refreshOrbitPanel(w->surface);
    return true;
}
static void showStash(StashedWindow *w, bool pin) {
    w->pending = 0;
    if (!w->visible) {
        CGRect area = w->area;
        CGRect box = restoredFrame(relativeFrame(w->original, area), area);
        if (w->edge == 0)
            box.origin.x = area.origin.x + fmin(34, area.size.width - box.size.width);
        if (w->edge == 1)
            box.origin.x = fmax(area.origin.x, CGRectGetMaxX(area) - box.size.width - 34);
        if (w->edge == 2)
            box.origin.y = area.origin.y + fmin(34, area.size.height - box.size.height);
        if (w->edge == 3)
            box.origin.y = fmax(area.origin.y, CGRectGetMaxY(area) - box.size.height - 34);
        if (!stashMove(w, box, false))
            return;
        w->visible = true;
        // Activate the window's app so a hovered stash pops in front of any other app.
        id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, w->pid);
        if (!pin)
            stash.peekingPid = w->pid;
        if (running)
            ONE(BOOL, running, "activateWithOptions:", unsigned long, 1UL << 1);
        AXUIElementPerformAction(w->ax, kAXRaiseAction);
        ONE(void, GET(w->surface.fxView, "layer"), "setBorderColor:", CGColorRef,
            MSG(CGColorRef, GET(CLS("NSColor"), "systemBlueColor"), "CGColor"));
    }
    if (pin && stash.peekingPid == w->pid)
        stash.peekingPid = 0;
    w->pinned |= pin;
}
static bool restoreStash(int index, bool displaysChanged) {
    StashedWindow *w = &stash.windows[index];
    CGRect target = w->original;
    if (displaysChanged) {
        CGRect areas[SPACES];
        int n = screens(areas);
        if (!n)
            return false;
        int best = displayForFrame(target, areas, n);
        w->area = areas[best < 0 ? 0 : best];
        target = restoredFrame(relativeFrame(target, w->area), w->area);
        w->original = target;
    }
    w->parked = CGRectZero;
    if (!stashMove(w, target, false)) {
        CFTypeRef role = NULL;
        AXError error = AXUIElementCopyAttributeValue(w->ax, kAXRoleAttribute, &role);
        if (role)
            CFRelease(role);
        if (error != kAXErrorInvalidUIElement)
            return false;
    }
    removeStash(index);
    return true;
}
static bool restoreStashes(bool displaysChanged) {
    cancelStashDelay();
    for (int i = stash.count - 1; i >= 0; i--)
        restoreStash(i, displaysChanged);
    if (stash.count) {
        layoutStashTabs();
        return false;
    }
    if (stash.worker) {
        stash.worker = false;
        return stopRecovery();
    }
    return true;
}
static void stashDelay(StashedWindow *w, bool hide) {
    if (w->pending)
        return;
    uint64_t generation = w->pending = ++stash.generation;
    long delay = stashOption(hide ? "hide" : "reveal", 3);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay * 100 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (sessionLocked || quitting)
          return;
      for (int i = 0; i < stash.count; i++) {
          StashedWindow *entry = &stash.windows[i];
          if (entry->pending != generation)
              continue;
          entry->pending = 0;
          if (hide) {
              if (!entry->pinned)
                  hideStash(entry);
          } else
              showStash(entry, false);
          break;
      }
    });
}
static void stashPointerWithFlags(long type, CGPoint p, bool option) {
    StashedWindow *hit = NULL, *pressed = NULL;
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        if (CGRectContainsPoint(w->tab, p))
            hit = w;
        if (w->surface.panel == stash.pressed)
            pressed = w;
    }
    if (type == 1) {
        stash.pressed = hit ? hit->surface.panel : NULL;
        stash.reordered = false;
    }
    if (type == 6 && pressed && hit && hit != pressed && hit->edge == pressed->edge &&
        CGRectEqualToRect(hit->area, pressed->area)) {
        StashedWindow tmp = *pressed;
        *pressed = *hit;
        *hit = tmp;
        stash.reordered = true;
        layoutStashTabs();
        return;
    }
    if (type == 2) {
        if (pressed && pressed == hit && !stash.reordered)
            showStash(hit, true);
        stash.pressed = NULL;
    }
    if (option && hit && hit->visible && !stash.pressed && type != 6) {
        if (hideStash(hit))
            hit->optionHid = true;
    }
    // Leaving one tab and entering another can start two independent delays.
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        if (hit != w)
            w->optionHid = false;
        bool inside = w->visible && CGRectContainsPoint(w->shown, p);
        if (type == 1 && inside && !hit)
            w->pinned = true;
        if (w->visible && !w->pinned && !inside && w != hit)
            stashDelay(w, true);
        else if (!w->visible && hit == w && !option && !w->optionHid && !stash.pressed && type != 6 && type != 12)
            stashDelay(w, false);
        else
            w->pending = 0;
    }
}
static inline void stashPointer(long type, CGPoint p) { stashPointerWithFlags(type, p, false); }
static void stashEvent(id event) {
    if (quitting || sessionLocked)
        return;
    long type = MSG(long, event, "type");
    if (type == 10) {
        if (MSG(unsigned short, event, "keyCode") != kVK_Escape)
            return;
        cancelStashDelay();
        for (int i = 0; i < stash.count; i++)
            if (stash.windows[i].visible && !stash.windows[i].pinned)
                hideStash(&stash.windows[i]);
        return;
    }
    unsigned long flags = MSG(unsigned long, event, "modifierFlags");
    bool option = (flags & (1UL << 19)) != 0;
    CGPoint p = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    p.y = stash.height - p.y;
    stashPointerWithFlags(type, p, option);
}
static void watchStash(void) {
    if (stash.local)
        return;
    unsigned long mask = (1UL << 1) | (1UL << 2) | (1UL << 5) | (1UL << 6) | (1UL << 10) | (1UL << 12);
    stash.local = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), mask, ^id(id ev) {
          stashEvent(ev);
          return ev;
        });
    stash.global = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), mask, ^(id ev) {
          stashEvent(ev);
        });
}
static void stashNotification(AXObserverRef observer, AXUIElementRef ax, CFStringRef name, void *context) {
    (void)observer;
    (void)context;
    int i = stashIndex(ax);
    if (i < 0)
        return;
    if (CFEqual(name, kAXUIElementDestroyedNotification))
        removeStash(i);
    else if (!sessionLocked && !quitting && !stash.windows[i].visible) {
        // Background AXRaise can emit a delayed focus notification after a peek.
        id front = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
        if (MSG(pid_t, front, "processIdentifier") == stash.windows[i].pid)
            showStash(&stash.windows[i], true);
    }
}
static void stashActivated(pid_t pid) {
    if (stash.peekingPid == pid) {
        stash.peekingPid = 0;
        return;
    }
    for (int i = 0; i < stash.count; i++)
        if (stash.windows[i].pid == pid) {
            AXUIElementRef ax = copyFocusedWindow();
            if (ax) {
                int index = stashIndex(ax);
                if (index >= 0)
                    showStash(&stash.windows[index], true);
                CFRelease(ax);
            }
            break;
        }
}
// Leave mouse tracking to the local monitor so a drag can cross panel boundaries.
static void stashTabDown(id self, SEL cmd, id event) {
    (void)self;
    (void)cmd;
    (void)event;
}
static void stashTabAction(id self, SEL cmd, id sender) {
    (void)cmd;
    (void)sender;
    for (int i = 0; i < stash.count; i++)
        if (stash.windows[i].button == self)
            showStash(&stash.windows[i], true);
}
static void stashCandidate(AXUIElementRef ax, CGRect original, CGRect area, int edge, id row) {
    int existing = stashIndex(ax);
    if (existing < 0 && stash.count >= WINDOWS)
        return;
    pid_t pid;
    if (AXUIElementGetPid(ax, &pid) || pid == getpid() || pid <= 0)
        return;
    id appInfo = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    if (!appInfo || MSG(long, appInfo, "activationPolicy") != 0)
        return;
    CGRect frame;
    CFStringRef title = NULL;
    bool minimized = false;
    CGWindowID wid;
    id label;
    if (row) {
        wid = (CGWindowID)integerField(row, "window");
        label = field(row, "title");
        frame = original;
    } else {
        if (!snapshotFrame(ax, &frame, &wid, &title, &minimized))
            return;
        label = GET((id)title, "autorelease");
    }
    if (minimized)
        return;
    if (CGRectIsEmpty(original))
        original = frame;
    if (CGRectIsEmpty(area)) {
        CGRect list[SPACES];
        int n = screens(list), best = displayForFrame(frame, list, n);
        if (best < 0)
            return;
        area = list[best];
    }
    int count = 1;
    for (int i = 0; i < stash.count; i++)
        if (i != existing && stash.windows[i].edge == edge && CGRectEqualToRect(stash.windows[i].area, area))
            count++;
    if ((edge < 2 ? area.size.height : area.size.width) < 80 + count * 24)
        return;
    if (existing >= 0) {
        // Reuse the tab and keep the recovery frame from the first stash.
        StashedWindow *entry = &stash.windows[existing];
        if (!entry->visible || !hideStash(entry))
            return;
        entry->edge = edge;
        entry->area = area;
        layoutStashTabs();
        return;
    }
    if (!stash.worker && !(stash.worker = startRecovery(stop)))
        return;
    if (!remember(pid, wid, original))
        return;
    StashedWindow *w = &stash.windows[stash.count++];
    *w = (StashedWindow){
        .ax = CFRetain(ax), .pid = pid, .wid = wid, .area = area, .original = original, .shown = frame, .edge = edge};
    for (int i = 0; i < stash.count - 1; i++)
        if (stash.windows[i].pid == pid && stash.windows[i].observer) {
            w->observer = (AXObserverRef)CFRetain(stash.windows[i].observer);
            break;
        }
    if (!w->observer && !AXObserverCreate(pid, stashNotification, &w->observer)) {
        AXUIElementRef application = AXUIElementCreateApplication(pid);
        AXObserverAddNotification(w->observer, application, kAXFocusedWindowChangedNotification, NULL);

        CFRelease(application);
        CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(w->observer), kCFRunLoopCommonModes);
    }
    if (w->observer)
        AXObserverAddNotification(w->observer, ax, kAXUIElementDestroyedNotification, NULL);
    w->surface = makeOrbitSurface(CGRectMake(0, 0, 32, 32));
    ONE(void, w->surface.panel, "setBecomesKeyOnlyIfNeeded:", BOOL, YES);
    ONE(void, GET(w->surface.fxView, "layer"), "setCornerRadius:", double, 8.);
    Class buttonClass = CLS("OrbitStashTab");
    if (!buttonClass) {
        buttonClass = objc_allocateClassPair(CLS("NSButton"), "OrbitStashTab", 0);
        class_addMethod(buttonClass, sel_registerName("mouseDown:"), (IMP)stashTabDown, "v@:@");
        class_addMethod(buttonClass, sel_registerName("pinStash:"), (IMP)stashTabAction, "v@:@");
        objc_registerClassPair(buttonClass);
    }
    w->button = GET(buttonClass, "new");
    ONE(void, w->button, "setTarget:", id, w->button);
    ONE(void, w->button, "setAction:", SEL, sel_registerName("pinStash:"));
    ONE(void, w->button, "setBordered:", BOOL, NO);
    ONE(void, w->button, "setImageScaling:", long, 3);
    ONE(void, w->button, "setImagePosition:", long, 1);
    if (!MSG(long, label, "length"))
        label = GET(appInfo, "localizedName");
    ONE(void, w->button, "setToolTip:", id, label);
    ONE(void, w->button, "setAccessibilityLabel:", id, label);
    ONE(void, w->surface.fxView, "addSubview:", id, w->button);
    MSG(void, w->button, "release");
    if (!hideStash(w) && restoreStash(stash.count - 1, false))
        return;
    layoutStashTabs();
    if (stashOption("animate", 1))
        uiReveal(w->surface.fxView, .12);
    watchStash();
}
static void stashWindow(AXUIElementRef ax, CGRect original, CGRect area, int edge) {
    stashCandidate(ax, original, area, edge, NULL);
}
static int stashEdge(CGPoint point, CGRect area, double distance) {
    double gaps[] = {fabs(point.x - area.origin.x), fabs(point.x - CGRectGetMaxX(area)), fabs(point.y - area.origin.y),
                     fabs(point.y - CGRectGetMaxY(area))};
    int edge = -1;
    for (int i = 0; i < 4; i++)
        if (gaps[i] <= distance) {
            distance = gaps[i];
            edge = i;
        }
    return edge;
}
static unsigned stashModifier;
static double stashDistance;
static bool handleStashDrag(AXUIElementRef ax, CGRect original, CGPoint point, unsigned mods, bool commit,
                            CGRect *preview, const CGRect *areas, int n) {
    if (!(mods & stashModifier)) {
        int index = commit ? stashIndex(ax) : -1;
        if (commit && index >= 0) {
            CGRect current;
            if (readWindowFrame(ax, &current) &&
                hypot(current.origin.x - original.origin.x, current.origin.y - original.origin.y) > 18)
                removeStash(index);
        }
        return false;
    }
    for (int i = 0; i < n; i++) {
        CGRect a = areas[i];
        // Reserve the menu bar and Dock. Do not arm a seam between adjacent displays.
        if (!CGRectContainsPoint(a, point))
            continue;
        int edge = stashEdge(point, a, stashDistance);
        if (edge < 0)
            break;
        CGPoint beyond = point;
        if (edge < 2)
            beyond.x = edge ? CGRectGetMaxX(a) + 1 : a.origin.x - 1;
        else
            beyond.y = edge == 3 ? CGRectGetMaxY(a) + 1 : a.origin.y - 1;
        for (int j = 0; j < n; j++)
            if (j != i && CGRectContainsPoint(areas[j], beyond))
                return true;
        if (commit) {
            stashWindow(ax, original, a, edge);
        } else if (edge < 2)
            *preview = CGRectMake(edge ? CGRectGetMaxX(a) - 3 : a.origin.x, a.origin.y + 10, 3, a.size.height - 20);
        else
            *preview = CGRectMake(a.origin.x + 10, edge == 3 ? CGRectGetMaxY(a) - 3 : a.origin.y, a.size.width - 20, 3);
        break;
    }
    return true;
}
static void stashCommand(unsigned action) {
    if (!snappingEnabled || !stashEnabled() || sessionLocked || quitting)
        return;
    if (action == 8) {
        restoreStashes(false);
        return;
    }
    if (action == 6) {
        cancelStashDelay();
        if (stash.count) {
            for (int i = 0; i < stash.count; i++)
                if (stash.windows[i].visible && !stash.windows[i].pinned)
                    hideStash(&stash.windows[i]);
            showStash(&stash.windows[stash.cycle++ % stash.count], false);
        }
        return;
    }
    AXUIElementRef focused = copyFocusedWindow();
    if (!focused)
        return;
    int index = stashIndex(focused);
    if (action == 7) {
        CGRect areas[SPACES];
        int n = screens(areas);
        CFMutableArrayRef elements = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        id rows = captureLayoutRows(NULL, elements, areas, n);
        id identifiers[SPACES];
        for (int i = 0; i < n; i++)
            identifiers[i] = screenIdentifier(i);
        for (CFIndex i = 0; i < CFArrayGetCount(elements); i++) {
            AXUIElementRef ax = CFArrayGetValueAtIndex(elements, i);
            if (CFEqual(ax, focused) || !n)
                continue;
            id row = at(rows, i);
            CGRect area = areas[layoutDisplay(row, identifiers, n)];
            CGRect ratio = layoutRect(row);
            CGRect original =
                CGRectMake(round(area.origin.x + area.size.width * ratio.origin.x),
                           round(area.origin.y + area.size.height * ratio.origin.y),
                           round(area.size.width * ratio.size.width), round(area.size.height * ratio.size.height));
            stashCandidate(ax, original, area, 1, row);
        }
        CFRelease(elements);
    } else if (index >= 0 && (action == 4 || action == 5))
        restoreStash(index, false);
    else if (action <= 4)
        stashWindow(focused, CGRectZero, CGRectZero, action == 4 ? 1 : (int)action);
    CFRelease(focused);
}
