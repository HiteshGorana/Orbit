#pragma once

// Keep a registration token across events. The window array can compact mid-drag.
static struct {
    bool active;
    CGPoint start;
    int desktop, ws;
    uint32_t token;
    CGRect original, preview;
} drag;

static void cancelTileDrag(void) {
    if (drag.active && drag.token)
        refreshFocusBorder();
    drag.active = false;
}
static bool draggable(Window *w) {
    if (w->desktop != activeDesktop || w->ws != current || w->hidden || w->minimized || !w->leaf || w->floating ||
        w->full || CGRectIsEmpty(w->last))
        return false;
    if (masterMode() || scrollMode())
        return true;
    for (Node *p = w->leaf->parent; p; p = p->parent)
        if (p->accordion)
            return false;
    return true;
}
static void noteTileMotion(Window *w) {
    if (!drag.active || drag.token || !draggable(w) || !CGRectContainsPoint(CGRectInset(w->last, -10, -10), drag.start))
        return;
    if (!w->token)
        w->token = ++nextToken;
    drag.token = w->token;
    drag.original = w->last;
    updateTileOverlay(CGRectZero, false);
}

typedef struct {
    Node *target;
    CGRect preview;
    bool swap, vertical, leading;
} TileDrop;

static TileDrop tileDrop(Window *source, CGPoint point) {
    for (int j = 0; j < n; j++) {
        Window *w = &wins[j];
        CGRect bounds = w->last;
        if (w == source || !draggable(w) || !CGRectContainsPoint(bounds, point))
            continue;
        double x = (point.x - bounds.origin.x) / bounds.size.width;
        double y = (point.y - bounds.origin.y) / bounds.size.height;
        double dx = fmin(x, 1 - x), dy = fmin(y, 1 - y);
        bool vertical = dy < dx, leading = (vertical ? y : x) < .5, swap = masterMode() || fmin(dx, dy) >= .22;
        double half = (vertical ? bounds.size.height : bounds.size.width) / 2;
        CGRect preview = swap ? bounds : layoutSlice(bounds, vertical, leading ? 0 : half, half);
        return (TileDrop){w->leaf, preview, swap, vertical, leading};
    }
    return (TileDrop){0};
}
static void dropTile(Node *source, TileDrop drop) {
    Node *target = drop.target;
    if (!target)
        return;
    if (drop.swap) {
        swapLeaves(source, target);
        return;
    }
    bool vertical = drop.vertical, leading = drop.leading;
    Node *parent = target->parent;
    if (parent->vertical != vertical) {
        parent = wrap(target, vertical);
        if (!parent)
            return;
    }
    detach(source);
    source->weight = target->weight;
    insertNode(parent, leading ? target : target->next, source);
}
static void commitTileDrag(Window *w, CGRect actual, CGPoint point) {
    CGRect old = w->last;
    endResize();
    LayoutState before = beginEdit();
    prepare(&spaces[current].root, selected());
    if (!CGSizeEqualToSize(old.size, actual.size)) {
        double left = actual.origin.x - old.origin.x, right = CGRectGetMaxX(actual) - CGRectGetMaxX(old);
        double top = actual.origin.y - old.origin.y, bottom = CGRectGetMaxY(actual) - CGRectGetMaxY(old);
        if (old.size.width != actual.size.width)
            resizeDivider(w->leaf, false, fabs(right) >= fabs(left), fabs(right) >= fabs(left) ? right : left);
        if (old.size.height != actual.size.height)
            resizeDivider(w->leaf, true, fabs(bottom) >= fabs(top), fabs(bottom) >= fabs(top) ? bottom : top);
    } else {
        dropTile(w->leaf, tileDrop(w, point));
    }
    // The app already moved. Even a cancelled drop must restore its tile.
    w->last = actual;
    layout();
    finishEdit(before, NULL, NULL);
}
void tilePointer(CGEventType type, CGPoint point) {
    if (type == kCGEventLeftMouseDragged) {
        if (!drag.active || !drag.token || manualPlacement() || checksSuspended || (!cfg.dragTiles && !scrollMode()))
            return;
        int i = windowForToken(drag.token);
        if (i < 0 || !draggable(&wins[i]))
            return;
        // A resize starts on the perimeter. Only preview title-bar drops.
        if (!CGRectContainsPoint(CGRectInset(drag.original, 5, 5), drag.start))
            return;
        if (scrollMode())
            return;
        CGRect preview = tileDrop(&wins[i], point).preview;
        if (!CGRectEqualToRect(preview, drag.preview)) {
            drag.preview = preview;
            updateTileOverlay(preview, true);
        }
        return;
    }
    bool active = drag.active;
    drag.active = false;
    if (active && drag.token)
        refreshFocusBorder();
    if ((!cfg.dragTiles && !scrollMode()) || manualPlacement() || checksSuspended)
        return;
    if (type == kCGEventLeftMouseDown) {
        drag.preview = CGRectZero;
        drag.active = true;
        drag.start = point;
        drag.desktop = activeDesktop;
        drag.ws = current;
        drag.token = 0;
        return;
    }
    if (!active || drag.desktop != activeDesktop || drag.ws != current)
        return;
    if (hypot(point.x - drag.start.x, point.y - drag.start.y) < 4)
        return;
    int i = drag.token ? windowForToken(drag.token) : selected();
    if (i < 0)
        return;
    Window *w = &wins[i];
    if (!draggable(w) || !CGRectContainsPoint(CGRectInset(w->last, -10, -10), drag.start) ||
        (drag.token && !CGRectEqualToRect(drag.original, w->last)))
        return;
    CGRect actual;
    if (!frame(w->ax, &actual) || CGRectEqualToRect(w->last, actual))
        return;
    // Text selections and file drags can coincide with a one-point AX correction.
    // Only a real frame change should become a layout edit.
    if (hypot(actual.origin.x - w->last.origin.x, actual.origin.y - w->last.origin.y) < 3 &&
        hypot(actual.size.width - w->last.size.width, actual.size.height - w->last.size.height) < 3)
        return;
    clearWorkspaceSnaps(current);
    if (scrollMode()) {
        if (actual.size.width != w->last.size.width)
            w->stripWidth = actual.size.width;
        else {
            TileDrop d = tileDrop(w, point);
            if (d.target)
                scrollSelect(w->token, wins[d.target->index].token);
        }
        w->last = actual;
        layout();
        return;
    }
    if (masterMode()) {
        TileDrop target = tileDrop(w, point);
        if (target.target && CGSizeEqualToSize(actual.size, w->last.size))
            masterSwap(w, &wins[target.target->index]);
        w->last = actual;
        layout();
        return;
    }
    commitTileDrag(w, actual, point);
}
