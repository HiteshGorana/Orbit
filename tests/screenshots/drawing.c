#include "screenshots/annotations/drawing.h"
#include <assert.h>

static void checkLayers(void) {
    Drawing d = {0};
    CGRect crop = CGRectZero;
    drawingHistory(&d, false, &crop);
    Mark *a = addMark(&d, (Shape){.tool = Box});
    Mark *b = addMark(&d, (Shape){.tool = Oval});
    d.selected = a;
    reorder(&d, ToFront);
    assert(d.first == b && b->next == a && d.last == a && !a->next);
    drawingHistory(&d, false, &crop);
    assert(!d.selected && d.first == a && a->next == b && d.last == b && !b->next);
    drawingHistory(&d, true, &crop);
    assert(d.first == b && d.last == a);
    assert(d.oldest == a && a->createdNext == b && d.newest == b);
    clearDrawing(&d);
    assert(!d.first && !d.last && !d.undo && !d.redo && !d.oldest && !d.newest);
}

static void checkGesture(void) {
    Drawing d = {0};
    CGRect crop = CGRectZero;
    Mark *a = addMark(&d, (Shape){.tool = Pencil, .path = CGPathCreateMutable()});
    Mark *b = addMark(&d, (Shape){.tool = Line});
    Change *group = NULL;
    saveErasedMark(&d, a, &group);
    a->shape.erased = CGPathCreateWithRect(CGRectMake(1, 2, 3, 4), NULL);
    saveErasedMark(&d, b, &group);
    b->shape.tool = Grip;
    Change *top = d.undo;
    saveErasedMark(&d, a, &group);
    assert(d.undo == top);
    drawingHistory(&d, false, &crop);
    assert(!a->shape.erased && a->shape.path && b->shape.tool == Line);
    drawingHistory(&d, true, &crop);
    assert(a->shape.erased && !b->shape.tool && !d.redo);
    drawingHistory(&d, false, &crop);
    revise(&d, b);
    b->shape.style.width = 2;
    assert(!d.redo);
    clearDrawing(&d);
}

static void checkCropAndText(void) {
    Drawing d = {0};
    CGRect before = CGRectMake(0, 0, 100, 80), crop = CGRectInset(before, 5, 6);
    Mark *m = addMark(&d, (Shape){.tool = Text, .text = CFStringCreateCopy(NULL, CFSTR("Orbit"))});
    recordCrop(&d, before, crop);
    drawingHistory(&d, false, &crop);
    assert(CGRectEqualToRect(crop, before) && m->shape.tool == Text);
    recordCrop(&d, crop, crop);
    drawingHistory(&d, true, &crop);
    assert(CGRectEqualToRect(crop, CGRectInset(before, 5, 6)));
    drawingHistory(&d, false, &crop);
    drawingHistory(&d, false, &crop);
    assert(!m->shape.tool && !d.undo);
    drawingHistory(&d, true, &crop);
    assert(CFEqual(m->shape.text, CFSTR("Orbit")));
    recordCrop(&d, crop, CGRectInset(crop, 1, 1));
    assert(!d.redo);
    clearDrawing(&d);
}

int main(void) {
    checkLayers();
    checkGesture();
    checkCropAndText();
    return 0;
}
