#pragma once

bool snapshotFrame(AXUIElementRef ax, CGRect *actual, CGWindowID *wid, CFStringRef *title) {
    bool minimized = false;
    *title = NULL;
    return !_AXUIElementGetWindow(ax, wid) && *wid && discoverWindow(ax, actual, &minimized, title) && !minimized;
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

// Unmanaged windows have no observer or retained AX object. Match the last
// frame only within the same process lifetime and WindowServer identity.
typedef struct {
    pid_t pid;
    CGWindowID id;
    uint64_t started;
    CGRect previous;
} SnapRecord;
static SnapRecord snapRecords[WINDOWS];
static unsigned snapCount, snapNext;

static CGRect displayTarget(CGRect actual, CGRect from, CGRect to) {
    double x = (actual.origin.x - from.origin.x) / from.size.width;
    double y = (actual.origin.y - from.origin.y) / from.size.height;
    actual.size.width = fmin(actual.size.width, to.size.width);
    actual.size.height = fmin(actual.size.height, to.size.height);
    actual.origin.x = to.origin.x + fmax(0, fmin(round(x * to.size.width), to.size.width - actual.size.width));
    actual.origin.y = to.origin.y + fmax(0, fmin(round(y * to.size.height), to.size.height - actual.size.height));
    return actual;
}

static bool positionManually(Window *w, ManualAction action, CGRect actual, CGRect display, CGRect before) {
    CGRect list[SPACES];
    int count = screens(list);
    int best = displayForFrame(CGRectIsEmpty(display) ? actual : display, list, count);
    if (best < 0)
        return false;
    CGRect screen = list[best], target;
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
        target = displayTarget(actual, screen, list[next]);
    } else
        target = manualTarget(action, actual, screen);
    if (CGRectEqualToRect(target, actual))
        return false;
    if (action != ManualRestore)
        w->manualPrevious = CGRectIsEmpty(before) ? actual : before;
    w->last = actual;
    if (!writeFrame(w, target, false))
        return false;
    if (action == ManualRestore)
        w->manualPrevious = CGRectZero;
    if (w->floating)
        w->floatingFrame = target;
    return true;
}

static bool snapWindow(AXUIElementRef ax, ManualAction action, CGRect display, CGRect before) {
    if (!ax || (unsigned)action >= ManualCount)
        return false;
    Window local = {.ax = ax};
    int i = find(ax, 0);
    Window *w = i < 0 ? &local : &wins[i];
    CGRect actual;
    SnapRecord *record = NULL;
    uint64_t started = 0;
    if (i >= 0) {
        if (w->desktop != activeDesktop || w->ws != current || w->hidden || w->minimized || w->full)
            return false;
        CFTypeRef full = NULL;
        AXError error = AXUIElementCopyAttributeValue(ax, CFSTR("AXFullScreen"), &full);
        bool skip = unavailable(error) || (full && CFEqual(full, kCFBooleanTrue));
        if (full)
            CFRelease(full);
        if (skip || !frame(ax, &actual))
            return false;
    } else {
        if (!discover(ax, &actual, &w->minimized) || w->minimized || AXUIElementGetPid(ax, &w->pid) ||
            w->pid == getpid() || _AXUIElementGetWindow(ax, &w->id) || !w->id)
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
    bool placed = positionManually(w, action, actual, display, before);
    if (i < 0) {
        if (w->application)
            CFRelease(w->application);
        if (started && (placed || !CGRectIsEmpty(w->manualPrevious))) {
            if (!record)
                record = &snapRecords[snapCount < WINDOWS ? snapCount++ : snapNext++ % WINDOWS];
            *record = (SnapRecord){w->pid, w->id, started, w->manualPrevious};
        }
    } else if (placed) {
        // Keep the original tree slot so snapping cannot redistribute its siblings.
        w->snapped = !manualPlacement() && !w->floating;
        w->checkFrame = false;
        refreshFocusBorder();
    }
    return placed;
}

bool manualTile(ManualAction action) {
    AXUIElementRef ax = copyFocusedWindow();
    if (!ax)
        return false;
    bool placed = snapWindow(ax, action, CGRectZero, CGRectZero);
    CFRelease(ax);
    return placed;
}

static ManualAction snapEdge(CGPoint point, CGRect screen) {
    double x = point.x - screen.origin.x, y = point.y - screen.origin.y;
    double right = screen.size.width - x, bottom = screen.size.height - y;
    if (!CGRectContainsPoint(screen, point))
        return ManualCount;
    if (fmin(x, right) < 8 || fmin(y, bottom) < 8) {
        if (x < 48 && y < 48)
            return ManualTopLeft;
        if (right < 48 && y < 48)
            return ManualTopRight;
        if (x < 48 && bottom < 48)
            return ManualBottomLeft;
        if (right < 48 && bottom < 48)
            return ManualBottomRight;
        if (x < 8 || right < 8)
            return x < 8 ? ManualLeft : ManualRight;
        return y < 8 ? ManualMaximize : ManualBottom;
    }
    return ManualCount;
}

static struct {
    bool armed;
    AXUIElementRef ax;
    CGRect frame;
} snapDrag;
void cancelSnapDrag(void) {
    if (snapDrag.ax)
        CFRelease(snapDrag.ax);
    snapDrag.ax = NULL;
    snapDrag.armed = false;
}
void resetSnapping(void) {
    cancelSnapDrag();
    snapNext = snapCount = 0;
    for (int i = 0; i < n; i++) {
        wins[i].snapped = false;
        wins[i].manualPrevious = CGRectZero;
    }
}

bool snapPointer(CGEventType type, CGPoint point) {
    if (type == kCGEventLeftMouseDown) {
        cancelSnapDrag();
        snapDrag.armed = true;
    } else if (type == kCGEventLeftMouseDragged && snapDrag.armed) {
        snapDrag.armed = false;
        // Resolve the dragged window once. Ordinary clicks never perform AX calls.
        AXUIElementRef sys = AXUIElementCreateSystemWide(), hit = NULL;
        AXUIElementCopyElementAtPosition(sys, point.x, point.y, &hit);
        CFRelease(sys);
        if (!hit)
            return false;
        snapDrag.ax = readAttr(hit, kAXWindowAttribute);
        if (!snapDrag.ax && eq(hit, kAXRoleAttribute, kAXWindowRole))
            snapDrag.ax = CFRetain(hit);
        CFRelease(hit);
        if (!snapDrag.ax || !frame(snapDrag.ax, &snapDrag.frame) ||
            !CGRectContainsPoint(CGRectInset(snapDrag.frame, -6, -6), point) || point.y - snapDrag.frame.origin.y > 52)
            cancelSnapDrag();
    } else if (type == kCGEventLeftMouseUp) {
        bool placed = false;
        CGDirectDisplayID id;
        uint32_t count;
        if (snapDrag.ax && !CGGetDisplaysWithPoint(point, 1, &id, &count) && count) {
            CGRect screen = CGDisplayBounds(id);
            ManualAction action = snapEdge(point, screen);
            if (action != ManualCount)
                placed = snapWindow(snapDrag.ax, action, screen, snapDrag.frame);
        }
        cancelSnapDrag();
        if (placed)
            cancelTileDrag();
        return placed;
    }
    return false;
}
