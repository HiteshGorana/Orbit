#pragma once
#include "screenshots/selection_geometry.h"
#include "screenshots/annotations/drawing.h"

static double strokeWidth(enum Tool tool, int width) {
    static const double pen[] = {1.5, 3, 6}, highlighter[] = {12, 20, 30};
    return tool == Highlight ? highlighter[width] : pen[width];
}
// Derive labels from surviving marks so a deletion stays one undo operation.
static int renumber(Drawing *drawing, unsigned sequence, int start) {
    int next = start;
    unsigned previous = 0;
    bool first = true;
    for (Mark *m = drawing->oldest; m; m = m->createdNext) {
        Shape *s = &m->shape;
        if (s->tool != Number)
            continue;
        if (first || s->sequence != previous)
            next = s->sequenceStart;
        first = false;
        previous = s->sequence;
        s->number = s->overrideNumber ? s->overrideNumber : next;
        next = s->number + 1;
    }
    return !first && previous == sequence ? next : start;
}
// Snap lines to 45 degrees and constrain rectangular tools to squares.
static CGPoint constrained(enum Tool tool, CGPoint a, CGPoint b, CGRect crop) {
    double x = b.x - a.x, y = b.y - a.y;
    if (tool == Arrow || tool == Line || tool == Pencil || tool == Highlight) {
        if (fabs(y) < fabs(x) * tan(M_PI / 8))
            return CGPointMake(b.x, a.y);
        if (fabs(x) < fabs(y) * tan(M_PI / 8))
            return CGPointMake(a.x, b.y);
    }
    double side = fmax(fabs(x), fabs(y));
    side = fmin(side, fabs((x < 0 ? CGRectGetMinX(crop) : CGRectGetMaxX(crop)) - a.x));
    side = fmin(side, fabs((y < 0 ? CGRectGetMinY(crop) : CGRectGetMaxY(crop)) - a.y));
    return CGPointMake(a.x + copysign(side, x), a.y + copysign(side, y));
}
static CGAffineTransform fitPath(Shape s) {
    CGRect source = CGPathGetPathBoundingBox(s.path);
    double x = source.size.width ? s.box.size.width / source.size.width : 1;
    double y = source.size.height ? s.box.size.height / source.size.height : 1;
    return CGAffineTransformMake(x, 0, 0, y, s.box.origin.x - x * source.origin.x,
                                 s.box.origin.y - y * source.origin.y);
}
#include "screenshots/annotations/arrow.h"
#include "screenshots/annotations/text_geometry.h"
static double markerRadius(CGRect box, double scale) {
    // Three physical pixels of clearance to the inner edge of a 1 pt stroke.
    return box.size.width / 2 + 3 / scale + .5;
}
static CGPoint markerHandle(CGRect box, double scale) {
    double offset = markerRadius(box, scale) / sqrt(2);
    return CGPointMake(CGRectGetMidX(box) + offset, CGRectGetMidY(box) - offset);
}
static CGPoint markerGrip(Shape s, double scale) {
    if (s.markerStyle < SolidSquare)
        return markerHandle(s.box, scale);
    double pad = 3 / scale + .5;
    return CGPointMake(CGRectGetMaxX(s.box) + pad, CGRectGetMinY(s.box) - pad);
}
static bool measuring(Shape s) { return s.tool == Pencil && s.pencilMode == MeasurePixels; }
static double penWidth(enum PencilMode mode, double width) { return mode == Brush ? width * 2.5 : width; }
// Only inspect a completed path when the user requests shape recognition.
// Normalize both axes so ellipses and wide rectangles use the same tolerances.
static enum Tool recognizeStroke(Shape s) {
    CGRect box = s.box;
    if (box.size.width < 12 || box.size.height < 12)
        return Pencil;
    __block CGPoint start = CGPointZero, last = CGPointZero;
    __block unsigned sectors = 0;
    __block double ovalError = 0, boxError = 0;
    CGPathApplyWithBlock(s.path, ^(const CGPathElement *element) {
      // Pencil emits a move, quadratic segments and a final line.
      CGPoint p = element->points[element->type == kCGPathElementAddQuadCurveToPoint ? 1 : 0];
      double x = 2 * (p.x - CGRectGetMidX(box)) / box.size.width;
      double y = 2 * (p.y - CGRectGetMidY(box)) / box.size.height;
      last = CGPointMake(x, y);
      if (element->type == kCGPathElementMoveToPoint)
          start = last;
      sectors |= 1u << ((unsigned)(lround(atan2(y, x) * 4 / M_PI) + 4) % 8);
      ovalError = fmax(ovalError, fabs(hypot(x, y) - 1));
      boxError = fmax(boxError, fabs(fmax(fabs(x), fabs(y)) - 1));
    });
    if (sectors != 255 || hypot(start.x - last.x, start.y - last.y) > .35 || fmin(ovalError, boxError) > .2)
        return Pencil;
    return ovalError < boxError ? Oval : Box;
}
static CGRect selectionFrame(Shape s, double scale) {
    return s.tool == Text || s.angle ? textFrame(s.box, scale) : s.box;
}
static inline bool effectTool(int tool) { return tool == Spotlight || tool == Magnifier; }
static inline bool roundEffect(Shape s) { return s.tool == Magnifier || (s.tool == Spotlight && s.circular); }
static int selectionHandle(Shape s, CGPoint p, double scale) {
    if (s.tool == Arrow || measuring(s)) {
        int grip = -1;
        double closest = 6;
        for (int i = 0; i < arrowGripCount(s); i++) {
            CGPoint h = arrowGrip(s, i);
            double d = hypot(p.x - h.x, p.y - h.y);
            if (d <= closest) {
                closest = d;
                grip = i;
            }
        }
        return grip;
    }
    if (s.tool == Magnifier) {
        CGPoint h = markerGrip(s, scale);
        return hypot(p.x - h.x, p.y - h.y) <= 6 ? 0 : -1;
    }
    if (s.tool != Number) {
        CGRect frame = selectionFrame(s, scale);
        if (s.angle)
            p = CGPointApplyAffineTransform(p, textRotation(s.box, -s.angle));
        for (int i = 0; i < 8; i += 2) {
            CGPoint h = handle(frame, i);
            if (hypot(p.x - h.x, p.y - h.y) <= 6)
                return i;
        }
        return -1;
    }
    CGPoint h = markerGrip(s, scale);
    double distance = hypot(p.x - CGRectGetMidX(s.box), p.y - CGRectGetMidY(s.box));
    return distance > s.box.size.width / 2 && hypot(p.x - h.x, p.y - h.y) <= 6 ? 0 : -1;
}
static CGRect resizeMarker(CGRect box, CGPoint delta, CGRect crop, double minSize, double maxSize) {
    double limit = fmin(maxSize, fmin(crop.size.width, crop.size.height));
    double d = clamp(box.size.width + sqrt(2) * (delta.x - delta.y), fmin(minSize, limit), limit);
    double inset = (box.size.width - d) / 2;
    return moveBox(CGRectInset(box, inset, inset), CGPointZero, crop);
}
static CGMutablePathRef outlinePath(Shape s) {
    CGMutablePathRef path = CGPathCreateMutable();
    if (s.tool == Arrow) {
        arrowPaths(s, strokeWidth(Arrow, s.style.width), path, path);
        return path;
    }
    if (s.tool == Line || measuring(s)) {
        CGPoint a, b;
        arrowEnds(s, &a, &b);
        CGPathMoveToPoint(path, NULL, a.x, a.y);
        CGPathAddLineToPoint(path, NULL, b.x, b.y);
        return path;
    }
    CGAffineTransform t =
        CGAffineTransformMake(s.box.size.width, 0, 0, s.box.size.height, s.box.origin.x, s.box.origin.y);
    if (s.tool == SpeechBubble) {
        CGPathMoveToPoint(path, &t, .08, 0);
        CGPathAddLineToPoint(path, &t, .15, .24);
        CGPathAddCurveToPoint(path, &t, .05, .32, 0, .43, 0, .55);
        CGPathAddCurveToPoint(path, &t, 0, .8, .22, 1, .5, 1);
        CGPathAddCurveToPoint(path, &t, .78, 1, 1, .8, 1, .55);
        CGPathAddCurveToPoint(path, &t, 1, .24, .66, .04, .34, .13);
    } else if (s.tool == Star) {
        // Normalize the ten vertices to fill the selection bounds.
        for (int i = 0; i < 10; i++) {
            double a = i * M_PI / 5, r = i % 2 ? .48 : 1;
            CGPoint p = CGPointMake(.5 + r * sin(a) / (2 * sin(2 * M_PI / 5)),
                                    (r * cos(a) + cos(M_PI / 5)) / (1 + cos(M_PI / 5)));
            if (i)
                CGPathAddLineToPoint(path, &t, p.x, p.y);
            else
                CGPathMoveToPoint(path, &t, p.x, p.y);
        }
    } else {
        const CGPoint triangle[] = {{0, 0}, {.5, 1}, {1, 0}};
        const CGPoint diamond[] = {{0, .5}, {.5, 1}, {1, .5}, {.5, 0}};
        if (s.tool == Triangle)
            CGPathAddLines(path, &t, triangle, 3);
        else
            CGPathAddLines(path, &t, diamond, 4);
    }
    CGPathCloseSubpath(path);
    return path;
}
#include "screenshots/annotations/eraser.h"
