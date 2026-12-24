#pragma once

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
// Park at the rightmost screen's lower outside corner. Keep the visible
// geometry separate so a returning tile goes directly to its final frame.
static void park(Window *w, CGPoint corner) {
    w->snapped = false;
    if (w->hidden && !w->repark && CGPointEqualToPoint(w->parked, corner))
        return;
    if (!w->hidden && (tilingPaused || spaces[w->ws].stripMode == LayoutManual || (w->floating && !w->full))) {
        CGRect actual;
        if (frame(w->ax, &actual)) {
            w->last = actual;
            if (w->floating && !w->full)
                w->floatingFrame = actual;
        }
    }
    w->touched = true;
    if (position(w, corner)) {
        w->repark = false;
        w->hidden = true;
        w->parked = corner;
    }
}
