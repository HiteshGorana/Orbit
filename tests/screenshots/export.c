#include "screenshots/export/image_export.h"
#include <assert.h>

static void checkPixel(CGImageRef image, int x, int y, int channel) {
    CGContextRef ctx = bitmap(1, 1);
    assert(ctx);
    CGContextDrawImage(ctx, CGRectMake(-x, -y, CGImageGetWidth(image), CGImageGetHeight(image)), image);
    const unsigned char *pixel = CGBitmapContextGetData(ctx);
    for (int i = 0; i < 4; i++)
        assert(pixel[i] == (i == channel || i == 3 ? 255 : 0));
    CGContextRelease(ctx);
}

static void checkExport(int scale) {
    CGSize points = CGSizeMake(16, 12);
    CGRect crop = CGRectMake(2.4, 3.4, 6.2, 4.2);
    CGContextRef ctx = selectionBitmap(points, CGSizeMake(16 * scale, 12 * scale), crop);
    assert(ctx);
    CGContextSetRGBFillColor(ctx, 0, 0, 1, 1);
    CGContextFillRect(ctx, (CGRect){CGPointZero, points});
    CGContextSetRGBFillColor(ctx, 1, 0, 0, 1);
    CGContextFillRect(ctx, CGRectMake(4, 4, 1, 1));
    CGImageRef image = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    assert(image);
    CFDataRef data = encodePNG(image);
    CGImageRelease(image);
    assert(data);
    CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
    assert(source && CFEqual(CGImageSourceGetType(source), CFSTR("public.png")));
    CGImageRef decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    assert(decoded);
    int offset = scale == 1 ? 2 : 3;
    assert(CGImageGetWidth(decoded) == (scale == 1 ? 7u : 12u));
    assert(CGImageGetHeight(decoded) == (scale == 1 ? 5u : 8u));
    checkPixel(decoded, 0, 0, 2);
    checkPixel(decoded, offset, offset - scale, 0);
    checkPixel(decoded, offset + scale - 1, offset - 1, 0);
    checkPixel(decoded, offset + scale, offset - scale, 2);
    CGImageRelease(decoded);
    CFRelease(source);
    CFRelease(data);
}

int main(void) {
    checkExport(1);
    checkExport(2);
    return 0;
}
