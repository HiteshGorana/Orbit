#pragma once

static void drawArrow(CGContextRef ctx, Shape s, double width) {
    CGMutablePathRef shaft = CGPathCreateMutable(), heads = CGPathCreateMutable();
    arrowPaths(s, width, shaft, heads);
    CGContextSetLineWidth(ctx, width);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (s.arrowStyle == DashedArrow) {
        double dash[] = {3 * width, 3 * width};
        CGContextSetLineDash(ctx, 0, dash, 2);
    }
    CGContextAddPath(ctx, shaft);
    CGContextStrokePath(ctx);
    CGContextSetLineDash(ctx, 0, NULL, 0);
    CGContextAddPath(ctx, heads);
    CGContextDrawPath(ctx, s.arrowStyle == FilledArrow ? kCGPathFill : kCGPathStroke);
    CGPathRelease(shaft);
    CGPathRelease(heads);
}
static void penPattern(CGContextRef ctx, enum PencilMode mode, double width) {
    CGContextSetLineWidth(ctx, penWidth(mode, width));
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (mode == DashedPen || mode == DottedPen) {
        CGFloat pattern[] = {mode == DottedPen ? 0 : width * 3, width * 2.5};
        CGContextSetLineDash(ctx, 0, pattern, 2);
    }
}
static void measurementTicks(CGContextRef ctx, double length, double tick) {
    for (int i = 0; i < 2; i++) {
        CGContextMoveToPoint(ctx, i * length, -tick);
        CGContextAddLineToPoint(ctx, i * length, tick);
    }
}
static long pixelLength(Shape s, const Surface *screen) {
    double x = CGImageGetWidth(screen->image) / screen->bounds.size.width;
    double y = CGImageGetHeight(screen->image) / screen->bounds.size.height;
    return lround(hypot(s.box.size.width * x, s.box.size.height * y));
}
static bool drawMeasurement(CGContextRef ctx, Shape s, const Surface *screen, CGRect crop) {
    CGPoint a, b;
    arrowEnds(s, &a, &b);
    if (a.x > b.x || (a.x == b.x && a.y > b.y)) {
        CGPoint swap = a;
        a = b;
        b = swap;
    }
    double length = hypot(b.x - a.x, b.y - a.y);
    if (!length)
        return true;
    double angle = atan2(b.y - a.y, b.x - a.x);
    CGAffineTransform t = CGAffineTransformRotate(CGAffineTransformMakeTranslation(a.x, a.y), angle);
    CGContextSaveGState(ctx);
    CGContextConcatCTM(ctx, t);
    measurementTicks(ctx, length, 6);
    CFStringRef value = CFStringCreateWithFormat(NULL, NULL, CFSTR("%ld px"), pixelLength(s, screen));
    double half = CFStringGetLength(value) * 4 + 4;
    bool inlineLabel = length > 2 * half + 12;
    CGContextMoveToPoint(ctx, 0, 0);
    if (inlineLabel) {
        CGContextAddLineToPoint(ctx, length / 2 - half, 0);
        CGContextMoveToPoint(ctx, length / 2 + half, 0);
    }
    CGContextAddLineToPoint(ctx, length, 0);
    CGContextStrokePath(ctx);
    CGRect frame = CGRectMake(length / 2 - half, inlineLabel ? -10 : 9, half * 2, 20);
    // Prefer the other side for short spans near the crop boundary.
    if (!inlineLabel && !CGRectContainsRect(crop, CGRectApplyAffineTransform(frame, t)))
        frame.origin.y = -29;
    CGRect bounds = CGRectApplyAffineTransform(frame, t);
    CGRect fitted = moveBox(bounds, CGPointZero, crop);
    CGContextRestoreGState(ctx);
    CGContextTranslateCTM(ctx, fitted.origin.x - bounds.origin.x, fitted.origin.y - bounds.origin.y);
    CGContextConcatCTM(ctx, t);
    bool ok = label(ctx, value, frame, 13, CenterLabel);
    CFRelease(value);
    return ok;
}
