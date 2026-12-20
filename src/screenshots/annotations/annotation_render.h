#pragma once

// Borrow the marks and active stroke only for this draw pass.
typedef struct {
    Mark *first;
    const Mark *editing;
    CGRect crop;
    CGPathRef stroke;
    CGPoint start, lastSample;
    bool straight;
} AnnotationScene;

#include "screenshots/annotations/sketch_render.h"
#include "screenshots/annotations/line_render.h"
static CGRect markBounds(Shape s) {
    if (measuring(s))
        return CGRectInset(s.box, -80, -80); // Include offset labels on short spans.
    if (s.tool == Arrow)
        return arrowBounds(s);
    return s.angle ? textBounds(s) : s.box;
}
#include "screenshots/annotations/effects.h"
static bool drawMarker(CGContextRef ctx, Mark *mark, Shape s) {
    CGRect box = s.box;
    double d = box.size.height;
    const double *rgb = colors[s.style.color];
    if (!s.style.color)
        rgb = (const double[]){1, 95. / 255, 98. / 255};
    CGContextSetRGBFillColor(ctx, rgb[0], rgb[1], rgb[2], 1);
    if (s.markerStyle == Ring) {
        double width = d / 16;
        CGContextSetRGBStrokeColor(ctx, rgb[0], rgb[1], rgb[2], 1);
        CGContextSetLineWidth(ctx, width);
        if (!strokeSketch(ctx, mark, s, width))
            CGContextStrokeEllipseInRect(ctx, CGRectInset(box, width / 2, width / 2));
    } else if (s.markerStyle != PlainNumber) {
        if (s.markerStyle == SolidSquare)
            rounded(ctx, box, d * .22);
        else
            CGContextFillEllipseInRect(ctx, box);
        if (s.sketch) {
            double width = fmax(1.5, d / 18);
            CGContextSetRGBStrokeColor(ctx, rgb[0], rgb[1], rgb[2], 1);
            CGContextSetLineWidth(ctx, width);
            strokeSketch(ctx, mark, s, width);
        }
        double brightness = .299 * rgb[0] + .587 * rgb[1] + .114 * rgb[2];
        ink(ctx, brightness >= .6 ? 7 : 6, 1);
    }
    CFStringRef value = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d"), s.number);
    bool ok = label(ctx, value, box, d * (s.markerStyle == PlainNumber ? .9 : .65), MarkerLabel);
    CFRelease(value);
    return ok;
}
static bool paint(CGContextRef ctx, Surface *screen, Mark *mark, Shape s, const AnnotationScene *scene) {
    CGRect box = s.box;
    CGContextSaveGState(ctx);
    if (s.erased) {
        CGAffineTransform transform = eraserTransform(s);
        CGContextAddRect(ctx, CGRectInset(markBounds(s), -20, -20));
        CGPathRef holes = CGPathCreateCopyByTransformingPath(s.erased, &transform);
        CGContextAddPath(ctx, holes);
        CGPathRelease(holes);
        CGContextEOClip(ctx);
    }
    ink(ctx, s.style.color, 1);
    bool group = s.style.opacity < 100 && (s.tool == Arrow || measuring(s) || s.tool == Number || s.fill != FillNone);
    CGContextSetAlpha(ctx, s.style.opacity / 100.);
    if (group)
        CGContextBeginTransparencyLayerWithRect(ctx, CGRectInset(markBounds(s), -16, -16), NULL);
    double width = strokeWidth(s.tool, s.style.width);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    CGContextSetLineWidth(ctx, width);
    bool ok = true;
    if (s.angle)
        CGContextConcatCTM(ctx, textRotation(box, s.angle));
    switch (s.tool) {
    case Pencil:
    case Highlight: {
        if (measuring(s)) {
            ok = drawMeasurement(ctx, s, screen, scene->crop);
            break;
        }
        if (s.tool == Pencil)
            penPattern(ctx, s.pencilMode, width);
        if (scene->stroke && scene->stroke == s.path) {
            // Preview the unfinished segment without rebuilding the path on each event.
            if (scene->straight)
                CGContextMoveToPoint(ctx, scene->start.x, scene->start.y);
            else
                CGContextAddPath(ctx, s.path);
            CGContextAddLineToPoint(ctx, scene->lastSample.x, scene->lastSample.y);
        } else if (strokeSketch(ctx, mark, s, width)) {
            break;
        } else {
            CGContextSaveGState(ctx);
            CGContextConcatCTM(ctx, fitPath(s));
            CGContextAddPath(ctx, s.path);
            CGContextRestoreGState(ctx);
        }
        CGContextStrokePath(ctx);
        break;
    }
    case Arrow:
        if (s.sketch && mark)
            drawSketchArrow(ctx, mark, s, width);
        else
            drawArrow(ctx, s, width);
        break;
    case Line: {
        if (strokeSketch(ctx, mark, s, width))
            break;
        CGPathRef path = outlinePath(s);
        CGContextAddPath(ctx, path);
        CGContextStrokePath(ctx);
        CGPathRelease(path);
        break;
    }
    case Triangle:
    case Diamond:
    case SpeechBubble:
    case Star:
    case Box:
    case Oval: {
        CGPathRef clip = (s.fill != FillNone || !s.sketch || !mark) ? closedShapePath(s) : NULL;
        if (s.fill != FillNone)
            paintShapeFill(ctx, mark, s, clip, width);
        if (!strokeSketch(ctx, mark, s, width) && clip) {
            CGContextAddPath(ctx, clip);
            CGContextStrokePath(ctx);
        }
        CGPathRelease(clip);
        break;
    }
    case Magnifier:
        drawLens(ctx, screen, s, scene->first);
        break;
    case Pixelate:
        if (!isRedaction(s))
            privacyEffect(ctx, screen, s, scene->first);
        break;
    case Text:
        if (s.text)
            ok = label(ctx, s.text, box, s.textSize, s.textFormat);
        break;
    case Number:
        ok = drawMarker(ctx, mark, s);
        break;
    default:
        break;
    }
    if (group)
        CGContextEndTransparencyLayer(ctx);
    CGContextRestoreGState(ctx);
    return ok;
}
static bool renderAnnotations(CGContextRef ctx, Surface *screen, const AnnotationScene *scene, bool exporting,
                              CGRect dirty) {
    CGContextSaveGState(ctx);
    // Export already has an integral bitmap boundary. A fractional second
    // clip would blend the source back into redacted pixels on the edge.
    if (!exporting)
        CGContextClipToRect(ctx, scene->crop);
    shadeSpotlights(ctx, scene);
    bool ok = true;
    for (Mark *m = scene->first; m; m = m->next) {
        Shape s = m->shape;
        if (s.tool == Spotlight)
            continue;
        if (!s.tool || (!exporting && m == scene->editing))
            continue;
        if (!exporting && !CGRectIntersectsRect(dirty, CGRectInset(markBounds(s), -18, -18)))
            continue;
        if (!paint(ctx, screen, m, s, scene))
            ok = false;
    }
    redact(ctx, scene->first);
    CGContextRestoreGState(ctx);
    return ok;
}
