#pragma once

static void arrowEnds(Shape s, CGPoint *a, CGPoint *b) {
    *a = handle(s.box, s.left ? (s.down ? 4 : 6) : (s.down ? 2 : 0));
    *b = handle(s.box, s.left ? (s.down ? 0 : 2) : (s.down ? 6 : 4));
}
static void setArrowEnds(Shape *s, CGPoint a, CGPoint b) {
    s->box = between(a, b);
    s->left = b.x < a.x;
    s->down = b.y < a.y;
}
// Signed perpendicular distance from the chord to the curve at t = 0.5.
static CGPoint arrowNormal(CGPoint a, CGPoint b) {
    double length = hypot(b.x - a.x, b.y - a.y);
    return length ? CGPointMake((a.y - b.y) / length, (b.x - a.x) / length) : CGPointZero;
}
static CGPoint arrowGrip(Shape s, int index) {
    CGPoint a, b;
    arrowEnds(s, &a, &b);
    if (index < 2)
        return index ? b : a;
    CGPoint n = arrowNormal(a, b);
    return CGPointMake((a.x + b.x) / 2 + n.x * s.bend, (a.y + b.y) / 2 + n.y * s.bend);
}
static int arrowGripCount(Shape s) { return s.arrowStyle == CurvedArrow ? 3 : 2; }
// A quadratic can extend past both endpoints and its midpoint on either axis.
static CGPoint arrowControl(Shape s) {
    CGPoint mid = arrowGrip(s, 2);
    return CGPointMake(2 * mid.x - CGRectGetMidX(s.box), 2 * mid.y - CGRectGetMidY(s.box));
}
static CGRect arrowBody(Shape s) {
    if (s.arrowStyle != CurvedArrow)
        return s.box;
    CGPoint a, b, control = arrowControl(s);
    arrowEnds(s, &a, &b);
    CGMutablePathRef path = CGPathCreateMutable();
    CGPathMoveToPoint(path, NULL, a.x, a.y);
    CGPathAddQuadCurveToPoint(path, NULL, control.x, control.y, b.x, b.y);
    CGRect box = CGPathGetPathBoundingBox(path);
    CGPathRelease(path);
    return box;
}
static CGRect arrowBounds(Shape s) {
    double pad = 5 * strokeWidth(Arrow, s.style.width);
    return CGRectInset(arrowBody(s), -pad, -pad);
}
// At t, the bend adds 4*t*(1-t) times the normal offset to the chord.
// The maximum offset toward an edge depends on both endpoint distances.
static double bendLimit(double a, double b, double component) {
    if (!component)
        return INFINITY;
    double sum = sqrt(fmax(0, a)) + sqrt(fmax(0, b));
    return sum * sum / (4 * fabs(component));
}
static void fitBend(Shape *s, CGRect crop) {
    if (s->arrowStyle != CurvedArrow || !s->bend)
        return;
    CGPoint a, b;
    arrowEnds(*s, &a, &b);
    CGPoint n = arrowNormal(a, b);
    bool right = n.x * s->bend > 0, up = n.y * s->bend > 0;
    double x = right ? CGRectGetMaxX(crop) : CGRectGetMinX(crop);
    double y = up ? CGRectGetMaxY(crop) : CGRectGetMinY(crop);
    double limit = fmin(bendLimit(right ? x - a.x : a.x - x, right ? x - b.x : b.x - x, n.x),
                        bendLimit(up ? y - a.y : a.y - y, up ? y - b.y : b.y - y, n.y));
    s->bend = copysign(fmin(fabs(s->bend), limit), s->bend);
}
static void adjustArrow(Shape *s, int grip, CGPoint point, bool shift, CGRect crop) {
    CGPoint a, b;
    arrowEnds(*s, &a, &b);
    point = bounded(point, crop);
    if (grip == 2) {
        CGPoint n = arrowNormal(a, b);
        s->bend = (point.x - (a.x + b.x) / 2) * n.x + (point.y - (a.y + b.y) / 2) * n.y;
        return;
    }
    CGPoint fixed = grip ? a : b;
    if (shift)
        point = constrained(Arrow, fixed, point, crop);
    if (hypot(point.x - fixed.x, point.y - fixed.y) >= 1)
        setArrowEnds(s, grip ? a : point, grip ? point : b);
}
static void addHead(CGMutablePathRef path, CGPoint from, CGPoint tip, double length, bool filled) {
    double angle = atan2(tip.y - from.y, tip.x - from.x);
    double x = length * cos(angle), y = length * sin(angle);
    double spread = filled ? .42 : .72;
    CGPathMoveToPoint(path, NULL, tip.x - x + spread * y, tip.y - y - spread * x);
    CGPathAddLineToPoint(path, NULL, tip.x, tip.y);
    CGPathAddLineToPoint(path, NULL, tip.x - x - spread * y, tip.y - y + spread * x);
    if (filled)
        CGPathCloseSubpath(path);
}
// Separate heads keep the dash pattern confined to the shaft.
static void arrowPaths(Shape s, double width, CGMutablePathRef shaft, CGMutablePathRef heads) {
    CGPoint a, b;
    arrowEnds(s, &a, &b);
    double distance = hypot(b.x - a.x, b.y - a.y);
    if (!distance)
        return;
    double length = fmin(width * 5, distance * .45);
    CGPoint tangent = a, end = b;
    CGPathMoveToPoint(shaft, NULL, a.x, a.y);
    if (s.arrowStyle == CurvedArrow) {
        tangent = arrowControl(s);
        CGPathAddQuadCurveToPoint(shaft, NULL, tangent.x, tangent.y, b.x, b.y);
    } else {
        if (s.arrowStyle == FilledArrow) {
            end.x -= (b.x - a.x) * length / distance;
            end.y -= (b.y - a.y) * length / distance;
        } else if (s.arrowStyle == ElbowArrow) {
            bool horizontal = fabs(b.x - a.x) >= fabs(b.y - a.y);
            CGPoint mid = CGPointMake((a.x + b.x) / 2, (a.y + b.y) / 2);
            CGPathAddLineToPoint(shaft, NULL, horizontal ? mid.x : a.x, horizontal ? a.y : mid.y);
            tangent = horizontal ? CGPointMake(mid.x, b.y) : CGPointMake(b.x, mid.y);
            CGPathAddLineToPoint(shaft, NULL, tangent.x, tangent.y);
        }
        CGPathAddLineToPoint(shaft, NULL, end.x, end.y);
    }
    addHead(heads, tangent, b, length, s.arrowStyle == FilledArrow);
    if (s.arrowStyle == DoubleArrow)
        addHead(heads, b, a, length, false);
}
