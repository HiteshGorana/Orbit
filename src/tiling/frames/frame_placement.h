#pragma once

static bool frameVisibleOnDisplay(CGRect actual, CGRect screen) {
    CGRect visible = CGRectIntersection(actual, screen);
    return visible.size.width >= fmin(48, actual.size.width) && visible.size.height >= fmin(24, actual.size.height) &&
           actual.origin.y >= screen.origin.y - 1;
}
static bool frameVisibleOnDisplays(CGRect actual, const CGRect *list, int count) {
    for (int i = 0; i < count; i++)
        if (frameVisibleOnDisplay(actual, list[i]))
            return true;
    return false;
}
static CGRect clampFrameToDisplay(CGRect r, CGRect screen) {
    r.size.width = fmin(r.size.width, screen.size.width);
    r.size.height = fmin(r.size.height, screen.size.height);
    r.origin.x = fmax(screen.origin.x, fmin(r.origin.x, CGRectGetMaxX(screen) - r.size.width));
    r.origin.y = fmax(screen.origin.y, fmin(r.origin.y, CGRectGetMaxY(screen) - r.size.height));
    return r;
}

static bool writeFrame(Window *w, CGRect r, bool automatic) {
    if (automatic && !manualPlacement() && (!w->floating || w->full) && w->clampedHeight &&
        r.size.height == w->clampedHeight && r.origin.y == w->clampedY)
        r.size.height--;
    bool resize = !CGSizeEqualToSize(w->last.size, r.size);
    bool move = w->hidden || !CGPointEqualToPoint(r.origin, w->last.origin) || CGRectIsEmpty(w->last);
    if (!resize && !move)
        return true;
    w->touched = true;
    // At an edge AppKit can clamp growth to the space at the old
    // origin. Move inward first, but shrink before moving outward.
    CGPoint origin = w->hidden ? w->parked : w->last.origin;
    bool moveFirst = move && !CGRectIsEmpty(w->last) &&
                     ((r.origin.x < origin.x && r.size.width > w->last.size.width) ||
                      (r.origin.y < origin.y && r.size.height > w->last.size.height));
    bool sized = !resize || moveFirst || setSize(w, r.size);
    if (move && !position(w, r.origin)) {
        w->last = CGRectZero;
        return false;
    }
    if (moveFirst)
        sized = setSize(w, r.size);
    w->hidden = false;
    w->last = sized ? r : CGRectZero;
    if (!automatic)
        return sized;
    if (!redistributing)
        w->revisions = 0;
    w->settled = false;
    w->corrected = false;
    w->candidate = CGSizeZero;
    checkLater(w);
    return sized;
}
static bool place(Window *w, CGRect r) { return writeFrame(w, r, true); }
// Park off-screen Scroll strip tiles at the display's lower outside corner.
static void park(Window *w, CGPoint corner) {
    w->snapped = false;
    if (w->hidden && CGPointEqualToPoint(w->parked, corner))
        return;
    w->touched = true;
    if (position(w, corner)) {
        w->hidden = true;
        w->parked = corner;
    }
}
