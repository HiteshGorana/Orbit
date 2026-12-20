#pragma once

static bool sketchCacheValid(const SketchCache *c, Shape s, double width) {
    return c->path && c->tool == s.tool && CGSizeEqualToSize(c->size, s.box.size) && c->bend == s.bend &&
           c->width == width && c->arrowStyle == (int)s.arrowStyle && c->markerStyle == (int)s.markerStyle &&
           c->pencilMode == (int)s.pencilMode && c->fillStyle == (int)s.fill && c->left == s.left &&
           c->down == s.down && c->seed == s.seed && c->source == s.path;
}
static CGPathRef closedShapePath(Shape s) {
    if (s.tool == Box) {
        double r = fmin(10, fmin(s.box.size.width, s.box.size.height) / 2);
        return CGPathCreateWithRoundedRect(s.box, r, r, NULL);
    }
    if (s.tool == Oval)
        return CGPathCreateWithEllipseInRect(s.box, NULL);
    return outlinePath(s);
}
static void buildSketchPaths(Shape s, double width, CGPathRef *primary, CGPathRef *secondary, CGPathRef *fill) {
    *primary = *secondary = *fill = NULL;
    Shape local = s;
    local.box.origin = CGPointZero;
    double rough = 1.6 + fmin(width, 8.) * 0.35;
    uint32_t rng = local.seed ? local.seed : 0x517cc1b7u;
    switch (local.tool) {
    case Pencil:
    case Highlight:
        if (local.path)
            *primary = sketchFreehandPath(local.path, local.box, rough, &rng);
        break;
    case Arrow: {
        CGMutablePathRef shaft = CGPathCreateMutable(), heads = CGPathCreateMutable();
        arrowPaths(local, width, shaft, heads);
        *primary = sketchFromPath(shaft, rough, &rng, true);
        *secondary = sketchFromPath(heads, rough * 0.75, &rng, local.arrowStyle != FilledArrow);
        CGPathRelease(shaft);
        if (local.arrowStyle == FilledArrow)
            *fill = heads;
        else
            CGPathRelease(heads);
        break;
    }
    case Box:
    case Triangle:
    case Diamond:
    case Line:
    case SpeechBubble:
    case Star: {
        CGPathRef base = closedShapePath(local);
        *primary = sketchFromPath(base, rough, &rng, true);
        CGPathRelease(base);
        break;
    }
    case Oval:
        *primary = sketchEllipsePath(local.box, rough, &rng);
        break;
    case Number:
        if (local.markerStyle == SolidSquare) {
            double d = local.box.size.height;
            CGPathRef base = CGPathCreateWithRoundedRect(local.box, d * .22, d * .22, NULL);
            *primary = sketchFromPath(base, rough * 0.7, &rng, true);
            CGPathRelease(base);
        } else if (local.markerStyle != PlainNumber) {
            double inset = local.markerStyle == Ring ? local.box.size.height / 32 : 0;
            *primary = sketchEllipsePath(CGRectInset(local.box, inset, inset), rough * 0.7, &rng);
        }
        break;
    default:
        break;
    }
    if (fillable(local.tool) && local.fill == FillHatched)
        *fill = sketchHatchPath(local.box, fmax(8., width * 3.2), rough * 0.85, &rng);
}
static const SketchCache *ensureSketchCache(Mark *mark, Shape s, double width) {
    if (!mark)
        return NULL;
    SketchCache *c = &mark->sketchCache;
    if (sketchCacheValid(c, s, width))
        return c;
    releaseSketchCache(c);
    buildSketchPaths(s, width, &c->path, &c->secondary, &c->fill);
    c->tool = s.tool;
    c->size = s.box.size;
    c->bend = s.bend;
    c->width = width;
    c->arrowStyle = (int)s.arrowStyle;
    c->markerStyle = (int)s.markerStyle;
    c->pencilMode = (int)s.pencilMode;
    c->fillStyle = (int)s.fill;
    c->left = s.left;
    c->down = s.down;
    c->seed = s.seed;
    c->source = s.path;
    return c;
}
static void paintShapeFill(CGContextRef ctx, Mark *mark, Shape s, CGPathRef clipPath, double width) {
    if (s.fill == FillNone || !clipPath)
        return;
    CGContextSaveGState(ctx);
    CGContextAddPath(ctx, clipPath);
    if (s.fill == FillSolid) {
        CGContextFillPath(ctx);
    } else if (s.fill == FillTranslucent) {
        ink(ctx, s.style.color, .26);
        CGContextFillPath(ctx);
    } else if (s.fill == FillHatched) {
        CGContextClip(ctx);
        double hatchWidth = fmax(1.25, width * 0.65);
        CGContextSetLineWidth(ctx, hatchWidth);
        if (s.sketch && mark) {
            const SketchCache *c = ensureSketchCache(mark, s, width);
            if (c && c->fill) {
                CGContextTranslateCTM(ctx, s.box.origin.x, s.box.origin.y);
                CGContextAddPath(ctx, c->fill);
                CGContextStrokePath(ctx);
            }
        } else {
            double step = fmax(8., width * 3.2);
            double h = s.box.size.height, w = s.box.size.width;
            for (double d = -h; d <= w; d += step) {
                CGContextMoveToPoint(ctx, s.box.origin.x + d, s.box.origin.y);
                CGContextAddLineToPoint(ctx, s.box.origin.x + d + h, s.box.origin.y + h);
            }
            CGContextStrokePath(ctx);
        }
    }
    CGContextRestoreGState(ctx);
}
static bool strokeSketch(CGContextRef ctx, Mark *mark, Shape s, double width) {
    if (!s.sketch || !mark)
        return false;
    const SketchCache *c = ensureSketchCache(mark, s, width);
    if (!c || !c->path)
        return false;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, s.box.origin.x, s.box.origin.y);
    CGContextAddPath(ctx, c->path);
    CGContextStrokePath(ctx);
    CGContextRestoreGState(ctx);
    return true;
}
static void drawSketchArrow(CGContextRef ctx, Mark *mark, Shape s, double width) {
    const SketchCache *c = ensureSketchCache(mark, s, width);
    if (!c || !c->path)
        return;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, s.box.origin.x, s.box.origin.y);
    CGContextSetLineWidth(ctx, width);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (s.arrowStyle == DashedArrow) {
        double dash[] = {3 * width, 3 * width};
        CGContextSetLineDash(ctx, 0, dash, 2);
    }
    CGContextAddPath(ctx, c->path);
    CGContextStrokePath(ctx);
    CGContextSetLineDash(ctx, 0, NULL, 0);
    if (c->fill) {
        CGContextAddPath(ctx, c->fill);
        CGContextFillPath(ctx);
    }
    if (c->secondary) {
        CGContextAddPath(ctx, c->secondary);
        CGContextStrokePath(ctx);
    }
    CGContextRestoreGState(ctx);
}
