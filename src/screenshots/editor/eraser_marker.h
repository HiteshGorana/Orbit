#pragma once

static CGRect eraserCircle(CGPoint p) {
    double r = eraserPrefs.size / 2.;
    return CGRectMake(p.x - r, p.y - r, 2 * r, 2 * r);
}
static Mark *eraserTarget(CGPathRef sweep) {
    Mark *target = NULL;
    CGRect area = CGPathGetBoundingBox(sweep);
    for (Mark *m = editor.drawing.first; m; m = m->next)
        if (touchesEraser(m->shape, sweep, area, eraserPrefs.stroke))
            target = m;
    return target;
}
static void hoverEraser(CGPoint p, bool visible) {
    Surface *screen = editor.active;
    Mark *old = editor.eraseTarget;
    if (editor.erasePreview)
        invalidate(screen, eraserCircle(editor.lastSample));
    editor.erasePreview = visible;
    editor.eraseTarget = NULL;
    if (visible) {
        editor.lastSample = p;
        CGPathRef sweep = eraserSweep(p, p, eraserPrefs.size / 2.);
        editor.eraseTarget = eraserTarget(sweep);
        CGPathRelease(sweep);
        invalidate(screen, eraserCircle(p));
    }
    if (old != editor.eraseTarget) {
        if (old)
            invalidate(screen, markBounds(old->shape));
        if (editor.eraseTarget)
            invalidate(screen, markBounds(editor.eraseTarget->shape));
    }
}
static void startSequence(int start) {
    editor.sequence++;
    editor.startNumber = start;
}
static void editNumber(Mark *mark) {
    id field = editor.startField;
    if (mark) {
        CGRect box = mark->shape.box;
        CGRect frame = CGRectMake(CGRectGetMidX(box) - 40, CGRectGetMidY(box) - 13, 80, 26);
        field = numberField(editor.active->view, moveBox(frame, CGPointZero, editor.active->bounds));
        editor.editingNumber = true;
    } else {
        editor.editingStart = true;
    }
    editor.field = GET(field, "retain");
    ONE(void, field, "setIntValue:", int, mark ? mark->shape.number : nextMarker());
    ONE(BOOL, editor.active->window, "makeFirstResponder:", id, field);
    ONE(void, field, "selectText:", id, NULL);
}
static void finishNumber(bool commit) {
    id field = editor.field;
    ONE(BOOL, editor.active->window, "makeFirstResponder:", id, NULL);
    const char *text = MSG(const char *, GET(field, "stringValue"), "UTF8String");
    int value = 0;
    // Accept positive values through 999999 and leave room for automatic increments.
    while (*text >= '0' && *text <= '9' && value < 100000)
        value = value * 10 + (*text++ - '0');
    if (commit && !*text && value > 0) {
        if (editor.editingStart) {
            if (value != nextMarker())
                startSequence(value);
        } else {
            Mark *mark = editor.drawing.selected;
            if (value != mark->shape.number) {
                revise(&editor.drawing, mark);
                mark->shape.overrideNumber = value;
                nextMarker();
            }
        }
    }
    if (editor.editingNumber)
        MSG(void, field, "removeFromSuperview");
    MSG(void, field, "release");
    editor.field = NULL;
    editor.editingStart = editor.editingNumber = false;
}
