#pragma once

static CGRect manualTarget(ManualAction action, CGRect r, CGRect screen) {
    double width = screen.size.width, height = screen.size.height;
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

static void applyManualTile(Window *w, ManualAction action) {
    CGRect actual;
    if (w->desktop != activeDesktop || w->ws != current || w->hidden || w->minimized || !frame(w->ax, &actual) ||
        CGRectIsEmpty(actual))
        return;
    CGRect list[SPACES];
    int count = screens(list), best = -1;
    double largest = 0;
    for (int i = 0; i < count; i++) {
        CGRect overlap = CGRectIntersection(actual, list[i]);
        double area = overlap.size.width * overlap.size.height;
        if (area > largest) {
            best = i;
            largest = area;
        }
    }
    if (best < 0)
        return;
    if (w->clampedHeight == list[best].size.height && w->clampedY == list[best].origin.y)
        list[best].size.height--;
    CGRect target = action == ManualRestore ? w->manualPrevious : manualTarget(action, actual, list[best]);
    if (CGRectIsEmpty(target) || CGRectEqualToRect(actual, target))
        return;
    // Dragging bypasses the tiled frame cache. Keep the pre-write frame even on a lost AX reply.
    if (action != ManualRestore)
        w->manualPrevious = actual;
    w->last = actual;
    if (place(w, target)) {
        if (w->floating && !w->full)
            w->floatingFrame = target;
        if (action == ManualRestore)
            w->manualPrevious = CGRectZero;
    }
}

void manualTile(ManualAction action) {
    if (!manualPlacement() || (unsigned)action >= ManualCount)
        return;
    // Focus notifications may still be queued. Never fall back to an unrelated window.
    int i = focusedIndex();
    if (i < 0)
        return;
    CFTypeRef full = NULL;
    AXError error = AXUIElementCopyAttributeValue(wins[i].ax, CFSTR("AXFullScreen"), &full);
    bool skip = unavailable(error) || (full && CFEqual(full, kCFBooleanTrue));
    if (full)
        CFRelease(full);
    if (!skip)
        applyManualTile(&wins[i], action);
}
