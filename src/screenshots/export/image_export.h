#pragma once
#include "screenshots/selection_geometry.h"
#include <ImageIO/ImageIO.h>
#include <stdbool.h>

static CGContextRef bitmap(size_t width, size_t height) {
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(NULL, width, height, 8, 0, space, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    return ctx;
}

// Draw in display points while covering the entire rounded pixel rectangle.
static CGContextRef selectionBitmap(CGSize points, CGSize source, CGRect crop) {
    CGRect pixels = selectionPixels(points, source, crop);
    CGContextRef ctx = bitmap(pixels.size.width, pixels.size.height);
    if (!ctx)
        return NULL;
    CGContextTranslateCTM(ctx, -pixels.origin.x, -pixels.origin.y);
    CGContextScaleCTM(ctx, source.width / points.width, source.height / points.height);
    return ctx;
}

static CFDataRef encodePNG(CGImageRef image) {
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef dest = CGImageDestinationCreateWithData(data, CFSTR("public.png"), 1, NULL);
    if (dest) {
        CGImageDestinationAddImage(dest, image, NULL);
        bool ok = CGImageDestinationFinalize(dest);
        CFRelease(dest);
        if (ok)
            return data;
    }
    CFRelease(data);
    return NULL;
}
