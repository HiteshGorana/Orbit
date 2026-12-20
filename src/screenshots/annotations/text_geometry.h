#pragma once

// Text stays in local, unrotated coordinates. Rotate around its center for
// painting and invert the same transform for pointer events.
static CGAffineTransform textRotation(CGRect box, double angle) {
    double x = CGRectGetMidX(box), y = CGRectGetMidY(box);
    CGAffineTransform t = CGAffineTransformMakeTranslation(x, y);
    return CGAffineTransformTranslate(CGAffineTransformRotate(t, angle), -x, -y);
}
static CGRect textFrame(CGRect box, double scale) { return CGRectInset(box, -6 / scale, -6 / scale); }
static CGRect textBounds(Shape s) { return CGRectApplyAffineTransform(s.box, textRotation(s.box, s.angle)); }
static CGRect positionText(Shape s, CGPoint delta, CGRect crop) {
    CGRect bounds = textBounds(s);
    CGRect moved = moveBox(bounds, delta, crop);
    return CGRectOffset(s.box, moved.origin.x - bounds.origin.x, moved.origin.y - bounds.origin.y);
}
static CGRect resizeRotated(Shape s, int corner, CGPoint delta, CGRect crop) {
    CGRect box = s.box;
    double angle = s.angle;
    CGAffineTransform t = textRotation(box, angle);
    CGPoint anchor = CGPointApplyAffineTransform(handle(box, (corner + 4) % 8), t);
    CGPoint end = CGPointApplyAffineTransform(handle(box, corner), t);
    double dx = end.x - anchor.x, dy = end.y - anchor.y;
    if (!dx && !dy)
        return box;
    double factor = 1 + (dx * delta.x + dy * delta.y) / (dx * dx + dy * dy);
    // Limit growth about the opposite corner so all four corners stay inside.
    double limit = INFINITY;
    for (int i = 0; i < 8; i += 2) {
        CGPoint p = CGPointApplyAffineTransform(handle(box, i), t);
        double x = p.x - anchor.x, y = p.y - anchor.y;
        if (x)
            limit = fmin(limit, ((x > 0 ? CGRectGetMaxX(crop) : CGRectGetMinX(crop)) - anchor.x) / x);
        if (y)
            limit = fmin(limit, ((y > 0 ? CGRectGetMaxY(crop) : CGRectGetMinY(crop)) - anchor.y) / y);
    }
    double extent = s.tool == Text ? box.size.height : fmax(box.size.width, box.size.height);
    factor = fmin(fmax(1, limit), fmax(fmin(1, 10 / extent), factor));
    double w = box.size.width * factor, h = box.size.height * factor;
    return CGRectMake(anchor.x + (dx * factor - w) / 2, anchor.y + (dy * factor - h) / 2, w, h);
}
