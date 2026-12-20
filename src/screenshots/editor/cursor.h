#pragma once

static CGRect readoutRect(Surface *screen) {
    return cursorBox(screen->bounds, editor.pointer, editor.gesture == SelectArea);
}
static id captureCursor(void) {
    static id cursor;
    if (!cursor) {
        id image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"),
            CGSizeMake(CaptureCursorSize, CaptureCursorSize), NO, ^BOOL(CGRect bounds) {
              (void)bounds;
              paintCaptureCursor(MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext"));
              return YES;
            });
        double center = CaptureCursorSize / 2.;
        cursor = ((id (*)(id, SEL, id, CGPoint))objc_msgSend)(GET(CLS("NSCursor"), "alloc"),
                                                              sel_registerName("initWithImage:hotSpot:"), image,
                                                              CGPointMake(center, center));
    }
    return cursor;
}
static void aimAt(Surface *screen, CGPoint p) {
    if (screen)
        p = pointerOnGrid(p, screen->scale);
    if (editor.aim == screen && CGPointEqualToPoint(editor.pointer, p))
        return;
    Surface *prev = editor.aim;
    CGRect old = prev ? readoutRect(prev) : CGRectZero;
    bool changed = !!prev != !!screen;
    editor.aim = screen;
    editor.pointer = p;
    if (prev && prev != screen)
        invalidate(prev, old);
    if (screen)
        invalidate(screen, prev == screen ? CGRectUnion(old, readoutRect(screen)) : readoutRect(screen));
    if (changed) {
        for (size_t i = 0; i < editor.count; i++)
            ONE(void, editor.screens[i].window, "invalidateCursorRectsForView:", id, editor.screens[i].view);
        if (!screen || MSG(BOOL, GET(CLS("NSApplication"), "sharedApplication"), "isActive")) {
            id cursor = screen ? captureCursor() : GET(CLS("NSCursor"), "arrowCursor");
            MSG(void, cursor, "set");
        }
    }
}
static Surface *surfaceAtPoint(CGPoint point, CGPoint *local) {
    for (size_t i = 0; i < editor.count; i++) {
        Surface *screen = &editor.screens[i];
        if (localPointer(screen->frame, point, local))
            return screen;
    }
    // The top and right edges sit on the outer boundary of the half-open screen rect.
    for (size_t i = 0; i < editor.count; i++) {
        CGRect f = editor.screens[i].frame;
        if (point.x >= CGRectGetMinX(f) && point.x <= CGRectGetMaxX(f) && point.y >= CGRectGetMinY(f) &&
            point.y <= CGRectGetMaxY(f)) {
            *local = CGPointMake(point.x - f.origin.x, point.y - f.origin.y);
            return &editor.screens[i];
        }
    }
    return NULL;
}
static void aimAtGlobalPoint(CGPoint point) {
    CGPoint local;
    Surface *screen = surfaceAtPoint(point, &local);
    aimAt(screen, screen ? local : CGPointZero);
}
static void resetCaptureCursor(id view, SEL cmd) {
    (void)cmd;
    if (editor.aim)
        ((void (*)(id, SEL, CGRect, id))objc_msgSend)(view, sel_registerName("addCursorRect:cursor:"),
                                                      rect(view, "bounds"), captureCursor());
}
