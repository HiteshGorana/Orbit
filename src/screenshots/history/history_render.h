#pragma once

static id historyGlass(id root, CGRect box, double radius) {
    id glass = makeGlass(root, historyFrame(box), radius * historyTransform.a, true);
    ONE(void, glass, "setBlendingMode:", long, 0); // Live desktop behind the transparent window.
    return glass;
}
static void syncHistory(void) {
    ONE(void, editor.history.bar, "setFrame:", CGRect, historyFrame(historyLayout.bar));
    ONE(void, editor.history.select, "setFrame:", CGRect, historyFrame(historyRect(SelectAllShots)));
    ONE(void, editor.history.bar, "setHidden:", BOOL, !gallery.selected);
    ONE(void, editor.history.copy, "setFrame:", CGRect, historyFrame(historyRect(CopyShots)));
    ONE(void, editor.history.copy, "setHidden:", BOOL, !gallery.selected);
    ONE(void, editor.history.select, "setHidden:", BOOL, !gallery.count);
    ONE(void, editor.history.header, "setFrame:", CGRect, historyFrame(historyLayout.title));
    CGRect close = historyFrame(historyRect(ExitHistory));
    ONE(void, editor.history.close, "setFrame:", CGRect, close);
    ONE(void, editor.history.exit, "setFrame:", CGRect, close);
    ONE(void, editor.history.body, "setFrame:", CGRect, historyFrame(historyLayout.body));
}
static id historySymbol(id view, int control, int tool) {
    id icon = imageView(view, historyFrame(historyRect(control)), tools[tool].tip, 0);
    ONE(void, icon, "setImage:", id, toolSymbol(icon, tools[tool].symbol, tools[tool].tip, 16 * historyTransform.a));
    return icon;
}
static void installHistory(id window, id view) {
    id root = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, editor.active->bounds);
    ONE(void, window, "setContentView:", id, root);
    editor.history.body = historyGlass(root, CGRectZero, 16);
    ONE(void, editor.history.body, "setAlphaValue:", double, .72);
    editor.history.header = historyGlass(root, historyLayout.title, 17);
    editor.history.select = historyGlass(root, historyRect(SelectAllShots), 16);
    editor.history.close = historyGlass(root, historyRect(ExitHistory), 16);
    editor.history.bar = historyGlass(root, CGRectZero, 22);
    ONE(void, root, "addSubview:", id, view);
    editor.history.exit = historySymbol(view, ExitHistory, Close);
    editor.history.copy = historySymbol(view, CopyShots, Copy);
    syncHistory();
    MSG(void, root, "release");
}
static void invalidateHistory(int n) {
    if (n < 0)
        return;
    CGRect box = historyFrame(historyRect(n));
    ONE(void, editor.active->view, "setNeedsDisplayInRect:", CGRect, CGRectInset(box, -2, -2));
}
static void drawShot(CGContextRef ctx, int i) {
    CGRect box = historyRect(i);
    int rank = shotRank(i);
    CGPathRef path = CGPathCreateWithRoundedRect(box, 10, 10, NULL);
    CGContextSaveGState(ctx);
    CGContextAddPath(ctx, path);
    CGContextClip(ctx);
    uiInk(ctx, .08);
    CGContextFillRect(ctx, box);
    CGImageRef thumb = gallery.shots[i].thumbnail;
    if (thumb) {
        double w = CGImageGetWidth(thumb), h = CGImageGetHeight(thumb);
        double zoom = fmax(box.size.width / w, box.size.height / h);
        CGContextDrawImage(
            ctx, CGRectMake(CGRectGetMidX(box) - w * zoom / 2, CGRectGetMidY(box) - h * zoom / 2, w * zoom, h * zoom),
            thumb);
    }
    if (thumb && editor.hover == i && !gallery.peek) {
        Shot shot = gallery.shots[i];
        struct tm local;
        if (localtime_r(&shot.time.tv_sec, &local)) {
            CGRect strip = CGRectMake(box.origin.x, box.origin.y, box.size.width, 25);
            ink(ctx, 7, .72);
            CGContextFillRect(ctx, strip);
            ink(ctx, 6, 1);
            CFStringRef info = CFStringCreateWithFormat(NULL, NULL, CFSTR("%.0f × %.0f  ·  %02d:%02d"), shot.size.width,
                                                        shot.size.height, local.tm_hour, local.tm_min);
            label(ctx, info, strip, 12, CenterLabel);
            CFRelease(info);
        }
    }
    if (gallery.peek && gallery.peek != i + 1) {
        ink(ctx, 7, .32);
        CGContextFillRect(ctx, box);
    }
    CGContextRestoreGState(ctx);
    CGContextSetLineWidth(ctx, rank || gallery.peek == i + 1 ? 1.5 : .75);
    if (rank)
        CGContextSetRGBStrokeColor(ctx, .16, .72, 1, 1);
    else
        uiInk(ctx, gallery.peek == i + 1 || editor.hover == i ? .85 : .18);
    CGContextAddPath(ctx, path);
    CGContextStrokePath(ctx);
    CGPathRelease(path);
    if (rank) {
        CGRect badge = CGRectMake(CGRectGetMaxX(box) - 28, CGRectGetMaxY(box) - 28, 22, 22);
        CGContextSetRGBFillColor(ctx, 0, .48, 1, 1);
        CGContextFillEllipseInRect(ctx, badge);
        ink(ctx, 6, 1);
        CFStringRef text = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d"), rank);
        label(ctx, text, badge, 12, MarkerLabel);
        CFRelease(text);
    }
}
static void drawHistoryControl(CGContextRef ctx, int n) {
    CGRect box = historyRect(n);
    bool active = gallery.layout == n || (n == PreviewShots && gallery.preview);
    if (active || (editor.hover == n && (n != ClearShots || gallery.selected))) {
        if (active)
            CGContextSetFillColorWithColor(ctx, MSG(CGColorRef, activeSelectionColor(), "CGColor"));
        else
            uiInk(ctx, .09);
        rounded(ctx, CGRectInset(box, 1, 2), 8);
    }
    CGContextSetLineWidth(ctx, 1.4);
    uiInk(ctx, .96);
    double x = CGRectGetMidX(box), y = CGRectGetMidY(box);
    switch (n) {
    case SelectAllShots:
        label(ctx, gallery.selected == gallery.count ? CFSTR("Deselect") : CFSTR("Select All"), box, 15, CenterLabel);
        break;
    case ClearShots: {
        CFStringRef status = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d selected"), gallery.selected);
        label(ctx, editor.hover == n && gallery.selected ? CFSTR("Deselect") : status, box, 15, CenterLabel);
        CFRelease(status);
        break;
    }
    case TrashShots:
        line(ctx, x - 8, y + 6, x + 8, y + 6);
        line(ctx, x - 3, y + 8, x + 3, y + 8);
        CGContextMoveToPoint(ctx, x - 6, y + 6);
        CGContextAddLineToPoint(ctx, x - 5, y - 8);
        CGContextAddLineToPoint(ctx, x + 5, y - 8);
        CGContextAddLineToPoint(ctx, x + 6, y + 6);
        CGContextStrokePath(ctx);
        break;
    case ExitHistory:
    case CopyShots:
        break; // Native toolbar symbols.
    case PreviewShots:
        label(ctx, CFSTR("Preview"), CGRectOffset(box, 14, 0), 15, CenterLabel);
        x -= 29;
        CGContextMoveToPoint(ctx, x - 11, y);
        CGContextAddCurveToPoint(ctx, x - 5, y + 9, x + 5, y + 9, x + 11, y);
        CGContextAddCurveToPoint(ctx, x + 5, y - 9, x - 5, y - 9, x - 11, y);
        CGContextStrokePath(ctx);
        CGContextStrokeEllipseInRect(ctx, CGRectMake(x - 3, y - 3, 6, 6));
        break;
    default:
        for (int row = 0; row <= (n != SideShots); row++)
            for (int col = 0; col <= (n != StackShots); col++) {
                CGRect cell =
                    CGRectMake(x - 10 + col * 12, y - 8 + row * 10, n == StackShots ? 20 : 8, n == SideShots ? 16 : 6);
                CGPathRef path = CGPathCreateWithRoundedRect(cell, 1.5, 1.5, NULL);
                CGContextAddPath(ctx, path);
                CGContextStrokePath(ctx);
                CGPathRelease(path);
            }
    }
}
static void drawPeek(CGContextRef ctx) {
    CGImageRef image = gallery.enlarged ? gallery.enlarged : gallery.shots[gallery.peek - 1].thumbnail;
    if (!image)
        return;
    CGRect box = fitShot(CGSizeMake(CGImageGetWidth(image), CGImageGetHeight(image)), CGRectMake(270, 100, 460, 290));
    double radius = fmin(14, fmin(box.size.width, box.size.height) / 2);
    CGPathRef path = CGPathCreateWithRoundedRect(box, radius, radius, NULL);
    CGContextSaveGState(ctx);
    CGContextSetShadow(ctx, CGSizeMake(0, -5), 18);
    ink(ctx, 7, .85);
    CGContextAddPath(ctx, path);
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);
    CGContextSaveGState(ctx);
    CGContextAddPath(ctx, path);
    CGContextClip(ctx);
    CGContextDrawImage(ctx, box, image);
    CGContextRestoreGState(ctx);
    CGPathRelease(path);
    CGRect hint = CGRectMake(426, box.origin.y + (box.size.height < 48 ? -32 : 6), 148, 28);
    ink(ctx, 7, .82);
    rounded(ctx, hint, 12);
    ink(ctx, 6, 1);
    label(ctx, CFSTR("Release Space to close"), hint, 11, CenterLabel);
}
static void drawHistory(CGContextRef ctx) {
    CGContextClearRect(ctx, editor.active->bounds);
    CGContextSetRGBFillColor(ctx, 0, 0, 0, .34);
    CGContextFillRect(ctx, editor.active->bounds);
    CGContextConcatCTM(ctx, historyTransform);
    CGRect dirty = CGContextGetClipBoundingBox(ctx);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (gallery.selected && CGRectIntersectsRect(dirty, historyLayout.bar)) {
        double y = CGRectGetMidY(historyLayout.bar);
        uiInk(ctx, .24);
        CGContextSetLineWidth(ctx, .75);
        double x = CGRectGetMaxX(historyRect(TrashShots)) + 11;
        line(ctx, x, y - 10, x, y + 10);
        if (gallery.selected > 1)
            line(ctx, 565, y - 10, 565, y + 10);
    }
    CGRect title = historyLayout.title;
    if (CGRectIntersectsRect(dirty, title) || gallery.busy || gallery.error) {
        ONE(void, editor.icon, "drawInRect:", CGRect, CGRectMake(title.origin.x + 12, title.origin.y + 8, 18, 18));
        uiInk(ctx, .95);
        label(ctx, CFSTR("History"), CGRectMake(title.origin.x + 33, title.origin.y, 58, 34), 14, CenterLabel);
        if (gallery.count) {
            CFStringRef count = CFStringCreateWithFormat(NULL, NULL, CFSTR("· %d/%d"), gallery.count, ShotLimit);
            CGContextSetFillColorWithColor(ctx, MSG(CGColorRef, GET(CLS("NSColor"), "systemBlueColor"), "CGColor"));
            label(ctx, count, CGRectMake(title.origin.x + 88, title.origin.y, 56, 34), 14, CenterLabel);
            CFRelease(count);
        }
        if (gallery.busy || gallery.error) {
            CGRect status = CGRectMake(300, CGRectGetMaxY(title) + 5, 400, 34);
            panelFill(ctx, status, 17);
            uiInk(ctx, .95);
            label(ctx, gallery.busy ? CFSTR("Copying…") : gallery.error, status, 13, CenterLabel);
        }
    }
    if (!gallery.count && !gallery.error) {
        uiInk(ctx, .95);
        label(ctx, CFSTR("No screenshots yet"), CGRectMake(300, 253, 400, 40), 16, CenterLabel);
    }
    if (gallery.preview) {
        Montage m = montage();
        if (m.count) {
            double offset = gallery.scroll;
            CGRect box = previewBox(m.size, &offset);
            CGContextSaveGState(ctx);
            CGContextClipToRect(ctx, previewArea);
            CGContextTranslateCTM(ctx, box.origin.x, box.origin.y);
            double zoom = box.size.width / m.size.width;
            CGContextScaleCTM(ctx, zoom, zoom);
            for (int i = 0; i < m.count; i++)
                CGContextDrawImage(ctx, m.frames[i], gallery.shots[gallery.order[i]].thumbnail);
            CGContextRestoreGState(ctx);
        }
    } else
        for (int i = 0; i < gallery.count; i++)
            if (CGRectIntersectsRect(dirty, CGRectInset(historyRect(i), -2, -2)))
                drawShot(ctx, i);
    for (int n = ShotLimit; n < HistoryControls; n++)
        if (historyVisible(n) && CGRectIntersectsRect(dirty, historyRect(n)))
            drawHistoryControl(ctx, n);
    if (gallery.peek)
        drawPeek(ctx);
}
