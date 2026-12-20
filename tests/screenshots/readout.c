#include "screenshots/editor/readout.h"
#include <assert.h>
#include <stdio.h>

static void checkContrast(bool selecting, bool light) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, 256, 128, 8, 256 * 4, rgb,
                                             kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(rgb);
    assert(ctx);
    CGRect bounds = CGRectMake(0, 0, 256, 128);
    CGContextSetRGBFillColor(ctx, light, light, light, 1);
    CGContextFillRect(ctx, bounds);
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 14, NULL);
    CFDictionaryRef attrs = CFDictionaryCreate(
        NULL, (const void *[]){kCTFontAttributeName, kCTForegroundColorFromContextAttributeName},
        (const void *[]){font, kCFBooleanTrue}, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CGPoint p = CGPointMake(selecting ? 250 : 10, 90);
    paintReadout(ctx, cursorBox(bounds, p, selecting), p, CGSizeMake(424, 399), selecting, attrs);
    const unsigned char *data = CGBitmapContextGetData(ctx);
    size_t contrast = 0;
    for (size_t i = 0; i < 256 * 128 * 4; i += 4)
        if (light ? data[i] < 128 : data[i] > 128)
            contrast++;
    assert(contrast > 10);
    CFRelease(attrs);
    CFRelease(font);
    CGContextRelease(ctx);
}

int main(void) {
    CGRect bounds = CGRectMake(0, 0, 800, 600);
    CGRect left = CGRectMake(-800, -50, 800, 600);
    CGPoint p;
    assert(!localPointer(left, CGPointMake(0, 100), &p));
    assert(localPointer(bounds, CGPointMake(0, 100), &p));
    assert(localPointer(left, CGPointMake(-587.75, 350.5), &p));
    assert(CGPointEqualToPoint(p, CGPointMake(212.25, 400.5)));
    assert(CGPointEqualToPoint(pointerOnGrid(p, 1), CGPointMake(212, 401)));
    assert(CGPointEqualToPoint(pointerOnGrid(p, 2), CGPointMake(212.5, 400.5)));
    CGSize retina = CGSizeMake(1600, 1200);
    assert(CGSizeEqualToSize(cursorPixels(bounds.size, retina, p), CGSizeMake(425, 399)));
    assert(CGSizeEqualToSize(cursorPixels(bounds.size, retina, CGPointMake(800, 0)), CGSizeMake(1599, 1199)));
    CGRect crop = CGRectMake(10.2, 20.2, 100.2, 50.2);
    assert(CGRectEqualToRect(selectionPixels(bounds.size, retina, crop), CGRectMake(20, 40, 201, 101)));
    CGRect badge = dimensionBadge(bounds, crop, CGRectZero);
    CGRect shifted = dimensionBadge(bounds, crop, badge);
    assert(!CGRectIntersectsRect(shifted, badge) && CGRectContainsRect(bounds, shifted));
    CGRect safe = CGRectInset(bounds, 6, 6);
    CGRect corner = CGRectMake(330, 110, 470, 486);
    CGRect toolbar = CGRectMake(108, 48, 686, 44);
    badge = dimensionBadge(bounds, corner, toolbar);
    assert(CGRectContainsRect(safe, badge) && CGRectGetMaxX(badge) <= CGRectGetMinX(corner) - 12);
    assert(!CGRectIntersectsRect(badge, toolbar));
    CGRect top = CGRectMake(200, 300, 400, 300);
    badge = dimensionBadge(bounds, top, CGRectZero);
    assert(CGRectGetMaxY(badge) <= 288 && CGRectGetMidX(badge) == 400);
    CGRect wide = CGRectMake(0, 300, 800, 300);
    toolbar = CGRectMake(57, 238, 686, 44);
    badge = dimensionBadge(bounds, wide, toolbar);
    assert(CGRectContainsRect(safe, badge) && CGRectGetMaxY(badge) < CGRectGetMinY(toolbar));
    toolbar = CGRectMake(57, 550, 686, 44);
    badge = dimensionBadge(bounds, bounds, toolbar);
    assert(CGRectContainsRect(safe, badge) && !CGRectIntersectsRect(badge, toolbar));
    for (int mode = 0; mode < 2; mode++) {
        for (int i = 0; i < 8; i += 2)
            assert(CGRectContainsRect(bounds, cursorBox(bounds, handle(bounds, i), mode)));
        checkContrast(mode, false);
        checkContrast(mode, true);
    }
    puts("Cursor coordinates, selection dimensions and readout contrast passed");
    return 0;
}
