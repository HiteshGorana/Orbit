#pragma once

static void releaseEffects(Surface *screen) {
    for (int mode = Mosaic; mode <= Blur; mode++)
        for (int i = 0; i < 17; i++)
            CGImageRelease(screen->effects[mode][i]);
    memset(screen->effects, 0, sizeof screen->effects);
}
// Apply a separable binomial filter on the reduced image before smooth enlargement.
static void soften(unsigned char *data, size_t lines, size_t length, size_t stride, size_t step) {
    for (size_t i = 0; i < lines; i++, data += stride)
        for (int c = 0; c < 4; c++) {
            unsigned char *p = data + c;
            int previous = *p;
            for (size_t j = 0; j < length; j++) {
                int current = *p, next = j + 1 < length ? p[step] : current;
                *p = (previous + 2 * current + next + 2) / 4;
                previous = current;
                if (j + 1 < length)
                    p += step;
            }
        }
}
static bool isRedaction(Shape s) { return s.tool == Pixelate && s.privacy.mode == Redact; }
// Paint last, rounding outward so no edge pixel blends with the source.
static void redact(CGContextRef ctx, const Mark *first) {
    CGContextSaveGState(ctx);
    CGContextSetAlpha(ctx, 1);
    CGContextSetShouldAntialias(ctx, false);
    ink(ctx, 7, 1);
    for (const Mark *m = first; m; m = m->next)
        if (isRedaction(m->shape) && !CGRectIsEmpty(m->shape.box)) {
            CGRect pixels = CGRectIntegral(CGContextConvertRectToDeviceSpace(ctx, m->shape.box));
            CGContextFillRect(ctx, CGContextConvertRectToUserSpace(ctx, pixels));
        }
    CGContextRestoreGState(ctx);
}
// Never sample hidden content into an adjacent blurred or pixelated region.
static CGImageRef filterSource(Surface *screen, const Mark *first) {
    for (const Mark *m = first; m; m = m->next) {
        if (!isRedaction(m->shape))
            continue;
        size_t w = CGImageGetWidth(screen->image), h = CGImageGetHeight(screen->image);
        CGContextRef ctx = bitmap(w, h);
        if (!ctx)
            return NULL;
        CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), screen->image);
        CGContextScaleCTM(ctx, w / screen->bounds.size.width, h / screen->bounds.size.height);
        CGContextTranslateCTM(ctx, -screen->bounds.origin.x, -screen->bounds.origin.y);
        redact(ctx, first);
        CGImageRef result = CGBitmapContextCreateImage(ctx);
        CGContextRelease(ctx);
        return result;
    }
    return CGImageRetain(screen->image);
}
static void privacyEffect(CGContextRef ctx, Surface *screen, Shape s, const Mark *first) {
    if (CGRectIsEmpty(s.box))
        return;
    int level = (int)round(clamp(s.privacy.strength, 0, 100) * .16);
    CGImageRef *image = &screen->effects[s.privacy.mode][level];
    if (!*image) {
        double block = 4 + level;
        size_t w = ceil(screen->bounds.size.width / block), h = ceil(screen->bounds.size.height / block);
        CGImageRef source = filterSource(screen, first);
        CGContextRef small = source ? bitmap(w, h) : NULL;
        if (small) {
            CGContextSetInterpolationQuality(small, kCGInterpolationHigh);
            CGContextDrawImage(small, CGRectMake(0, 0, w, h), source);
            if (s.privacy.mode == Blur) {
                size_t stride = CGBitmapContextGetBytesPerRow(small);
                unsigned char *data = CGBitmapContextGetData(small);
                soften(data, h, w, stride, 4);
                soften(data, w, h, 4, stride);
            }
            *image = CGBitmapContextCreateImage(small);
            CGContextRelease(small);
        }
        CGImageRelease(source);
    }
    CGContextClipToRect(ctx, s.box);
    CGContextSetInterpolationQuality(ctx, s.privacy.mode == Blur ? kCGInterpolationHigh : kCGInterpolationNone);
    if (*image)
        CGContextDrawImage(ctx, screen->bounds, *image);
    else {
        ink(ctx, 7, 1);
        CGContextFillRect(ctx, s.box);
    }
}
// Subtract all windows with nonzero winding so overlapping spotlights stay clear.
static void shadeSpotlights(CGContextRef ctx, const AnnotationScene *scene) {
    CGMutablePathRef windows = NULL;
    int dim = 0;
    for (const Mark *m = scene->first; m; m = m->next) {
        const Shape *s = &m->shape;
        if (s->tool != Spotlight || CGRectIsEmpty(s->box))
            continue;
        if (!windows) {
            windows = CGPathCreateMutable();
            dim = s->dim;
        }
        if (s->circular)
            CGPathAddEllipseInRect(windows, NULL, s->box);
        else
            CGPathAddRect(windows, NULL, s->box);
    }
    if (!windows)
        return;
    CGRect clip = CGRectIntersection(scene->crop, CGContextGetClipBoundingBox(ctx));
    if (dim && !CGRectIsEmpty(clip)) {
        CGPathRef crop = CGPathCreateWithRect(clip, NULL);
        CGPathRef shade = CGPathCreateCopyBySubtractingPath(crop, windows, false);
        CGContextSetGrayFillColor(ctx, 0, dim / 100.);
        CGContextAddPath(ctx, shade);
        CGContextFillPath(ctx);
        CGPathRelease(shade);
        CGPathRelease(crop);
    }
    CGPathRelease(windows);
}
// Sample only the lens footprint. Composite privacy at source resolution before
// enlargement so interpolation cannot reveal a redacted edge.
static void drawLens(CGContextRef ctx, Surface *screen, Shape s, const Mark *first) {
    if (!screen->image || CGRectIsEmpty(s.box))
        return;
    double zoom = fmax(1, s.zoom);
    CGRect source = CGRectInset(s.box, s.box.size.width * (1 - 1 / zoom) / 2, s.box.size.height * (1 - 1 / zoom) / 2);
    CGRect bounds = screen->bounds;
    double sx = CGImageGetWidth(screen->image) / bounds.size.width;
    double sy = CGImageGetHeight(screen->image) / bounds.size.height;
    CGRect pixels = CGRectIntegral(CGRectMake((source.origin.x - bounds.origin.x) * sx,
                                              (CGRectGetMaxY(bounds) - CGRectGetMaxY(source)) * sy,
                                              source.size.width * sx, source.size.height * sy));
    pixels =
        CGRectIntersection(pixels, CGRectMake(0, 0, CGImageGetWidth(screen->image), CGImageGetHeight(screen->image)));
    if (CGRectIsEmpty(pixels))
        return;
    CGRect sample =
        CGRectMake(bounds.origin.x + pixels.origin.x / sx, CGRectGetMaxY(bounds) - CGRectGetMaxY(pixels) / sy,
                   pixels.size.width / sx, pixels.size.height / sy);
    CGImageRef image = CGImageCreateWithImageInRect(screen->image, pixels);
    for (const Mark *m = first; image && m; m = m->next) {
        if (m->shape.tool != Pixelate || !CGRectIntersectsRect(m->shape.box, sample))
            continue;
        CGContextRef tile = bitmap(pixels.size.width, pixels.size.height);
        if (!tile) {
            CGImageRelease(image);
            return;
        }
        CGContextScaleCTM(tile, sx, sy);
        CGContextTranslateCTM(tile, -sample.origin.x, -sample.origin.y);
        CGContextDrawImage(tile, sample, image);
        CGImageRelease(image);
        for (const Mark *p = m; p; p = p->next) {
            if (p->shape.tool != Pixelate || isRedaction(p->shape) || !CGRectIntersectsRect(p->shape.box, sample))
                continue;
            CGContextSaveGState(tile);
            privacyEffect(tile, screen, p->shape, first);
            CGContextRestoreGState(tile);
        }
        redact(tile, first);
        image = CGBitmapContextCreateImage(tile);
        CGContextRelease(tile);
        break;
    }
    if (!image)
        return;
    CGContextSaveGState(ctx);
    CGContextAddEllipseInRect(ctx, s.box);
    CGContextClip(ctx);
    CGContextTranslateCTM(ctx, s.box.origin.x, s.box.origin.y);
    CGContextScaleCTM(ctx, zoom, zoom);
    CGContextTranslateCTM(ctx, -source.origin.x, -source.origin.y);
    CGContextDrawImage(ctx, sample, image);
    CGImageRelease(image);
    CGContextRestoreGState(ctx);
    CGContextSetLineWidth(ctx, 1);
    CGContextSetGrayStrokeColor(ctx, 1, .88);
    CGContextStrokeEllipseInRect(ctx, CGRectInset(s.box, .5, .5));
}
