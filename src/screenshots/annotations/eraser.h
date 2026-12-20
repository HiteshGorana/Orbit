#pragma once

// Store erased areas in the mark's own coordinates so they follow edits.
// Endpoint tools use a chord basis even for horizontal and vertical lines.
static CGAffineTransform eraserTransform(Shape s) {
    if (s.tool == Arrow || s.tool == Line || measuring(s)) {
        CGPoint a, b;
        arrowEnds(s, &a, &b);
        double x = (b.x - a.x) / 256, y = (b.y - a.y) / 256;
        return CGAffineTransformConcat(CGAffineTransformMake(x, y, -y, x, a.x, a.y), textRotation(s.box, s.angle));
    }
    double w = s.box.size.width, h = s.box.size.height;
    double span = fmax(1, fmax(w, h));
    CGAffineTransform local =
        CGAffineTransformMake((w < 1 ? span : w) / 256, 0, 0, (h < 1 ? span : h) / 256, s.box.origin.x, s.box.origin.y);
    return CGAffineTransformConcat(local, textRotation(s.box, s.angle));
}
static Mark *hitMark(Drawing *drawing, CGPoint p) {
    Mark *hit = NULL;
    for (Mark *m = drawing->first; m; m = m->next) {
        Shape s = m->shape;
        CGPoint local = s.angle ? CGPointApplyAffineTransform(p, textRotation(s.box, -s.angle)) : p;
        double margin = s.path ? fmax(6, penWidth(s.pencilMode, strokeWidth(s.tool, s.style.width)) / 2 + 1) : 5;
        if (!s.tool ||
            !CGRectContainsPoint(CGRectInset(s.tool == Arrow ? arrowBounds(s) : s.box, -margin, -margin), local))
            continue;
        if (s.erased) {
            CGAffineTransform inverse = CGAffineTransformInvert(eraserTransform(s));
            if (CGPathContainsPoint(s.erased, NULL, CGPointApplyAffineTransform(p, inverse), false))
                continue;
        }
        if ((roundEffect(s) || (s.tool == Number && s.markerStyle < SolidSquare)) &&
            hypot(p.x - CGRectGetMidX(s.box), p.y - CGRectGetMidY(s.box)) > s.box.size.width / 2)
            continue;
        if (s.path || measuring(s) || s.tool == Arrow || (s.tool >= Triangle && s.tool <= Star)) {
            CGMutablePathRef path;
            if (s.path) {
                CGAffineTransform transform = fitPath(s);
                path = CGPathCreateMutableCopyByTransformingPath(s.path, &transform);
            } else {
                path = outlinePath(s);
            }
            CGPathRef stroke =
                CGPathCreateCopyByStrokingPath(path, NULL, 2 * margin, kCGLineCapRound, kCGLineJoinRound, 1);
            bool inside = CGPathContainsPoint(stroke, NULL, local, false);
            if ((s.tool == Arrow && s.arrowStyle == FilledArrow) ||
                (s.tool >= Triangle && s.tool <= Star && s.tool != Line && s.fill != FillNone))
                inside |= CGPathContainsPoint(path, NULL, s.tool == Arrow ? p : local, false);
            CGPathRelease(stroke);
            CGPathRelease(path);
            if (!inside)
                continue;
        } else if ((s.tool == Box || s.tool == Oval) && s.fill == FillNone &&
                   CGRectContainsPoint(CGRectInset(s.box, 5, 5), local)) {
            if (s.tool == Box || hypot((local.x - CGRectGetMidX(s.box)) / (s.box.size.width / 2),
                                       (local.y - CGRectGetMidY(s.box)) / (s.box.size.height / 2)) < .78)
                continue;
        } else if (s.tool == Oval && s.fill != FillNone &&
                   hypot((local.x - CGRectGetMidX(s.box)) / fmax(1, s.box.size.width / 2 + margin),
                         (local.y - CGRectGetMidY(s.box)) / fmax(1, s.box.size.height / 2 + margin)) > 1.) {
            continue;
        }
        hit = m;
    }
    return hit;
}

// A round-ended sweep covers the entire gap between adjacent pointer events.
static CGPathRef eraserSweep(CGPoint a, CGPoint b, double radius) {
    if (CGPointEqualToPoint(a, b))
        return CGPathCreateWithEllipseInRect(CGRectMake(a.x - radius, a.y - radius, 2 * radius, 2 * radius), NULL);
    CGMutablePathRef line = CGPathCreateMutable();
    CGPathMoveToPoint(line, NULL, a.x, a.y);
    CGPathAddLineToPoint(line, NULL, b.x, b.y);
    CGPathRef sweep = CGPathCreateCopyByStrokingPath(line, NULL, 2 * radius, kCGLineCapRound, kCGLineJoinRound, 1);
    CGPathRelease(line);
    return sweep;
}
static CGPathRef arrowInk(Shape s, double width) {
    CGMutablePathRef shaft = CGPathCreateMutable(), heads = CGPathCreateMutable();
    arrowPaths(s, width, shaft, heads);
    CGPathRef line = shaft;
    if (s.arrowStyle == DashedArrow) {
        CGFloat dash[] = {3 * width, 3 * width};
        line = CGPathCreateCopyByDashingPath(shaft, NULL, 0, dash, 2);
        CGPathRelease(shaft);
    }
    CGPathRef body = CGPathCreateCopyByStrokingPath(line, NULL, width, kCGLineCapRound, kCGLineJoinRound, 1);
    CGPathRelease(line);
    CGPathRef tips = heads;
    if (s.arrowStyle != FilledArrow) {
        tips = CGPathCreateCopyByStrokingPath(heads, NULL, width, kCGLineCapRound, kCGLineJoinRound, 1);
        CGPathRelease(heads);
    }
    CGPathRef ink = CGPathCreateCopyByUnioningPath(body, tips, false);
    CGPathRelease(body);
    CGPathRelease(tips);
    return ink;
}
static CGPathRef unmaskedOutline(Shape s) {
    CGAffineTransform rotation = textRotation(s.box, s.angle);
    if (roundEffect(s))
        return CGPathCreateWithEllipseInRect(s.box, NULL);
    if (s.tool == Spotlight || s.tool == Text || s.tool == Pixelate ||
        (s.tool == Number && s.markerStyle >= SolidSquare))
        return CGPathCreateWithRect(s.box, &rotation);
    if (s.tool == Number)
        return CGPathCreateWithEllipseInRect(s.box, NULL);
    CGPathRef path;
    double width = strokeWidth(s.tool, s.style.width);
    if (s.tool == Arrow)
        return arrowInk(s, width);
    if (s.path) {
        CGAffineTransform fit = fitPath(s);
        path = CGPathCreateCopyByTransformingPath(s.path, &fit);
        width = penWidth(s.pencilMode, width);
    } else if (s.tool == Box) {
        double r = fmin(10, fmin(s.box.size.width, s.box.size.height) / 2);
        path = CGPathCreateWithRoundedRect(s.box, r, r, NULL);
    } else if (s.tool == Oval)
        path = CGPathCreateWithEllipseInRect(s.box, NULL);
    else
        path = outlinePath(s);
    CGPathRef outline = CGPathCreateCopyByStrokingPath(path, &rotation, width, kCGLineCapRound, kCGLineJoinRound, 1);
    if (s.fill != FillNone && s.tool >= Box && s.tool <= Star && s.tool != Line) {
        CGPathRef filled = CGPathCreateCopyByTransformingPath(path, &rotation);
        CGPathRef merged = CGPathCreateCopyByUnioningPath(outline, filled, false);
        CGPathRelease(filled);
        CGPathRelease(outline);
        outline = merged;
    }
    CGPathRelease(path);
    return outline;
}
static CGPathRef eraserOutline(Shape s) {
    CGPathRef ink = unmaskedOutline(s);
    if (!s.erased)
        return ink;
    CGAffineTransform transform = eraserTransform(s);
    CGPathRef mask = CGPathCreateCopyByTransformingPath(s.erased, &transform);
    CGPathRef visible = CGPathCreateCopyBySubtractingPath(ink, mask, false);
    CGPathRelease(mask);
    CGPathRelease(ink);
    return visible;
}
static void eraseInk(Shape *s, CGPathRef sweep) {
    CGAffineTransform inverse = CGAffineTransformInvert(eraserTransform(*s));
    CGPathRef mask = CGPathCreateCopyByTransformingPath(sweep, &inverse);
    if (s->erased) {
        CGPathRef merged = CGPathCreateCopyByUnioningPath(s->erased, mask, false);
        CGPathRelease(mask);
        if (!merged)
            return;
        CGPathRelease(s->erased);
        mask = merged;
    }
    s->erased = mask;
    CGPathRef remaining = eraserOutline(*s);
    if (remaining && CGPathIsEmpty(remaining)) {
        releaseShape(*s);
        *s = (Shape){0};
    }
    CGPathRelease(remaining);
}
static bool touchesEraser(Shape s, CGPathRef sweep, CGRect area, bool strokeOnly) {
    if (!s.tool || s.locked || (strokeOnly && (s.tool == Pixelate || effectTool(s.tool))))
        return false;
    CGRect box = s.tool == Arrow ? arrowBounds(s) : s.angle ? textBounds(s) : s.box;
    if (!CGRectIntersectsRect(area, CGRectInset(box, -16, -16)))
        return false;
    CGPathRef outline = eraserOutline(s);
    bool hit = CGPathIntersectsPath(outline, sweep, false);
    CGPathRelease(outline);
    return hit;
}
