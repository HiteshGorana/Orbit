#pragma once
#include "screenshots/selection_geometry.h"
#include <stdbool.h>

static const struct {
    const char *label;
    double ratio;
} cropPresets[] = {{"Free", 0},       {"1:1", 1},        {"4:3", 4. / 3}, {"3:2", 3. / 2},
                   {"16:9", 16. / 9}, {"9:16", 9. / 16}, {"Original", -1}};
enum { RatioCount = sizeof cropPresets / sizeof *cropPresets };

static double cropRatio(int preset, CGRect original) {
    double ratio = cropPresets[preset].ratio;
    return ratio < 0 ? original.size.width / original.size.height : ratio;
}

// Keep the opposite corner or edge midpoint pinned during constrained drags.
static CGRect resizeCrop(CGRect box, int index, CGPoint point, CGRect bounds, double ratio) {
    if (!ratio)
        return stretch(box, index, point);
    CGPoint a = handle(box, (index + 4) % 8);
    bool side = index == 1 || index == 5, horizontal = index == 3 || index == 7;
    double dx = point.x - a.x, dy = point.y - a.y;
    // On an anchor axis, keep the dragged handle on its original side.
    bool goLeft = dx < 0 || (dx == 0 && index < 3);
    bool goDown = dy < 0 || (dy == 0 && (index == 0 || index >= 6));
    double w = horizontal ? fabs(dy) * ratio : side ? fabs(dx) : fmax(fabs(dx), fabs(dy) * ratio);
    double left = a.x - CGRectGetMinX(bounds), right = CGRectGetMaxX(bounds) - a.x;
    double bottom = a.y - CGRectGetMinY(bounds), top = CGRectGetMaxY(bounds) - a.y;
    w = fmin(w, horizontal ? 2 * fmin(left, right) : goLeft ? left : right);
    w = fmin(w, ratio * (side ? 2 * fmin(bottom, top) : goDown ? bottom : top));
    double h = w / ratio;
    return CGRectMake(a.x - (horizontal ? w / 2 : goLeft ? w : 0), a.y - (side ? h / 2 : goDown ? h : 0), w, h);
}

// A preset that would leave less than two points on either axis is rejected.
static CGRect fitCrop(CGRect box, double ratio) {
    if (!ratio)
        return box;
    double w = fmin(box.size.width, box.size.height * ratio), h = w / ratio;
    if (w < 2 || h < 2)
        return CGRectNull;
    return CGRectInset(box, (box.size.width - w) / 2, (box.size.height - h) / 2);
}
