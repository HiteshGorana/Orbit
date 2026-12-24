#pragma once

// AppKit can adjust a frame asynchronously after a successful AX write.
// Reconcile only dirty windows, using the latest target even after a switch
// or a close. A constrained app gets one correction until it matches again.
static bool checkPending, redistributing, checksSuspended;
void suspendWindowChecks(bool suspended) {
    checksSuspended = suspended;
    if (suspended)
        cancelTileDrag();
}

static void checkLater(Window *w);
static void layout(void);

// Infer a floor only when the same dimension survives a successful correction.
// A smaller observed frame disproves a cached floor, even after a display change.
static bool learnMinimum(Window *w, CGSize size) {
    if (!w->leaf || w->full || w->floating || !isfinite(size.width) || !isfinite(size.height) || size.width < 1 ||
        size.height < 1 || size.width > INT32_MAX || size.height > INT32_MAX)
        return false;
    // Allow one discovery per axis in a chain of automatic layouts. A
    // provider that rounds every new target upward must eventually stop.
    if (w->revisions >= 2)
        return false;
    CGSize old = w->minimum;
    if (w->settled && ceil(size.width) < old.width)
        w->minimum.width = 0;
    else if (size.width > w->last.size.width && size.width == w->candidate.width)
        w->minimum.width = ceil(size.width);
    if (w->settled && ceil(size.height) < old.height)
        w->minimum.height = 0;
    else if (size.height > w->last.size.height && size.height == w->candidate.height)
        w->minimum.height = ceil(size.height);
    return !CGSizeEqualToSize(old, w->minimum);
}
static void verifyFrames(void) {
    bool changed = false;
    checkPending = false;
    if (manualPlacement() || checksSuspended)
        return;
    bool pressed = CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft);
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (!w->checkFrame)
            continue;
        w->checkFrame = false;
        if (w->desktop != activeDesktop || w->ws != current || w->hidden || w->minimized || (w->floating && !w->full) ||
            CGRectIsEmpty(w->last))
            continue;
        // A live drag can override our one correction and mimic a minimum size.
        // Keep the check queued even if the app sends no final resize event.
        if (pressed) {
            w->corrected = false;
            w->candidate = CGSizeZero;
            checkLater(w);
            continue;
        }
        CGRect actual;
        if (!frame(w->ax, &actual))
            continue;
        if (CGRectEqualToRect(actual, w->last)) {
            w->revisions = 0;
            w->settled = true;
            w->corrected = false;
            w->candidate = CGSizeZero;
            continue;
        }
        // Some AppKit windows stop one point short of the Dock. Confirm the same
        // height after a successful correction before reusing it on horizontal resizes.
        bool shortHeight = (!w->floating || w->full) && actual.size.height + 1 == w->last.size.height &&
                           actual.size.width == w->last.size.width &&
                           CGPointEqualToPoint(actual.origin, w->last.origin);
        if (w->corrected && CGSizeEqualToSize(w->candidate, CGSizeZero))
            continue;
        if (shortHeight && w->corrected && !CGSizeEqualToSize(w->candidate, actual.size)) {
            w->candidate = actual.size;
            checkLater(w);
            continue;
        }
        if (eq(w->ax, CFSTR("AXFullScreen"), kCFBooleanTrue) || eq(w->ax, kAXMinimizedAttribute, kCFBooleanTrue))
            continue;
        if (shortHeight && w->corrected && CGSizeEqualToSize(actual.size, w->candidate)) {
            w->clampedY = actual.origin.y;
            w->clampedHeight = w->last.size.height;
            w->last = actual;
            w->settled = true;
            w->candidate = CGSizeZero;
            w->corrected = false;
            continue;
        }
        if (learnMinimum(w, actual.size)) {
            w->revisions++;
            w->last = actual;
            w->settled = true;
            w->candidate = CGSizeZero;
            w->corrected = false;
            changed = true;
            continue;
        }
        if (w->corrected) {
            w->candidate = CGSizeZero;
            continue;
        }
        w->corrected = true;
        if (!CGPointEqualToPoint(actual.origin, w->last.origin))
            position(w, w->last.origin);
        if (!CGSizeEqualToSize(actual.size, w->last.size) && setSize(w, w->last.size))
            w->candidate = actual.size;
        checkLater(w); // Confirm the correction even if the app omits AX notifications.
    }
    if (changed) {
        redistributing = true;
        layout();
        redistributing = false;
        for (int i = 0; i < n; i++)
            if (wins[i].settled)
                wins[i].revisions = 0;
    }
}
static void checkLater(Window *w) {
    if (w->snapped || manualPlacement() || checksSuspended)
        return;
    if (w->desktop != activeDesktop || w->hidden || w->ws != current || w->minimized || (w->floating && !w->full))
        return;
    w->checkFrame = true;
    if (checkPending)
        return;
    checkPending = true;
    uint64_t generation = windowGeneration;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (generation != windowGeneration)
          return;
      verifyFrames();
    });
}
