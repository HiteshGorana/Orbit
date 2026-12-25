#pragma once
CGPoint parkingCorner(const CGRect *list, int count) {
    CGRect edge = list[0];
    for (int k = 1; k < count; k++)
        if (CGRectGetMaxX(list[k]) > CGRectGetMaxX(edge))
            edge = list[k];
    return CGPointMake(CGRectGetMaxX(edge) - 1, CGRectGetMaxY(edge) - 1);
}

static void resizeTile(Window *w, const char *cmd) {
    char dim[64];
    int delta;
    if (!w->full && w->leaf && sscanf(cmd + 7, "%63s %d", dim, &delta) == 2) {
        LayoutState before = beginEdit();
        resizeNode(w->leaf, dim, delta);
        finishEdit(before, cmd, w);
    }
}
// A parked manual window can outlive the display that held its visible frame.
static CGRect reachableFrame(CGRect saved, CGRect fallback) {
    for (int i = 0; i < displayCount; i++)
        if (CGRectIntersectsRect(saved, displays[i]))
            return saved;
    saved.origin = fallback.origin;
    return saved;
}

static void placeTile(int index, CGRect frame, CGRect area, CGRect screen, bool constrained) {
    Window *w = &wins[index];
    if (w->snapped && !w->hidden)
        return;
    if (constrained) {
        frame.size.width = fmax(frame.size.width, w->minimum.width);
        frame.size.height = fmax(frame.size.height, w->minimum.height);
    }
    place(w, w->full ? (w->noGaps ? screen : area) : frame);
}

static void layoutWithResizes(const char **remaining, int count) {
    bool manual = manualPlacement();
    displayCount = screens(displays);
    if (displayCount != 1 || !scrollMode())
        stripStop();
    if (!displayCount)
        return;
    Workspace *s = &spaces[current];
    if (s->screen >= displayCount)
        s->screen = 0;
    CGRect screen = displays[s->screen], area = screen;
    if (!s->initialized) {
        s->initialized = true;
        s->root.index = -1;
        s->root.vertical = cfg.automatic ? screen.size.height > screen.size.width : cfg.vertical;
        s->root.accordion = cfg.accordion;
    }
    area.origin.x += cfg.left;
    area.origin.y += cfg.top;
    area.size.width = fmax(1, area.size.width - cfg.left - cfg.right);
    area.size.height = fmax(1, area.size.height - cfg.top - cfg.bottom);
    CGPoint corner = parkingCorner(displays, displayCount);
    int focused = selected();
    AttachBatch batch = {0};
    bool constrained = false;
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (w->desktop != activeDesktop || w->minimized || w->ws != current)
            continue;
        if (manual) {
            // Switching workspaces still parks windows. Restore their manual frames on return.
            if (s->stripMode == LayoutManual && !CGRectIsEmpty(w->manualFrame)) {
                if (place(w, reachableFrame(w->manualFrame, screen)))
                    w->manualFrame = CGRectZero;
            } else if (w->hidden) {
                CGRect saved = CGRectIsEmpty(w->last) ? w->original : w->last;
                place(w, reachableFrame(saved, screen));
            }
            continue;
        }
        if (w->full && i != focused) {
            w->full = false;
            if (w->floating)
                place(w, reachableFrame(w->floatingFrame, screen));
        }
        if (w->floating) {
            if (w->full)
                place(w, w->noGaps ? screen : area);
            else if (w->hidden)
                place(w, reachableFrame(w->floatingFrame, screen));
        } else {
            if (!w->leaf)
                attach(i, &batch);
            constrained |= w->minimum.width > 0 || w->minimum.height > 0;
        }
    }
    if (masterMode()) {
        masterLayout(area, focused, ^(int index, CGRect frame) {
          placeTile(index, frame, area, screen, constrained);
        });
    } else if (!manual) {
        normalize(&s->root, cfg.flatten);
        prepare(&s->root, focused);
        if (scrollMode())
            stripLayout(area, focused);
        else {
            if (constrained) {
                CGSize m = measureMinimum(&s->root);
                if (m.width > area.size.width) {
                    area.size.width = fmin(screen.size.width, m.width);
                    area.origin.x = fmin(area.origin.x, CGRectGetMaxX(screen) - area.size.width);
                }
                if (m.height > area.size.height) {
                    area.size.height = fmin(screen.size.height, m.height);
                    area.origin.y = fmin(area.origin.y, CGRectGetMaxY(screen) - area.size.height);
                }
            }
            // Each resize depends on rounded spans and minimum sizes from the
            // preceding one. Recompute those spans without writing intermediate frames.
            for (int j = 0; j < count && focused >= 0; j++) {
                layoutTiles(&s->root, area, &cfg, constrained, NULL);
                resizeTile(&wins[focused], remaining[j]);
            }
            layoutTiles(&s->root, area, &cfg, constrained, ^(int index, CGRect frame) {
              placeTile(index, frame, area, screen, constrained);
            });
        }
    }
    // Park outgoing windows after placing incoming ones so switches do not flash empty desktop.
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (w->desktop == activeDesktop && !w->minimized && w->ws != current)
            park(w, corner);
    }
    refreshFocusBorder();
}
static void layout(void) { layoutWithResizes(NULL, 0); }
void setTilingPaused(bool paused) {
    if (tilingPaused == paused)
        return;
    cancelTileDrag();
    tilingPaused = paused;
    if (paused)
        stripStop();
    endResize();
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (desktops[w->desktop].workspaces[w->ws].stripMode == LayoutManual)
            continue;
        w->checkFrame = false;
        w->snapped = false;
        w->manualPrevious = CGRectZero;
        // A parked window still needs its saved frame if we pause again before returning.
        if (!paused && !w->hidden && (!w->floating || w->full))
            w->last = CGRectZero;
    }
    if (!paused)
        layout();
}
void runResizes(const char **commands, int count) {
    if (manualPlacement())
        return;
    int i = selected();
    if (i < 0 || !count)
        return;
    wins[i].snapped = false;
    if (masterMode()) {
        if (!wins[i].floating && !wins[i].full) {
            for (int k = 0; k < count; k++)
                masterResize(commands[k]);
            layout();
        }
        return;
    }
    if (scrollMode() && !wins[i].floating) {
        for (int k = 0; k < count; k++)
            stripResize(&wins[i], commands[k]);
        layout();
        return;
    }
    if (spaces[current].initialized)
        prepare(&spaces[current].root, i);
    resizeTile(&wins[i], commands[0]);
    layoutWithResizes(commands + 1, count - 1);
    if (!displayCount)
        for (int j = 1; j < count; j++)
            resizeTile(&wins[i], commands[j]);
}
