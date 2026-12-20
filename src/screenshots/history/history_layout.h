#pragma once

enum { ShotWidth = 184, ShotHeight = 150, ShotGap = 12, ShotInset = 16 };
static CGAffineTransform historyTransform;
static const CGRect previewArea = {{16, 116}, {968, 314}};
static struct {
    CGRect visible, body, title, bar, controls[HistoryControls];
    int count, actions;
    bool preview;
} historyLayout;

static CGRect historyRect(int n) { return historyLayout.controls[n]; }

// The preview and thumbnail grid share a center in local drawing coordinates.
static void layoutHistory(void) {
    int count = historyLayout.count = gallery.count;
    historyLayout.actions = gallery.selected > 1 ? 2 : gallery.selected;
    historyLayout.preview = gallery.preview;
    int cols = count <= 5 ? count : (count + 1) / 2;
    int rows = count > cols ? 2 : 1;
    double cx = CGRectGetMidX(previewArea), cy = CGRectGetMidY(previewArea);
    double w = cols * ShotWidth + (cols - 1) * ShotGap + 2 * ShotInset;
    double h = rows * ShotHeight + (rows - 1) * ShotGap + 2 * ShotInset;
    CGRect body = CGRectMake(cx - w / 2, cy - h / 2, w, h);
    if (!count)
        body = CGRectMake(cx - 130, cy - 33, 260, 66);
    else if (gallery.preview)
        body = CGRectInset(previewArea, -ShotInset, -ShotInset);
    historyLayout.body = body;
    CGRect *boxes = historyLayout.controls;
    for (int i = 0; i < count; i++) {
        int row = i / cols, cells = row ? count - cols : cols;
        double left = body.origin.x + ShotInset + (cols - cells) * (ShotWidth + ShotGap) / 2;
        boxes[i] = CGRectMake(left + i % cols * (ShotWidth + ShotGap),
                              CGRectGetMaxY(body) - ShotInset - ShotHeight - row * (ShotHeight + ShotGap), ShotWidth,
                              ShotHeight);
    }
    // A single thumbnail is narrower than the header controls.
    double headerWidth = count ? fmax(302, body.size.width) : body.size.width;
    double top = CGRectGetMaxY(body) + ShotGap, right = cx + headerWidth / 2;
    historyLayout.title = CGRectMake(cx - headerWidth / 2, top, count ? 152 : 112, 34);
    boxes[SelectAllShots] = CGRectMake(right - 138, top + 1, 88, 32);
    boxes[ExitHistory] = CGRectMake(right - 38, top + 1, 38, 32);

    double width = gallery.selected > 1 ? 454 : 310;
    CGRect bar = CGRectMake(cx - width / 2, body.origin.y - 16 - 46, width, 46);
    historyLayout.bar = bar;
    double y = bar.origin.y + 5;
    boxes[ClearShots] = CGRectMake(bar.origin.x + 8, y, 100, 36);
    boxes[TrashShots] = CGRectMake(bar.origin.x + 108, y, 36, 36);
    boxes[PreviewShots] = CGRectMake(CGRectGetMaxX(bar) - 152, y, 104, 36);
    boxes[CopyShots] = CGRectMake(CGRectGetMaxX(bar) - 44, y, 36, 36);
    for (int i = StackShots; i <= GridShots; i++)
        boxes[i] = CGRectMake(cx - 57 + (i - StackShots) * 39, y, 36, 36);

    CGRect group = CGRectUnion(body, CGRectMake(cx - headerWidth / 2, top, headerWidth, 34));
    if (gallery.selected)
        group = CGRectUnion(group, bar);
    CGRect visible = historyLayout.visible;
    double scale = fmin(1, .94 * fmin(visible.size.width / group.size.width, visible.size.height / group.size.height));
    historyTransform = CGAffineTransformMake(scale, 0, 0, scale, CGRectGetMidX(visible) - CGRectGetMidX(group) * scale,
                                             CGRectGetMidY(visible) - CGRectGetMidY(group) * scale);
}
static CGRect historyFrame(CGRect box) { return CGRectApplyAffineTransform(box, historyTransform); }
static CGPoint historyPoint(CGPoint point) {
    return CGPointApplyAffineTransform(point, CGAffineTransformInvert(historyTransform));
}

static bool historyVisible(int n) {
    if (n < ShotLimit)
        return !gallery.preview && n < gallery.count;
    if (n >= StackShots && n <= GridShots)
        return gallery.selected > 1;
    if (n == SelectAllShots)
        return gallery.count > 0;
    return n == ExitHistory || gallery.selected;
}
static CGRect fitShot(CGSize size, CGRect box) {
    double scale = fmin(box.size.width / size.width, box.size.height / size.height);
    return CGRectInset(box, (box.size.width - size.width * scale) / 2, (box.size.height - size.height * scale) / 2);
}

// Keep the short axis legible for long captures. Start at the top left.
static CGRect previewBox(CGSize size, double *offset) {
    CGRect box = fitShot(size, previewArea);
    double zoom = fmax(1, fmax(180 / box.size.width, 120 / box.size.height));
    double w = box.size.width * zoom, h = box.size.height * zoom;
    double dx = fmax(0, w - previewArea.size.width), dy = fmax(0, h - previewArea.size.height);
    *offset = fmin(fmax(dx, dy), fmax(0, *offset));
    return CGRectMake(dx ? previewArea.origin.x - *offset : CGRectGetMidX(previewArea) - w / 2,
                      dy ? CGRectGetMaxY(previewArea) - h + *offset : CGRectGetMidY(previewArea) - h / 2, w, h);
}

static int historyHit(CGPoint p) {
    for (int n = 0; n < HistoryControls; n++)
        if (historyVisible(n) && CGRectContainsPoint(historyRect(n), p))
            return n;
    return -1;
}
