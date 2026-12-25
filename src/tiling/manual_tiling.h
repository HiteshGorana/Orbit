#pragma once

bool snapshotFrame(AXUIElementRef ax, CGRect *actual, CGWindowID *wid, CFStringRef *title, bool *minimized) {
    *title = NULL;
    return !_AXUIElementGetWindow(ax, wid) && *wid && discoverWindow(ax, actual, minimized, title);
}

bool applySnapshotFrame(AXUIElementRef ax, CGRect before, CGRect target, CGRect area) {
    Window local = {.ax = ax, .last = before};
    if (AXUIElementGetPid(ax, &local.pid))
        return false;
    local.application = AXUIElementCreateApplication(local.pid);
    // Reuse negative enhanced-UI answers for this single frame transaction.
    stripPlainApp = 0;
    bool ok = writeFrame(&local, target, false);
    // Apps enforce their own minimum size. Re-anchor an oversized result once
    // when there is a risk of pushing its title bar or edge off the display.
    if (ok && !CGSizeEqualToSize(before.size, target.size) &&
        (target.origin.x > area.origin.x || target.origin.y > area.origin.y)) {
        CGRect actual;
        if (frame(ax, &actual) && (actual.size.width > target.size.width || actual.size.height > target.size.height)) {
            CGPoint point = target.origin;
            point.x = fmax(area.origin.x, fmin(point.x, CGRectGetMaxX(area) - actual.size.width));
            point.y = fmax(area.origin.y, fmin(point.y, CGRectGetMaxY(area) - actual.size.height));
            if (!CGPointEqualToPoint(point, actual.origin))
                ok = position(&local, point);
        }
    }
    stripPlainApp = -1;
    if (local.application)
        CFRelease(local.application);
    return ok;
}

CGRect manualTarget(ManualAction action, CGRect r, CGRect screen) {
    double width = screen.size.width, height = screen.size.height;
    if (action >= ManualLeftThird && action <= ManualRightThird) {
        int column = action - ManualLeftThird;
        double start = floor(width * column / 3);
        screen.origin.x += start;
        screen.size.width = floor(width * (column + 1) / 3) - start;
        return screen;
    }
    double left = floor(width / 2), top = floor(height / 2);
    if (action == ManualCenter || action == ManualGrow || action == ManualShrink) {
        double step = action == ManualGrow ? 0.1 : action == ManualShrink ? -0.1 : 0;
        double w = fmin(width, fmax(1, r.size.width + round(width * step)));
        double h = fmin(height, fmax(1, r.size.height + round(height * step)));
        CGRect anchor = action == ManualCenter ? screen : r;
        double x = round(CGRectGetMidX(anchor) - w / 2);
        double y = round(CGRectGetMidY(anchor) - h / 2);
        return CGRectMake(fmax(screen.origin.x, fmin(x, CGRectGetMaxX(screen) - w)),
                          fmax(screen.origin.y, fmin(y, CGRectGetMaxY(screen) - h)), w, h);
    }
    if (action == ManualLeft || action == ManualTopLeft || action == ManualBottomLeft)
        screen.size.width = left;
    if (action == ManualRight || action == ManualTopRight || action == ManualBottomRight) {
        screen.origin.x += left;
        screen.size.width -= left;
    }
    if (action == ManualTop || action == ManualTopLeft || action == ManualTopRight)
        screen.size.height = top;
    if (action == ManualBottom || action == ManualBottomLeft || action == ManualBottomRight) {
        screen.origin.y += top;
        screen.size.height -= top;
    }
    return screen;
}

int displayForFrame(CGRect actual, const CGRect *list, int count) {
    int best = -1;
    double largest = 0;
    for (int i = 0; i < count; i++) {
        CGRect overlap = CGRectIntersection(actual, list[i]);
        double area = overlap.size.width * overlap.size.height;
        if (area > largest) {
            best = i;
            largest = area;
        }
    }
    return best;
}

static const SnapAreasConfig defaultSnapAreas = {
    .enabled = true,
    .haptics = true,
    .animate = true,
    .assist = false,
    .distance = 12,
    .modifier = 0,
    .actions = {SnapActTopLeft, SnapActMaximize, SnapActTopRight, SnapActLeftHalf, SnapActRightHalf, SnapActBottomLeft,
                SnapActBottomHalf, SnapActBottomRight},
    .custom = {{{0, 0}, {.5, .5}},
               {{0, 0}, {1, 1}},
               {{.5, 0}, {.5, .5}},
               {{0, 0}, {.5, 1}},
               {{.5, 0}, {.5, 1}},
               {{0, .5}, {.5, .5}},
               {{0, .5}, {1, .5}},
               {{.5, .5}, {.5, .5}}},
};
SnapAreasConfig snapAreas = {
    .enabled = true,
    .haptics = true,
    .animate = true,
    .assist = false,
    .distance = 12,
    .modifier = 0,
    .actions = {SnapActTopLeft, SnapActMaximize, SnapActTopRight, SnapActLeftHalf, SnapActRightHalf, SnapActBottomLeft,
                SnapActBottomHalf, SnapActBottomRight},
    .custom = {{{0, 0}, {.5, .5}},
               {{0, 0}, {1, 1}},
               {{.5, 0}, {.5, .5}},
               {{0, 0}, {.5, 1}},
               {{.5, 0}, {.5, 1}},
               {{0, .5}, {.5, .5}},
               {{0, .5}, {1, .5}},
               {{.5, .5}, {.5, .5}}},
};
void (*snapFeedback)(bool show, bool haptic);
void (*snapAssistNotify)(SnapEvent event);

void snapAreasDefaults(SnapAreasConfig *out) {
    if (out)
        *out = defaultSnapAreas;
}

CGRect snapActionRatio(SnapAction action, CGRect custom) {
    switch (action) {
    case SnapActLeftHalf:
        return CGRectMake(0, 0, .5, 1);
    case SnapActRightHalf:
        return CGRectMake(.5, 0, .5, 1);
    case SnapActTopHalf:
        return CGRectMake(0, 0, 1, .5);
    case SnapActBottomHalf:
        return CGRectMake(0, .5, 1, .5);
    case SnapActTopLeft:
        return CGRectMake(0, 0, .5, .5);
    case SnapActTopRight:
        return CGRectMake(.5, 0, .5, .5);
    case SnapActBottomLeft:
        return CGRectMake(0, .5, .5, .5);
    case SnapActBottomRight:
        return CGRectMake(.5, .5, .5, .5);
    case SnapActLeftThird:
        return CGRectMake(0, 0, 1. / 3., 1);
    case SnapActCenterThird:
        return CGRectMake(1. / 3., 0, 1. / 3., 1);
    case SnapActRightThird:
        return CGRectMake(2. / 3., 0, 1. / 3., 1);
    case SnapActLeftTwoThirds:
        return CGRectMake(0, 0, 2. / 3., 1);
    case SnapActRightTwoThirds:
        return CGRectMake(1. / 3., 0, 2. / 3., 1);
    case SnapActMaximize:
        return CGRectMake(0, 0, 1, 1);
    case SnapActCenter:
        return CGRectMake(.15, .125, .7, .75);
    case SnapActCustom: {
        double w = fmin(1, fmax(.05, custom.size.width));
        double h = fmin(1, fmax(.05, custom.size.height));
        double x = fmin(1 - w, fmax(0, custom.origin.x));
        double y = fmin(1 - h, fmax(0, custom.origin.y));
        return CGRectMake(x, y, w, h);
    }
    default:
        return CGRectZero;
    }
}

CGRect snapActionFrame(SnapAction action, CGRect actual, CGRect screen, CGRect custom) {
    if (action == SnapActNone || CGRectIsEmpty(screen))
        return CGRectZero;
    if (action == SnapActLeftHalf)
        return manualTarget(ManualLeft, actual, screen);
    if (action == SnapActRightHalf)
        return manualTarget(ManualRight, actual, screen);
    if (action == SnapActTopHalf)
        return manualTarget(ManualTop, actual, screen);
    if (action == SnapActBottomHalf)
        return manualTarget(ManualBottom, actual, screen);
    if (action == SnapActTopLeft)
        return manualTarget(ManualTopLeft, actual, screen);
    if (action == SnapActTopRight)
        return manualTarget(ManualTopRight, actual, screen);
    if (action == SnapActBottomLeft)
        return manualTarget(ManualBottomLeft, actual, screen);
    if (action == SnapActBottomRight)
        return manualTarget(ManualBottomRight, actual, screen);
    if (action == SnapActLeftThird)
        return manualTarget(ManualLeftThird, actual, screen);
    if (action == SnapActCenterThird)
        return manualTarget(ManualMiddleThird, actual, screen);
    if (action == SnapActRightThird)
        return manualTarget(ManualRightThird, actual, screen);
    if (action == SnapActLeftTwoThirds)
        return CGRectMake(screen.origin.x, screen.origin.y, floor(screen.size.width * 2 / 3), screen.size.height);
    if (action == SnapActRightTwoThirds) {
        double start = floor(screen.size.width / 3);
        return CGRectMake(screen.origin.x + start, screen.origin.y, screen.size.width - start, screen.size.height);
    }
    if (action == SnapActMaximize)
        return screen;
    if (action == SnapActCenter)
        return CGRectIsEmpty(actual)
                   ? snapActionFrame(SnapActCustom, actual, screen, snapActionRatio(SnapActCenter, CGRectZero))
                   : manualTarget(ManualCenter, actual, screen);
    CGRect r = snapActionRatio(SnapActCustom, custom);
    double w = fmin(screen.size.width, fmax(1, round(screen.size.width * r.size.width)));
    double h = fmin(screen.size.height, fmax(1, round(screen.size.height * r.size.height)));
    return CGRectMake(screen.origin.x + fmin(screen.size.width - w, fmax(0, round(screen.size.width * r.origin.x))),
                      screen.origin.y + fmin(screen.size.height - h, fmax(0, round(screen.size.height * r.origin.y))),
                      w, h);
}

SnapZone snapZoneAt(CGPoint point, CGRect screen, int distance) {
    if (!CGRectContainsPoint(screen, point))
        return SnapZoneCount;
    double edge = distance > 0 ? distance : 12;
    double corner = fmax(48., edge * 4.);
    double x = point.x - screen.origin.x, y = point.y - screen.origin.y;
    double right = screen.size.width - x, bottom = screen.size.height - y;
    if (fmin(x, right) >= edge && fmin(y, bottom) >= edge)
        return SnapZoneCount;
    if (x < corner && y < corner)
        return SnapTopLeft;
    if (right < corner && y < corner)
        return SnapTopRight;
    if (x < corner && bottom < corner)
        return SnapBottomLeft;
    if (right < corner && bottom < corner)
        return SnapBottomRight;
    if (x < edge)
        return SnapLeft;
    if (right < edge)
        return SnapRight;
    return y < edge ? SnapTop : SnapBottom;
}

// Unmanaged windows have no observer or retained AX object. Match the last
// frame only within the same process lifetime and WindowServer identity.
typedef struct {
    pid_t pid;
    CGWindowID id;
    uint64_t started;
    CGRect previous, snapped;
} SnapRecord;
static SnapRecord snapRecords[WINDOWS];
static unsigned snapCount, snapNext;

static SnapRecord *findSnapRecord(pid_t pid, CGWindowID wid, uint64_t started) {
    for (unsigned k = 0; k < snapCount; k++)
        if (snapRecords[k].pid == pid && snapRecords[k].id == wid)
            return started && snapRecords[k].started == started ? &snapRecords[k] : NULL;
    return NULL;
}

static CGRect displayTarget(CGRect actual, CGRect from, CGRect to) {
    double x = (actual.origin.x - from.origin.x) / from.size.width;
    double y = (actual.origin.y - from.origin.y) / from.size.height;
    actual.size.width = fmin(actual.size.width, to.size.width);
    actual.size.height = fmin(actual.size.height, to.size.height);
    actual.origin.x = to.origin.x + fmax(0, fmin(round(x * to.size.width), to.size.width - actual.size.width));
    actual.origin.y = to.origin.y + fmax(0, fmin(round(y * to.size.height), to.size.height - actual.size.height));
    return actual;
}

static bool applyManualTarget(Window *w, CGRect target, CGRect actual, CGRect before, bool isRestore, CGRect *applied) {
    if (CGRectIsEmpty(target) || CGRectEqualToRect(target, actual))
        return false;
    if (!isRestore)
        w->manualPrevious = CGRectIsEmpty(before) ? actual : before;
    w->last = actual;
    if (!writeFrame(w, target, false))
        return false;
    if (isRestore)
        w->manualPrevious = CGRectZero;
    if (w->floating)
        w->floatingFrame = target;
    if (applied)
        *applied = target;
    return true;
}

static bool positionManually(Window *w, ManualAction action, CGRect actual, CGRect display, CGRect before,
                             CGRect *applied, CGRect *usedDisplay) {
    CGRect list[SPACES];
    int count = screens(list);
    int best = displayForFrame(CGRectIsEmpty(display) ? actual : display, list, count);
    if (best < 0)
        return false;
    CGRect screen = list[best], target;
    if (usedDisplay)
        *usedDisplay = screen;
    if (w->clampedHeight == screen.size.height && w->clampedY == screen.origin.y)
        screen.size.height--;
    if (action == ManualRestore) {
        target = w->manualPrevious;
        if (CGRectIsEmpty(target))
            return false;
        if (displayForFrame(target, list, count) < 0)
            target = manualTarget(ManualCenter, target, screen);
    } else if (action == ManualPreviousDisplay || action == ManualNextDisplay) {
        if (count < 2)
            return false;
        int next = (best + (action == ManualNextDisplay ? 1 : count - 1)) % count;
        if (usedDisplay)
            *usedDisplay = list[next];
        target = displayTarget(actual, screen, list[next]);
    } else
        target = manualTarget(action, actual, screen);
    return applyManualTarget(w, target, actual, before, action == ManualRestore, applied);
}

static SnapAction manualToSnapAction(ManualAction action) {
    switch (action) {
    case ManualLeft:
        return SnapActLeftHalf;
    case ManualRight:
        return SnapActRightHalf;
    case ManualTop:
        return SnapActTopHalf;
    case ManualBottom:
        return SnapActBottomHalf;
    case ManualTopLeft:
        return SnapActTopLeft;
    case ManualTopRight:
        return SnapActTopRight;
    case ManualBottomLeft:
        return SnapActBottomLeft;
    case ManualBottomRight:
        return SnapActBottomRight;
    case ManualLeftThird:
        return SnapActLeftThird;
    case ManualMiddleThird:
        return SnapActCenterThird;
    case ManualRightThird:
        return SnapActRightThird;
    default:
        return SnapActNone;
    }
}

static bool snapWindowCore(AXUIElementRef ax, ManualAction action, CGRect explicitTarget, CGRect display, CGRect before,
                           SnapAction assistAction, bool allowMinimized) {
    if (!ax || (CGRectIsEmpty(explicitTarget) && (unsigned)action >= ManualCount))
        return false;
    Window local = {.ax = ax};
    int i = find(ax, 0);
    Window *w = i < 0 ? &local : &wins[i];
    CGRect actual;
    SnapRecord *record = NULL;
    uint64_t started = 0;
    if (i >= 0) {
        if (w->desktop != activeDesktop || w->ws != current || w->hidden || (w->minimized && !allowMinimized) ||
            w->full)
            return false;
        CFTypeRef full = NULL;
        AXError error = AXUIElementCopyAttributeValue(ax, CFSTR("AXFullScreen"), &full);
        bool skip = unavailable(error) || (full && CFEqual(full, kCFBooleanTrue));
        if (full)
            CFRelease(full);
        if (skip || !frame(ax, &actual))
            return false;
    } else {
        if (!discover(ax, &actual, &w->minimized) || (w->minimized && !allowMinimized) ||
            AXUIElementGetPid(ax, &w->pid) || w->pid == getpid() || _AXUIElementGetWindow(ax, &w->id) || !w->id)
            return false;
        started = processStart(w->pid);
        for (unsigned k = 0; k < snapCount; k++)
            if (snapRecords[k].pid == w->pid && snapRecords[k].id == w->id) {
                record = &snapRecords[k];
                if (started && record->started == started)
                    w->manualPrevious = record->previous;
                break;
            }
    }
    if (!CGRectIsEmpty(before) && (!CGSizeEqualToSize(before.size, actual.size) ||
                                   hypot(actual.origin.x - before.origin.x, actual.origin.y - before.origin.y) < 3))
        return false;
    if (i < 0)
        w->application = AXUIElementCreateApplication(w->pid);
    CGRect applied = CGRectZero, usedDisplay = display;
    bool placed = CGRectIsEmpty(explicitTarget)
                      ? positionManually(w, action, actual, display, before, &applied, &usedDisplay)
                      : applyManualTarget(w, explicitTarget, actual, before, false, &applied);
    if (placed && !CGRectIsEmpty(explicitTarget) && !CGRectIsEmpty(usedDisplay) &&
        !CGSizeEqualToSize(actual.size, applied.size) &&
        (applied.origin.x > usedDisplay.origin.x || applied.origin.y > usedDisplay.origin.y)) {
        CGRect after;
        if (frame(ax, &after) && (after.size.width > applied.size.width || after.size.height > applied.size.height)) {
            CGPoint pt = applied.origin;
            pt.x = fmax(usedDisplay.origin.x, fmin(pt.x, CGRectGetMaxX(usedDisplay) - after.size.width));
            pt.y = fmax(usedDisplay.origin.y, fmin(pt.y, CGRectGetMaxY(usedDisplay) - after.size.height));
            if (!CGPointEqualToPoint(pt, after.origin))
                position(w, pt);
        }
    }
    if (i < 0) {
        if (w->application)
            CFRelease(w->application);
        if (started && (placed || !CGRectIsEmpty(w->manualPrevious))) {
            if (!record)
                record = &snapRecords[snapCount < WINDOWS ? snapCount++ : snapNext++ % WINDOWS];
            CGRect snappedFrame = placed && action != ManualRestore ? applied : CGRectZero;
            *record = (SnapRecord){w->pid, w->id, started, w->manualPrevious, snappedFrame};
        }
    } else if (placed) {
        // Keep the original tree slot so snapping cannot redistribute its siblings.
        w->snapped = !manualPlacement() && !w->floating;
        w->checkFrame = false;
        refreshFocusBorder();
    }
    if (placed && assistAction != SnapActNone && snapAssistNotify && !CGRectIsEmpty(usedDisplay))
        snapAssistNotify((SnapEvent){w->id, applied, usedDisplay, assistAction});
    return placed;
}

static bool snapWindow(AXUIElementRef ax, ManualAction action, CGRect display, CGRect before) {
    return snapWindowCore(ax, action, CGRectZero, display, before, manualToSnapAction(action), false);
}

bool snapWindowToRect(AXUIElementRef ax, CGRect target, CGRect display) {
    if (CGRectIsEmpty(target))
        return false;
    return snapWindowCore(ax, ManualCount, target, display, CGRectZero, SnapActNone, true);
}

bool manualTile(ManualAction action) {
    AXUIElementRef ax = copyFocusedWindow();
    if (!ax)
        return false;
    bool placed = snapWindow(ax, action, CGRectZero, CGRectZero);
    CFRelease(ax);
    return placed;
}

static struct {
    bool armed, canUnsnap, previewing;
    AXUIElementRef ax;
    CGRect frame, restore, target, display;
    CGPoint start;
    SnapZone zone;
    pid_t pid;
    CGWindowID wid;
    uint64_t started;
    CGRect screens[SPACES];
    int screenCount;
} snapDrag = {.zone = SnapZoneCount};

static void clearSnapPreview(void) {
    if (!snapDrag.previewing)
        return;
    snapDrag.previewing = false;
    snapDrag.zone = SnapZoneCount;
    snapDrag.target = CGRectZero;
    updateTileOverlay(CGRectZero, true);
    if (snapFeedback)
        snapFeedback(false, false);
}

void cancelSnapDrag(void) {
    clearSnapPreview();
    if (snapDrag.ax)
        CFRelease(snapDrag.ax);
    snapDrag.ax = NULL;
    snapDrag.armed = false;
    snapDrag.canUnsnap = false;
    snapDrag.zone = SnapZoneCount;
}

void resetSnapping(void) {
    cancelSnapDrag();
    snapNext = snapCount = 0;
    for (int i = 0; i < n; i++) {
        wins[i].snapped = false;
        wins[i].manualPrevious = CGRectZero;
    }
}

static CGRect visibleAreaForDisplay(CGRect display) {
    int idx = displayForFrame(display, snapDrag.screens, snapDrag.screenCount);
    return idx >= 0 ? snapDrag.screens[idx] : display;
}

static void unsnapDraggedWindow(CGPoint point) {
    snapDrag.canUnsnap = false;
    CGRect actual;
    if (!snapDrag.ax || !frame(snapDrag.ax, &actual))
        return;
    Window local = {.ax = snapDrag.ax, .pid = snapDrag.pid, .last = actual};
    local.application = AXUIElementCreateApplication(local.pid);
    CGSize targetSize = snapDrag.restore.size;
    double frac = fmin(.85, fmax(.15, (point.x - actual.origin.x) / fmax(1., actual.size.width)));
    CGRect next =
        CGRectMake(round(point.x - frac * targetSize.width), actual.origin.y, targetSize.width, targetSize.height);
    if (writeFrame(&local, next, false)) {
        snapDrag.frame.size = next.size;
        SnapRecord *rec = findSnapRecord(snapDrag.pid, snapDrag.wid, snapDrag.started);
        if (rec) {
            rec->previous = CGRectZero;
            rec->snapped = CGRectZero;
        }
    }
    if (local.application)
        CFRelease(local.application);
}

StashDragHandler stashDrag;
bool readWindowFrame(AXUIElementRef ax, CGRect *out) { return frame(ax, out); }

static AXUIElementRef copySnapHit(CGPoint point) {
    AXUIElementRef ax = NULL;
    AXUIElementRef sys = AXUIElementCreateSystemWide(), hit = NULL;
    AXUIElementCopyElementAtPosition(sys, point.x, point.y, &hit);
    CFRelease(sys);
    if (!hit)
        return NULL;
    ax = readAttr(hit, kAXWindowAttribute);
    if (!ax && eq(hit, kAXRoleAttribute, kAXWindowRole))
        ax = CFRetain(hit);
    CFRelease(hit);

    return ax;
}

AXUIElementRef copyThrowWindow(CGPoint point, CGRect *actual, CGRect *previous, pid_t *pid) {
    AXUIElementRef ax = copySnapHit(point);
    if (!ax)
        return NULL;
    CGWindowID wid;
    bool minimized;
    if (AXUIElementGetPid(ax, pid) || *pid == getpid() || _AXUIElementGetWindow(ax, &wid) || !wid ||
        !discover(ax, actual, &minimized) || minimized || !CGRectContainsPoint(*actual, point)) {
        CFRelease(ax);
        return NULL;
    }
    SnapRecord *record = findSnapRecord(*pid, wid, processStart(*pid));
    *previous = record ? record->previous : CGRectZero;
    return ax;
}

bool applyThrow(AXUIElementRef ax, CGRect target, bool restore, SnapAction assistAction, CGRect display) {
    if (CGRectIsEmpty(target))
        return false;
    return snapWindowCore(ax, restore ? ManualRestore : ManualCount, restore ? CGRectZero : target, display, CGRectZero,
                          restore ? SnapActNone : assistAction, false);
}

int throwDirection(CGPoint delta, double threshold, bool secondary) {
    double distance = hypot(delta.x, delta.y);
    if (distance < threshold)
        return -1;
    return ((int)lround(atan2(delta.y, delta.x) * 4 / M_PI) + 8) % 8 + (secondary && distance >= threshold * 5 ? 8 : 0);
}

bool snapPointerWithMods(CGEventType type, CGPoint point, unsigned mods) {
    if (!snapAreas.enabled && !stashDrag) {
        if (snapDrag.ax || snapDrag.armed)
            cancelSnapDrag();
        return false;
    }
    if (type == kCGEventLeftMouseDown) {
        cancelSnapDrag();
        snapDrag.armed = true;
        snapDrag.start = point;
        return false;
    }
    if (type == kCGEventLeftMouseDragged) {
        if (snapDrag.armed) {
            snapDrag.armed = false;
            // Resolve the dragged window once. Ordinary clicks never perform AX calls.
            snapDrag.ax = copySnapHit(point);
            if (!snapDrag.ax || !frame(snapDrag.ax, &snapDrag.frame) ||
                !CGRectContainsPoint(CGRectInset(snapDrag.frame, -6, -6), point) ||
                point.y - snapDrag.frame.origin.y > 52) {
                cancelSnapDrag();
                return false;
            }
            snapDrag.screenCount = screens(snapDrag.screens);
            snapDrag.pid = 0;
            snapDrag.wid = 0;
            snapDrag.started = 0;
            snapDrag.canUnsnap = false;
            if (!AXUIElementGetPid(snapDrag.ax, &snapDrag.pid) && snapDrag.pid != getpid() &&
                !_AXUIElementGetWindow(snapDrag.ax, &snapDrag.wid) && snapDrag.wid) {
                snapDrag.started = processStart(snapDrag.pid);
                SnapRecord *rec = findSnapRecord(snapDrag.pid, snapDrag.wid, snapDrag.started);
                if (rec && !CGRectIsEmpty(rec->previous) && !CGRectIsEmpty(rec->snapped) &&
                    fabs(snapDrag.frame.size.width - rec->snapped.size.width) <= 8 &&
                    fabs(snapDrag.frame.size.height - rec->snapped.size.height) <= 8) {
                    snapDrag.restore = rec->previous;
                    snapDrag.canUnsnap = true;
                }
            }
        }
        if (!snapDrag.ax)
            return false;
        CGRect edge = CGRectZero;
        if (stashDrag &&
            stashDrag(snapDrag.ax, snapDrag.frame, point, mods, false, &edge, snapDrag.screens, snapDrag.screenCount)) {
            if (CGRectIsEmpty(edge))
                clearSnapPreview();
            else if (!CGRectEqualToRect(edge, snapDrag.target)) {
                bool first = !snapDrag.previewing;
                snapDrag.previewing = true;
                snapDrag.zone = SnapZoneCount;
                snapDrag.target = edge;
                updateTileOverlay(edge, true);
                if (snapFeedback && first)
                    snapFeedback(true, false);
            }
            return true;
        }
        if (!snapAreas.enabled) {
            clearSnapPreview();
            return false;
        }
        if (snapDrag.canUnsnap && hypot(point.x - snapDrag.start.x, point.y - snapDrag.start.y) >= 18)
            unsnapDraggedWindow(point);
        if (snapAreas.modifier && (mods & snapAreas.modifier) != snapAreas.modifier) {
            clearSnapPreview();
            return false;
        }
        CGDirectDisplayID did;
        uint32_t count;
        SnapZone zone = SnapZoneCount;
        CGRect display = CGRectZero, area = CGRectZero;
        if (!CGGetDisplaysWithPoint(point, 1, &did, &count) && count) {
            display = CGDisplayBounds(did);
            zone = snapZoneAt(point, display, snapAreas.distance);
            if (zone < SnapZoneCount && snapAreas.actions[zone] == SnapActNone)
                zone = SnapZoneCount;
            if (zone < SnapZoneCount)
                area = visibleAreaForDisplay(display);
        }
        if (zone == SnapZoneCount) {
            clearSnapPreview();
            return false;
        }
        if (zone != snapDrag.zone || !CGRectEqualToRect(display, snapDrag.display)) {
            bool wasHidden = !snapDrag.previewing;
            SnapAction action = (SnapAction)snapAreas.actions[zone];
            snapDrag.zone = zone;
            snapDrag.display = display;
            snapDrag.target = snapActionFrame(action, snapDrag.frame, area, snapAreas.custom[zone]);
            snapDrag.previewing = !CGRectIsEmpty(snapDrag.target);
            if (snapDrag.previewing) {
                updateTileOverlay(snapDrag.target, true);
                if (snapFeedback)
                    snapFeedback(wasHidden, true);
            } else
                clearSnapPreview();
        }
        return false;
    }
    if (type == kCGEventLeftMouseUp) {
        bool placed = false;
        if (snapDrag.ax && stashDrag &&
            stashDrag(snapDrag.ax, snapDrag.frame, point, mods, true, NULL, snapDrag.screens, snapDrag.screenCount)) {
            cancelSnapDrag();
            return true;
        }
        if (snapAreas.enabled && snapDrag.ax &&
            (!snapAreas.modifier || (mods & snapAreas.modifier) == snapAreas.modifier)) {
            CGDirectDisplayID did;
            uint32_t count;
            if (!CGGetDisplaysWithPoint(point, 1, &did, &count) && count) {
                CGRect display = CGDisplayBounds(did);
                SnapZone zone = snapZoneAt(point, display, snapAreas.distance);
                if (zone < SnapZoneCount && snapAreas.actions[zone] != SnapActNone) {
                    CGRect area = visibleAreaForDisplay(display);
                    SnapAction act = (SnapAction)snapAreas.actions[zone];
                    CGRect target = snapActionFrame(act, snapDrag.frame, area, snapAreas.custom[zone]);
                    placed = snapWindowCore(snapDrag.ax, ManualCount, target, area, snapDrag.frame, act, false);
                }
            }
        }
        cancelSnapDrag();
        if (placed)
            cancelTileDrag();
        return placed;
    }
    return false;
}

bool snapPointer(CGEventType type, CGPoint point) { return snapPointerWithMods(type, point, 0); }
