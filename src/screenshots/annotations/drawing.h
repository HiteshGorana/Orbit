#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <stdbool.h>
#include <stdint.h>
#include "screenshots/capture_tools.h"
#include <stdlib.h>

// Geometry is in display-local AppKit points (bottom left origin).
typedef struct {
    int color, width, opacity;
} InkStyle;

enum PencilMode { Freehand, Brush, DashedPen, DottedPen, MeasurePixels, PencilCount };
enum ArrowStyle { FilledArrow, OpenArrow, DoubleArrow, DashedArrow, CurvedArrow, ElbowArrow, ArrowCount };
enum PrivacyMode { Mosaic, Blur, Redact };
typedef struct {
    enum PrivacyMode mode;
    int strength;
} Privacy;
enum MarkerStyle { SolidCircle, Ring, SolidSquare, PlainNumber };
enum FillStyle { FillNone, FillSolid, FillTranslucent, FillHatched, FillCount };
typedef struct {
    enum Tool tool;
    InkStyle style;
    Privacy privacy;
    int number, sequenceStart, overrideNumber;
    unsigned sequence;
    enum MarkerStyle markerStyle;
    enum FillStyle fill;
    enum ArrowStyle arrowStyle;
    enum PencilMode pencilMode;
    double bend;
    CGRect box;
    CGMutablePathRef path;
    CGPathRef erased;
    CFStringRef text;
    double angle, textSize;
    int textFormat;
    bool left, down, locked, circular, sketch;
    unsigned char zoom, dim;
    uint32_t seed;
} Shape;

typedef struct {
    CGPathRef path, secondary, fill, source;
    enum Tool tool;
    CGSize size;
    double bend, width;
    int arrowStyle, markerStyle, pencilMode, fillStyle;
    bool left, down;
    uint32_t seed;
} SketchCache;

typedef struct Mark {
    Shape shape;
    SketchCache sketchCache;
    struct Mark *next, *createdNext;
} Mark;

// Store only the changed object per gesture. Swapping the previous value
// with the live one implements both directions and preserves stacking order.
typedef struct Change {
    Mark *mark;
    Shape other;
    struct Change *next, *group;
    Mark *previous;
    bool reordered;
} Change;
typedef struct {
    Mark *first, *last, *selected, *oldest, *newest;
    Change *undo, *redo;
} Drawing;

static void releaseSketchCache(SketchCache *cache) {
    CGPathRelease(cache->path);
    CGPathRelease(cache->secondary);
    CGPathRelease(cache->fill);
    *cache = (SketchCache){0};
}
static void releaseShape(Shape shape) {
    CGPathRelease(shape.path);
    CGPathRelease(shape.erased);
    if (shape.text)
        CFRelease(shape.text);
}
static void discardChanges(Change **stack) {
    while (*stack) {
        Change *entry = *stack;
        *stack = entry->next;
        releaseShape(entry->other);
        free(entry);
    }
}
static void clearDrawing(Drawing *drawing) {
    discardChanges(&drawing->undo);
    discardChanges(&drawing->redo);
    while (drawing->first) {
        Mark *mark = drawing->first;
        drawing->first = mark->next;
        releaseSketchCache(&mark->sketchCache);
        releaseShape(mark->shape);
        free(mark);
    }
    *drawing = (Drawing){0};
}
static void revise(Drawing *drawing, Mark *mark) {
    discardChanges(&drawing->redo);
    Change *entry = calloc(1, sizeof *entry);
    *entry = (Change){.mark = mark, .other = mark->shape, .next = drawing->undo};
    CGPathRetain(entry->other.path);
    CGPathRetain(entry->other.erased);
    if (entry->other.text)
        CFRetain(entry->other.text);
    drawing->undo = entry;
}
static Mark *addMark(Drawing *drawing, Shape shape) {
    Mark *mark = calloc(1, sizeof *mark);
    // Marker sequences follow creation order independently of layer changes.
    if (drawing->newest)
        drawing->newest->createdNext = mark;
    else
        drawing->oldest = mark;
    drawing->newest = mark;
    if (drawing->last)
        drawing->last->next = mark;
    else
        drawing->first = mark;
    drawing->last = mark;
    revise(drawing, mark);
    mark->shape = shape;
    return mark;
}
enum LayerMove { ToFront, ForwardOne, BackwardOne, ToBack, LayerCount };
// Deleted marks remain in the list for undo. Skip them when stepping one layer.
static Mark *placeAfter(Drawing *d, Mark *mark, Mark *after) {
    Mark *previous = NULL;
    for (Mark *m = d->first; m != mark; m = m->next)
        previous = m;
    if (d->last == mark)
        d->last = previous;
    if (previous)
        previous->next = mark->next;
    else
        d->first = mark->next;
    Mark **slot = after ? &after->next : &d->first;
    mark->next = *slot;
    *slot = mark;
    if (!mark->next)
        d->last = mark;
    return previous;
}
static void reorder(Drawing *d, enum LayerMove move) {
    Mark *mark = d->selected, *after = NULL;
    if (move == ForwardOne || move == ToFront) {
        for (Mark *m = mark->next; m; m = m->next) {
            if (!m->shape.tool)
                continue;
            after = m;
            if (move == ForwardOne)
                break;
        }
        if (!after)
            return;
    } else {
        Mark *previous = NULL;
        for (Mark *m = d->first; m != mark; m = m->next) {
            if (!m->shape.tool)
                continue;
            after = previous;
            previous = m;
        }
        if (!previous)
            return;
        if (move == ToBack)
            after = NULL;
    }
    revise(d, mark);
    d->undo->reordered = true;
    d->undo->previous = placeAfter(d, mark, after);
}
// A change without a mark swaps the selection bounds instead.
static void recordCrop(Drawing *drawing, CGRect before, CGRect after) {
    if (CGRectEqualToRect(before, after))
        return;
    Change *entry = calloc(1, sizeof *entry);
    *entry = (Change){.other.box = before, .next = drawing->undo};
    discardChanges(&drawing->redo);
    drawing->undo = entry;
}
static void drawingHistory(Drawing *drawing, bool redo, CGRect *crop) {
    Change **from = redo ? &drawing->redo : &drawing->undo;
    Change **to = redo ? &drawing->undo : &drawing->redo;
    Change *entry = *from;
    if (!entry)
        return;
    Change *group = entry->group;
    do {
        *from = entry->next;
        entry->next = *to;
        *to = entry;
        if (!entry->mark) {
            CGRect current = *crop;
            *crop = entry->other.box;
            entry->other.box = current;
            break;
        }
        if (entry->reordered)
            entry->previous = placeAfter(drawing, entry->mark, entry->previous);
        Shape current = entry->mark->shape;
        entry->mark->shape = entry->other;
        entry->other = current;
        entry = *from;
    } while (group && entry && entry->group == group);
    drawing->selected = NULL;
}
// Snapshot each touched mark once per gesture. Group members move between
// the two history stacks together, even when a sweep revisits a stroke.
static void saveErasedMark(Drawing *d, Mark *mark, Change **group) {
    if (*group)
        for (Change *c = d->undo; c && c->group == *group; c = c->next)
            if (c->mark == mark)
                return;
    revise(d, mark);
    if (!*group)
        *group = d->undo;
    d->undo->group = *group;
}
