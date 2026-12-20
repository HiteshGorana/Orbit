#pragma once
#include "screenshots/selection_geometry.h"
#include <CoreText/CoreText.h>
#include <stdbool.h>

enum { CaptureCursorSize = 25 };

static inline void paintCaptureCursor(CGContextRef ctx) {
    CGContextSaveGState(ctx);
    double center = CaptureCursorSize / 2.;
    CGContextTranslateCTM(ctx, center, center);
    CGRect disc = CGRectMake(-6.5, -6.5, 13, 13);
    CGContextSetGrayFillColor(ctx, 1, .55);
    CGContextFillEllipseInRect(ctx, disc);
    CGContextSetGrayStrokeColor(ctx, 0, .22);
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokeEllipseInRect(ctx, disc);
    for (int pass = 0; pass < 2; pass++) {
        CGContextSetGrayStrokeColor(ctx, pass ? .18 : 1, pass ? .95 : .8);
        CGContextSetLineWidth(ctx, pass ? 1 : 2);
        for (int side = -1; side <= 1; side += 2) {
            CGContextMoveToPoint(ctx, side * .5, 0);
            CGContextAddLineToPoint(ctx, side * center, 0);
            CGContextMoveToPoint(ctx, 0, side * .5);
            CGContextAddLineToPoint(ctx, 0, side * center);
        }
        CGContextStrokePath(ctx);
    }
    CGContextRestoreGState(ctx);
}

static CGPoint pointerOnGrid(CGPoint p, double scale) {
    return CGPointMake(round(p.x * scale) / scale, round(p.y * scale) / scale);
}

static bool localPointer(CGRect frame, CGPoint global, CGPoint *local) {
    if (!CGRectContainsPoint(frame, global))
        return false;
    *local = CGPointMake(global.x - frame.origin.x, global.y - frame.origin.y);
    return true;
}

// AppKit points start at the bottom left. Cursor coordinates start at the top left.
static CGSize cursorPixels(CGSize points, CGSize pixels, CGPoint pointer) {
    CGPoint p = selectionPixels(points, pixels, (CGRect){pointer, CGSizeZero}).origin;
    return CGSizeMake(clamp(p.x, 0, pixels.width - 1), clamp(pixels.height - p.y, 0, pixels.height - 1));
}

static CGRect dimensionBadge(CGRect bounds, CGRect crop, CGRect bar) {
    CGRect safe = CGRectInset(bounds, 6, 6);
    const double w = 164, h = 38, gap = 12;
    double x = CGRectGetMidX(crop) - w / 2, y = CGRectGetMidY(crop) - h / 2;
    CGRect reserved = CGRectIsEmpty(bar) ? CGRectNull : CGRectInset(bar, -gap, -gap);
    CGPoint positions[] = {
        {x, CGRectGetMaxY(crop) + gap}, {x, CGRectGetMinY(crop) - gap - h}, {CGRectGetMinX(crop) - gap - w, y},
        {CGRectGetMaxX(crop) + gap, y}, {x, CGRectGetMaxY(bar) + gap},      {x, CGRectGetMinY(bar) - gap - h},
    };
    CGRect outside = CGRectInset(crop, -gap, -gap);
    for (size_t i = 0; i < sizeof positions / sizeof *positions; i++) {
        CGRect badge = moveBox((CGRect){positions[i], {w, h}}, CGPointZero, safe);
        if (!CGRectIntersectsRect(badge, outside) && !CGRectIntersectsRect(badge, reserved))
            return badge;
    }
    // A full-screen selection leaves only the inside edges available.
    CGRect badge = moveBox(CGRectMake(x, CGRectGetMaxY(safe) - h, w, h), CGPointZero, safe);
    if (CGRectIntersectsRect(badge, reserved))
        badge.origin.y = CGRectGetMinY(safe);
    return badge;
}

static CGRect cursorBox(CGRect bounds, CGPoint p, bool selecting) {
    double w = selecting ? 116 : 48;
    double h = selecting ? 20 : 34;
    double x = p.x + 13, y = p.y - h - 5;
    if (x + w > CGRectGetMaxX(bounds))
        x = p.x - w - 13;
    if (y < 0)
        y = p.y + 6;
    return CGRectMake(x, y, w, h);
}

static void paintReadout(CGContextRef ctx, CGRect box, CGPoint pointer, CGSize values, bool selecting,
                         CFDictionaryRef attributes) {
    CGContextSaveGState(ctx);
    CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
    // Invert the backdrop under the digits. A dark halo keeps midtones legible.
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextSetRGBStrokeColor(ctx, 0, 0, 0, .75);
    CGContextSetLineWidth(ctx, 1.5);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    for (int i = 0; i < (selecting ? 1 : 2); i++) {
        CFStringRef text = selecting
                               ? CFStringCreateWithFormat(NULL, NULL, CFSTR("%.0f × %.0f"), values.width, values.height)
                               : CFStringCreateWithFormat(NULL, NULL, CFSTR("%.0f"), i ? values.height : values.width);
        CFAttributedStringRef digits = CFAttributedStringCreate(NULL, text, attributes);
        CTLineRef line = CTLineCreateWithAttributedString(digits);
        CFRelease(digits);
        double x = box.origin.x;
        if (x < pointer.x)
            x = CGRectGetMaxX(box) - ceil(CTLineGetTypographicBounds(line, NULL, NULL, NULL));
        double y = CGRectGetMaxY(box) - 14 - i * 16;
        CGContextSetBlendMode(ctx, kCGBlendModeNormal);
        CGContextSetTextDrawingMode(ctx, kCGTextStroke);
        CGContextSetTextPosition(ctx, x, y);
        CTLineDraw(line, ctx);
        CGContextSetBlendMode(ctx, kCGBlendModeDifference);
        CGContextSetTextDrawingMode(ctx, kCGTextFill);
        CGContextSetTextPosition(ctx, x, y);
        CTLineDraw(line, ctx);
        CFRelease(line);
        CFRelease(text);
    }
    CGContextRestoreGState(ctx);
}
