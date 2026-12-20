#pragma once

// Keep AppKit's full hit area and tracking geometry. Only the visible thumb is narrower.
static void clipDrawScrollKnob(id self, SEL cmd) {
    (void)cmd;
    enum { Knob = 2 };
    CGRect knob;
#ifdef __x86_64__
    ((void (*)(CGRect *, id, SEL, long))objc_msgSend_stret)(&knob, self, sel_registerName("rectForPart:"), Knob);
#else
    knob = ONE(CGRect, self, "rectForPart:", long, Knob);
#endif
    if (CGRectIsEmpty(knob))
        return;
    double width = 5;
    knob.origin.x = round(CGRectGetMidX(knob) - width / 2);
    knob.size.width = width;
    MSG(void, uiInkColor(.36), "setFill");
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), knob, width / 2,
        width / 2);
    MSG(void, path, "fill");
}

static void clipDrawScrollTrack(id self, SEL cmd, CGRect slot, BOOL highlight) {
    // Leave the panel material visible through the track.
    (void)self;
    (void)cmd;
    (void)slot;
    (void)highlight;
}

static void clipListDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    CGRect bounds = rect(self, "bounds");
    id accent = GET(CLS("NSColor"), "systemBlueColor");

    clipEnsureAttrs();
    if (clip.filteredCount == 0) {
        const char *msg = clip.count == 0 ? "Clipboard history is empty" : "No matching items";
        id ns = STR(msg);
        CGSize sz = ONE(CGSize, ns, "sizeWithAttributes:", id, clip.emptyAttrs);
        CGRect mr = CGRectMake((bounds.size.width - sz.width) * 0.5, (bounds.size.height - sz.height) * 0.5,
                               sz.width + 2, sz.height + 2);
        clipDrawText(msg, mr, clip.emptyAttrs, false);
        return;
    }

    if (clip.preview) {
        int idx = clip.filtered[clip.selected];
        ClipItem *it = &clip.items[idx];
        historyRequestImages(it);
        CGRect pr = CGRectInset(bounds, 10, 8);
        id bg = ONE(id, GET(CLS("NSColor"), "quaternaryLabelColor"), "colorWithAlphaComponent:", double, 0.16);
        MSG(void, bg, "setFill");
        id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pr, 8., 8.);
        MSG(void, path, "fill");
        if (it->kind == ClipKindImage && it->thumb) {
            CGSize sz = it->imageSize;
            CGRect ir = CGRectInset(pr, 10, 10);
            double scale = fmin(ir.size.width / fmax(sz.width, 1.), ir.size.height / fmax(sz.height, 1.));
            if (scale > 1.)
                scale = 1.;
            double w = sz.width * scale, h = sz.height * scale;
            CGRect dst =
                CGRectMake(ir.origin.x + (ir.size.width - w) * 0.5, ir.origin.y + (ir.size.height - h) * 0.5, w, h);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->thumb, sel_registerName("drawInRect:fromRect:operation:fraction:"), dst, CGRectZero, 2, 1.0);
        } else if (it->text) {
            char buf[ClipPreviewMax + 1];
            size_t n = clipUtf8Trim(it->text, it->textLen, ClipPreviewMax);
            memcpy(buf, it->text, n);
            buf[n] = '\0';
            clipDrawText(buf, CGRectInset(pr, 10, 10), clip.previewAttrs, true);
        }
        return;
    }

    if (clip.filteredCount > ClipVisibleRows)
        bounds.size.width -= rect(clip.scroller, "frame").size.width;
    time_t now = time(NULL);
    id focusBg = ONE(id, accent, "colorWithAlphaComponent:", double, .18);
    id markedBg = clip.marked ? ONE(id, accent, "colorWithAlphaComponent:", double, .065) : NULL;
    id hoverBg = uiInkColor(0.045);
    id thumbBorder = uiInkColor(0.10);
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");

    for (int row = 0; row < ClipVisibleRows; row++) {
        int fi = clip.scrollOffset + row;
        if (fi >= clip.filteredCount)
            break;
        ClipItem *it = &clip.items[clip.filtered[fi]];
        historyRequestImages(it);
        double y = bounds.size.height - 4 - (row + 1) * ClipRowH;
        CGRect rr = CGRectMake(8, y + 2, bounds.size.width - 16, ClipRowH - 4);
        int order = clipMarkIndex(it->id);
        id bg = fi == clip.selected ? focusBg : order >= 0 ? markedBg : fi == clip.hoverRow ? hoverBg : NULL;
        if (bg) {
            MSG(void, bg, "setFill");
            id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), rr, 6.5, 6.5);
            MSG(void, path, "fill");
        }

        double midY = y + ClipRowH * 0.5;
        double iconCenterX = 27;
        if (it->kind == ClipKindImage && it->thumb) {
            CGRect tr = CGRectMake(iconCenterX - 11, midY - 11, 22, 22);
            id clipPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), tr, 5., 5.);
            CGContextSaveGState(ctx);
            MSG(void, clipPath, "addClip");
            CGSize sz = it->imageSize;
            double scale = fmax(tr.size.width / fmax(sz.width, 1.), tr.size.height / fmax(sz.height, 1.));
            double dw = sz.width * scale, dh = sz.height * scale;
            CGRect dst =
                CGRectMake(tr.origin.x + (tr.size.width - dw) * 0.5, tr.origin.y + (tr.size.height - dh) * 0.5, dw, dh);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->thumb, sel_registerName("drawInRect:fromRect:operation:fraction:"), dst, CGRectZero, 2, 1.0);
            CGContextRestoreGState(ctx);
            MSG(void, thumbBorder, "setStroke");
            ONE(void, clipPath, "setLineWidth:", double, 0.5);
            MSG(void, clipPath, "stroke");
        } else if (it->kind == ClipKindMulti && it->thumb) {
            // Draw two slightly offset native icons so folders stack as folders and files as documents.
            id back = it->thumb2 ? it->thumb2 : it->thumb;
            CGRect br = CGRectMake(iconCenterX - 11, midY - 7, 17, 17);
            CGRect fr = CGRectMake(iconCenterX - 6, midY - 11, 17, 17);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                back, sel_registerName("drawInRect:fromRect:operation:fraction:"), br, CGRectZero, 2, 0.86);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->thumb, sel_registerName("drawInRect:fromRect:operation:fraction:"), fr, CGRectZero, 2, 1.0);
        } else if ((it->kind == ClipKindFile || it->kind == ClipKindDir) && it->thumb) {
            CGRect fr = CGRectMake(iconCenterX - 11, midY - 11, 22, 22);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->thumb, sel_registerName("drawInRect:fromRect:operation:fraction:"), fr, CGRectZero, 2, 1.0);
        } else {
            int k = (it->kind >= 0 && it->kind < ClipKindCount) ? it->kind : ClipKindText;
            id sym = clip.kindIcons[k];
            if (sym) {
                id tinted = ONE(id, sym, "imageWithSymbolConfiguration:", id,
                                ONE(id, CLS("NSImageSymbolConfiguration"), "configurationWithHierarchicalColor:", id,
                                    uiInkColor(0.68)));
                id drawImg = tinted ? tinted : sym;
                CGSize ssz = MSG(CGSize, drawImg, "size");
                CGRect sr = CGRectMake(iconCenterX - ssz.width * 0.5, midY - ssz.height * 0.5, ssz.width, ssz.height);
                ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                    drawImg, sel_registerName("drawInRect:fromRect:operation:fraction:"), sr, CGRectZero, 2, 1.0);
            }
        }

        if (order >= 0) {
            // Keep the thumbnail visible and leave room for two-digit selection order.
            char badge[12];
            snprintf(badge, sizeof badge, "%d", order + 1);
            double cx = iconCenterX + 8, cy = midY - 7;
            CGRect dot = CGRectMake(cx - 6.5, cy - 6.5, 13, 13);
            CGContextSaveGState(ctx);
            MSG(void, GET(CLS("NSColor"), "windowBackgroundColor"), "setFill");
            CGContextFillEllipseInRect(ctx, dot);
            MSG(void, ONE(id, accent, "colorWithAlphaComponent:", double, .65), "setStroke");
            CGContextSetLineWidth(ctx, .75);
            CGContextStrokeEllipseInRect(ctx, dot);
            CGContextRestoreGState(ctx);
            CGSize size = ONE(CGSize, STR(badge), "sizeWithAttributes:", id, clip.badgeAttrs);
            clipDrawText(badge, CGRectMake(cx - size.width / 2, cy - size.height / 2, size.width + 1, size.height + 1),
                         clip.badgeAttrs, false);
        }

        double contentX = 48;

        // Fixed-width metadata columns so app icons, tags, and timestamps align across all rows.
        char age[16];
        clipFormatAge(now, it->timestamp, age, sizeof age);
        double ageW = 32;
        double ageX = bounds.size.width - 14 - ageW;
        CGSize ageSz = ONE(CGSize, STR(age), "sizeWithAttributes:", id, clip.metaAttrs);
        clipDrawText(
            age, CGRectMake(ageX + (ageW - ageSz.width), midY - ageSz.height * 0.5, ageSz.width + 2, ageSz.height + 1),
            clip.metaAttrs, false);

        int tk = (it->kind >= 0 && it->kind < ClipKindCount) ? it->kind : ClipKindText;
        const char *tag = clipKindTag(tk);
        CGSize tagSz = ONE(CGSize, STR(tag), "sizeWithAttributes:", id, clip.tagAttrs[tk]);
        double tagW = 44;
        double tagH = 16;
        double tagX = ageX - 8 - tagW;
        CGRect tagRect = CGRectMake(tagX, midY - tagH * 0.5, tagW, tagH);
        MSG(void, clipTagBg(tk), "setFill");
        id tagPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), tagRect, 4.5, 4.5);
        MSG(void, tagPath, "fill");
        clipDrawText(
            tag,
            CGRectMake(tagX + (tagW - tagSz.width) * 0.5, midY - tagSz.height * 0.5, tagSz.width + 2, tagSz.height + 1),
            clip.tagAttrs[tk], false);

        double appX = tagX - 10 - 14;
        if (it->appIcon) {
            CGRect ir = CGRectMake(appX, midY - 7, 14, 14);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->appIcon, sel_registerName("drawInRect:fromRect:operation:fraction:"), ir, CGRectZero, 2, 1.0);
        }

        double metaLeft = appX - 8;
        if (it->pinned) {
            clipDrawText("★", CGRectMake(metaLeft - 11, midY - 6, 11, 13), clip.pinAttrs, false);
            metaLeft -= 13;
        }

        char line[160];
        clipUtf8Copy(it->text, line, sizeof line, true);
        clipDrawText(line, CGRectMake(contentX, midY - 8, fmax(0., metaLeft - contentX), 16), clip.titleAttrs, false);
    }
}
