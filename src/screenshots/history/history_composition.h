#pragma once

typedef struct {
    int count, slots[ShotLimit];
    CGRect frames[ShotLimit];
    CGSize size;
} Montage;

// Lay out from the top left, then convert to Quartz coordinates.
static Montage composeShots(const Shot *shots, const int *order, int count, int layout) {
    Montage m = {.count = count};
    int cols = layout == StackShots ? 1 : layout == SideShots ? m.count : ceil(sqrt(m.count));
    double widths[ShotLimit] = {0}, heights[ShotLimit] = {0};
    for (int i = 0; i < m.count; i++) {
        Shot s = shots[order[i]];
        if (!s.thumbnail || s.size.width < 1 || s.size.height < 1)
            return (Montage){0};
        m.slots[i] = s.slot;
        m.frames[i].size = s.size;
        widths[i % cols] = fmax(widths[i % cols], s.size.width);
        heights[i / cols] = fmax(heights[i / cols], s.size.height);
    }
    for (int i = 0; i < m.count; i++) {
        m.size.width += widths[i];
        m.size.height += heights[i];
    }
    double x = 0, y = m.size.height;
    for (int i = 0; i < m.count; i++) {
        int c = i % cols, r = i / cols;
        if (!c) {
            x = 0;
            y -= heights[r];
        }
        m.frames[i].origin = CGPointMake(x + floor((widths[c] - m.frames[i].size.width) / 2),
                                         y + floor((heights[r] - m.frames[i].size.height) / 2));
        x += widths[c];
    }
    return m;
}
static CFDataRef combinedPNG(Montage m, unsigned token) {
    if (!m.count || token != generation)
        return NULL;
    if (m.count == 1)
        return copyShotPNG(m.slots[0]);
    // Bound the output buffer and decode only one full-size source at a time.
    double zoom = fmin(1, sqrt((64. * 1024 * 1024) / (m.size.width * m.size.height)));
    CGContextRef ctx = bitmap(ceil(m.size.width * zoom), ceil(m.size.height * zoom));
    if (!ctx)
        return NULL;
    CGContextScaleCTM(ctx, zoom, zoom);
    for (int i = 0; i < m.count; i++) {
        if (token != generation) {
            CGContextRelease(ctx);
            return NULL;
        }
        CGSize size = m.frames[i].size;
        int limit = zoom < 1 ? ceil(fmax(size.width, size.height) * zoom) : 0;
        CGImageRef image = loadShot(m.slots[i], limit, &size);
        if (!image) {
            CGContextRelease(ctx);
            return NULL;
        }
        CGContextDrawImage(ctx, m.frames[i], image);
        CGImageRelease(image);
    }
    CGImageRef result = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    CFDataRef data = result ? encodePNG(result) : NULL;
    CGImageRelease(result);
    return data;
}
