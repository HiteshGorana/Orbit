#include "screenshots/editor/crop.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    CGRect display = CGRectMake(0, 0, 800, 600);
    CGRect original = CGRectMake(100, 100, 525, 300);
    CGRect square = fitCrop(original, cropRatio(1, original));
    assert(CGRectEqualToRect(square, CGRectMake(212.5, 100, 300, 300)));
    assert(cropRatio(RatioCount - 1, original) == 1.75);
    assert(CGRectIsNull(fitCrop(CGRectMake(0, 0, 3, 3), 16. / 9)));
    assert(
        CGRectEqualToRect(resizeCrop(original, 5, CGPointMake(300, 50), display, 0), CGRectMake(100, 100, 200, 300)));
    // At either anchor axis the original corner must stay on its side,
    // even when the anchor has no room beyond the display edge.
    for (int i = 0; i < 8; i += 2) {
        CGPoint anchor = handle(square, (i + 4) % 8);
        CGPoint corner = handle(square, i);
        for (int edge = 0; edge < 2; edge++) {
            CGRect bounds = edge ? square : display;
            CGPoint vertical = CGPointMake(anchor.x, corner.y);
            CGPoint horizontal = CGPointMake(corner.x, anchor.y);
            assert(CGRectEqualToRect(resizeCrop(square, i, vertical, bounds, 1), square));
            assert(CGRectEqualToRect(resizeCrop(square, i, horizontal, bounds, 1), square));
        }
    }
    for (int i = 0; i < 8; i++) {
        CGRect box = resizeCrop(square, i, CGPointMake(400, 320), display, 1);
        assert(box.size.width == box.size.height && CGRectContainsRect(display, box));
        assert(CGPointEqualToPoint(handle(box, (i + 4) % 8), handle(square, (i + 4) % 8)));
    }
    puts("Crop geometry passed");
    return 0;
}
