#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>

static inline double clamp(double x, double lo, double hi) { return fmax(lo, fmin(x, hi)); }
static inline CGPoint bounded(CGPoint p, CGRect bounds) {
    return CGPointMake(clamp(p.x, CGRectGetMinX(bounds), CGRectGetMaxX(bounds)),
                       clamp(p.y, CGRectGetMinY(bounds), CGRectGetMaxY(bounds)));
}
static inline CGRect between(CGPoint a, CGPoint b) {
    return CGRectMake(fmin(a.x, b.x), fmin(a.y, b.y), fabs(a.x - b.x), fabs(a.y - b.y));
}
static inline CGRect moveBox(CGRect box, CGPoint delta, CGRect bounds) {
    bounds.size.width -= box.size.width;
    bounds.size.height -= box.size.height;
    box.origin = bounded(CGPointMake(box.origin.x + delta.x, box.origin.y + delta.y), bounds);
    return box;
}
// Clockwise from bottom left. Opposite handles are four slots apart.
static inline CGPoint handle(CGRect box, int i) {
    static const double x[] = {0, 0, 0, .5, 1, 1, 1, .5}, y[] = {0, .5, 1, 1, 1, .5, 0, 0};
    return CGPointMake(box.origin.x + x[i] * box.size.width, box.origin.y + y[i] * box.size.height);
}
static inline int handleAt(CGRect box, CGPoint p) {
    for (int i = 0; i < 8; i++) {
        CGPoint h = handle(box, i);
        if (hypot(h.x - p.x, h.y - p.y) <= 6)
            return i;
    }
    return -1;
}

static inline CGRect stretch(CGRect box, int i, CGPoint p) {
    CGPoint fixed = handle(box, (i + 4) % 8);
    CGRect result = between(fixed, p);
    if (i == 1 || i == 5) {
        result.origin.y = box.origin.y;
        result.size.height = box.size.height;
    } else if (i == 3 || i == 7) {
        result.origin.x = box.origin.x;
        result.size.width = box.size.width;
    }
    return result;
}

// Round both edges independently so the readout, scroll capture and export agree.
static inline CGRect selectionPixels(CGSize points, CGSize pixels, CGRect crop) {
    double x = pixels.width / points.width, y = pixels.height / points.height;
    return between(CGPointMake(round(crop.origin.x * x), round(crop.origin.y * y)),
                   CGPointMake(round(CGRectGetMaxX(crop) * x), round(CGRectGetMaxY(crop) * y)));
}
