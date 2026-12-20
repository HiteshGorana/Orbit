#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Pixel storage belongs to the serial frame processor while it is busy.
typedef struct {
    uint32_t *pixels;
    CGContextRef viewport;
    size_t width, height, length, capacity;
    bool horizontal, reverse, grown, unmatched;
} ScrollPixels;

// Compare only points that changed substantially at rest. Uniform backgrounds
// and stationary chrome cannot vote for motion. Spread probes across the crop.
typedef struct {
    int x, y;
    uint32_t color;
} ScrollProbe;
static int scrollDelta(uint32_t a, uint32_t b) {
    return abs((int)(a & 255) - (int)(b & 255)) + abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) +
           abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255));
}
static size_t scrollStride(const ScrollPixels *p) { return p->horizontal ? p->capacity : p->width; }
static uint32_t *scrollOrigin(const ScrollPixels *p) {
    size_t gap = p->reverse ? p->capacity - p->length : 0;
    return p->pixels + (p->horizontal ? gap : gap * p->width);
}
// Lock to the first unique displacement. Repeated patterns and reversals
// must not grow the output or overwrite already captured content.
static size_t scrollOffset(const ScrollPixels *p, const uint32_t *frame, bool *horizontal, bool *reverse) {
    size_t w = p->width, h = p->height, stride = scrollStride(p);
    const uint32_t *old = scrollOrigin(p);
    if (!p->reverse)
        old += p->horizontal ? p->length - w : (p->length - h) * stride;
    ScrollProbe probes[1024], grid[1024];
    int count = 0, mx = w / 16, my = h / 16;
    for (int i = 0; i < 1024; i++) {
        // Permute cells so the first few probes cover both axes.
        int cell = (i * 397) & 1023, x = cell % 32, y = cell / 32;
        int row = my + (h - 2 * my) * (32 * y + ((13 * x + 7 * y) & 31)) / 1024;
        int col = mx + (w - 2 * mx) * (32 * x + ((11 * y + 3 * x) & 31)) / 1024;
        uint32_t color = frame[row * w + col];
        grid[i] = (ScrollProbe){col, row, color};
        if (scrollDelta(old[row * stride + col], color) >= 24)
            probes[count++] = grid[i];
    }
    if (count < 12)
        return 0;

    // A single animated widget or blinking caret cannot establish direction.
    int contrast = 0, spread = 0;
    for (int i = 1; i < count; i++) {
        contrast += scrollDelta(probes[0].color, probes[i].color) >= 24;
        spread += abs(probes[i].x - probes[0].x) > (int)w / 5 || abs(probes[i].y - probes[0].y) > (int)h / 5;
    }
    if (spread < 4)
        return 0;
    if (contrast < 4)
        return SIZE_MAX;

    // Scores are per thousand changed samples. Require 75% agreement
    // after penalizing disagreement across the full overlap.
    int best = 749, second = 0;
    size_t match = SIZE_MAX;
    for (int axis = 0; axis < 2; axis++) {
        if (p->grown && axis != p->horizontal)
            continue;
        for (int sign = 1; sign >= -1; sign -= 2) {
            if (p->grown && (sign < 0) != p->reverse)
                continue;
            for (int d = 1; (size_t)d <= (axis ? w : h) * 3 / 4; d++) {
                int dx = axis ? sign * d : 0, dy = axis ? 0 : sign * d;
                int hits = 0, total = 0;
                for (int i = 0; i < count; i++) {
                    int x = probes[i].x + dx, y = probes[i].y + dy;
                    if (x < mx || y < my || x >= (int)w - mx || y >= (int)h - my)
                        continue;
                    hits += scrollDelta(old[y * stride + x], probes[i].color) <= 9;
                    // Screen every pixel offset cheaply before full scoring.
                    // Skipping offsets loses thin text and sharp page edges.
                    total++;
                    if ((total == 4 && !hits) || (total == 12 && hits < 6))
                        break;
                }
                if (total < 12 || total * 12 < count)
                    continue;
                int score = hits * 1000 / total;
                if (score < 750)
                    continue;
                // Repeated lines may agree on moving pixels alone. Validate
                // promising shifts against unchanged regions as well.
                int errors = 0, samples = 0;
                for (int i = 0; i < 1024; i++) {
                    int x = grid[i].x + dx, y = grid[i].y + dy;
                    if (x < mx || y < my || x >= (int)w - mx || y >= (int)h - my)
                        continue;
                    errors += scrollDelta(old[y * stride + x], grid[i].color) > 9;
                    samples++;
                }
                if (!samples || errors * 6 > samples)
                    continue;
                score -= errors * 1000 / samples;
                if (score == 1000 && best == 1000)
                    return SIZE_MAX; // Two perfect matches are ambiguous.
                if (score <= best) {
                    if (score > second)
                        second = score;
                    continue;
                }
                second = match == SIZE_MAX ? 0 : best;
                best = score;
                match = d;
                *horizontal = axis;
                *reverse = sign < 0;
            }
        }
    }
    return best < 1000 && best - second < 20 ? SIZE_MAX : match;
}
static bool extendScroll(ScrollPixels *p, const uint32_t *frame, size_t added, bool horizontal, bool reverse) {
    size_t w = p->width, h = p->height;
    size_t breadth = horizontal ? h : w;
    size_t old = p->grown ? p->length : p->pixels ? (horizontal ? w : h) : 0;
    size_t length = old + added, limit = fmin(65535, 32000000 / breadth);
    if (length > limit)
        return false;
    // Reserve extra room on the growing edge. Only repack rows when the
    // capacity changes, even when scrolling to the left.
    if (!p->grown || length > p->capacity) {
        size_t capacity = fmin(limit, fmax(length, old + old / 2));
        uint32_t *pixels = NULL;
        if (!horizontal && !reverse && p->pixels && (!p->grown || (!p->horizontal && !p->reverse))) {
            pixels = realloc(p->pixels, capacity * breadth * sizeof *pixels);
            if (!pixels)
                return false;
        } else {
            pixels = malloc(capacity * breadth * sizeof *pixels);
            if (!pixels)
                return false;
            if (old) {
                size_t gap = reverse ? capacity - old : 0;
                if (horizontal) {
                    for (size_t y = 0; y < h; y++)
                        memcpy(pixels + y * capacity + gap, scrollOrigin(p) + y * scrollStride(p), old * 4);
                } else
                    memcpy(pixels + gap * w, scrollOrigin(p), old * w * 4);
            }
            free(p->pixels);
        }
        p->pixels = pixels;
        p->capacity = capacity;
    }
    p->horizontal = horizontal;
    p->reverse = reverse;
    p->grown = old != 0;
    p->length = length;
    // Join halfway through the overlap. Replace the previous trailing
    // footer (or leading header in reverse) with newly exposed content.
    size_t overlap = old ? ((horizontal ? w : h) - added) / 2 : 0;
    size_t offset = reverse ? 0 : old - overlap;
    added += overlap;
    if (horizontal) {
        for (size_t y = 0; y < h; y++)
            memcpy(scrollOrigin(p) + y * scrollStride(p) + offset, frame + y * w + (reverse ? 0 : w - added),
                   added * 4);
    } else
        memcpy(scrollOrigin(p) + offset * w, frame + (reverse ? 0 : h - added) * w, added * w * 4);
    return true;
}
static bool matchScrollFrame(ScrollPixels *p) {
    size_t h = p->height;
    uint32_t *frame = CGBitmapContextGetData(p->viewport);
    bool horizontal = false, reverse = false;
    size_t added = p->pixels ? scrollOffset(p, frame, &horizontal, &reverse) : h;
    if (added == SIZE_MAX) {
        p->unmatched = true;
        return true;
    }
    bool ok = !added || extendScroll(p, frame, added, horizontal, reverse);
    if (ok)
        p->unmatched = false;
    return ok;
}
static bool prepareScroll(ScrollPixels *p) {
    size_t w = p->width, h = p->height;
    if (!w || !h || w > 32000000 / h || h > 65535 || w > 65535)
        return false;
    p->length = h;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    p->viewport = CGBitmapContextCreate(NULL, w, h, 8, w * 4, space, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    return p->viewport != NULL;
}
