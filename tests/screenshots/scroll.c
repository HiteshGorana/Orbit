#include "screenshots/scrolling/scroll_stitch.h"
#include <assert.h>
#include <stdio.h>

static uint32_t pixel(size_t x, size_t y) { return 0xff000000u | ((x * 375827u + y * 17239u) & 0xffffffu); }

static void checkDirection(bool horizontal, bool reverse) {
    ScrollPixels p = {.width = 127, .height = 93};
    assert(prepareScroll(&p));
    uint32_t *frame = CGBitmapContextGetData(p.viewport);
    // Pause, backtrack, then resume far enough to force a buffer expansion.
    const int positions[] = {0, 31, 31, 0, 62, 93};
    int furthest = 0;
    for (size_t i = 0; i < sizeof positions / sizeof positions[0]; i++) {
        int pos = positions[i];
        int start = reverse ? 93 - pos : pos;
        for (size_t y = 0; y < p.height; y++)
            for (size_t x = 0; x < p.width; x++)
                frame[y * p.width + x] = pixel(x + (horizontal ? start : 0), y + (horizontal ? 0 : start));
        assert(matchScrollFrame(&p));
        assert(p.unmatched == (pos < furthest));
        if (pos > furthest)
            furthest = pos;
        if (furthest)
            assert(p.horizontal == horizontal && p.reverse == reverse);
        assert(p.length == (p.horizontal ? p.width : p.height) + furthest);
        start = reverse ? 93 - furthest : 0;
        for (size_t y = 0; y < (p.horizontal ? p.height : p.length); y++)
            for (size_t x = 0; x < (p.horizontal ? p.length : p.width); x++)
                assert(scrollOrigin(&p)[y * scrollStride(&p) + x] ==
                       pixel(x + (horizontal ? start : 0), y + (horizontal ? 0 : start)));
    }
    CGContextRelease(p.viewport);
    free(p.pixels);
}

int main(void) {
    assert(!prepareScroll(&(ScrollPixels){.width = 65536, .height = 1}));
    assert(!prepareScroll(&(ScrollPixels){.width = 8000, .height = 4001}));
    for (int i = 0; i < 4; i++)
        checkDirection(i & 1, i & 2);
    puts("Scroll stitching passed");
    return 0;
}
