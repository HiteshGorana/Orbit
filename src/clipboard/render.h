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
    orbitPanelFill(knob, uiInkColor(.36), width / 2);
}

static void clipDrawScrollTrack(id self, SEL cmd, CGRect slot, BOOL highlight) {
    // Leave the panel material visible through the track.
    (void)self;
    (void)cmd;
    (void)slot;
    (void)highlight;
}

static CGRect clipTagRect(double midY) {
    double width = ClipW - (clip.filteredCount > ClipVisibleRows ? rect(clip.scroller, "frame").size.width : 0);
    return CGRectMake(width - 14 - 32 - 8 - 44, midY - 9, 44, 18);
}

static CGRect clipAppRect(double midY) { return CGRectMake(16, midY - 10, 20, 20); }

static id clipListValue(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    if (!clip.filteredCount)
        return STR("No items");
    const ClipItem *it = &clip.items[clip.filtered[clip.selected]];
    int order = clipMarkIndex(it->id);
    char value[384], title[160] = "", selection[48] = "";
    clipUtf8Copy(it->text, title, sizeof title, true);
    if (order >= 0)
        snprintf(selection, sizeof selection, ", paste order %d", order + 1);
    snprintf(value, sizeof value, "%d of %d, %s, %s, %s%s", clip.selected + 1, clip.filteredCount, it->appName,
             clipKindTag(it->kind), title, selection);
    return STR(value);
}

static bool workspaceHighContrast(void);
static void clipListDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    CGRect bounds = rect(self, "bounds");
    id accent = GET(CLS("NSColor"), "systemBlueColor");

    clipEnsureAttrs();
    if (clip.filteredCount == 0 && !clip.combined) {
        const char *msg = clip.count == 0 ? "Clipboard history is empty" : "No matching items";
        id ns = STR(msg);
        CGSize sz = ONE(CGSize, ns, "sizeWithAttributes:", id, clip.emptyAttrs);
        CGRect mr = CGRectMake((bounds.size.width - sz.width) * 0.5, (bounds.size.height - sz.height) * 0.5,
                               sz.width + 2, sz.height + 2);
        clipDrawText(msg, mr, clip.emptyAttrs, false);
        return;
    }

    if (clip.preview) {
        CGRect pr = CGRectInset(bounds, 10, 8);
        id bg = ONE(id, GET(CLS("NSColor"), "quaternaryLabelColor"), "colorWithAlphaComponent:", double, 0.16);
        orbitPanelFill(pr, bg, 8.);
        if (clip.combined)
            return;
        ClipItem *it = &clip.items[clip.filtered[clip.selected]];
        historyRequestImages(it);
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
        } else if (it->kind == ClipKindImage) {
            const char *message = it->loading ? "Loading image…" : "Image preview unavailable";
            clipDrawText(message, CGRectInset(pr, 10, 10), clip.emptyAttrs, false);
        }
        return;
    }

    if (clip.filteredCount > ClipVisibleRows)
        bounds.size.width -= rect(clip.scroller, "frame").size.width;
    time_t now = time(NULL);
    id focusBg = orbitPanelBlue(workspaceHighContrast() ? .32 : .18);
    id markedBg = clip.marked ? orbitPanelBlue(.065) : NULL;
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
        if (bg)
            orbitPanelFill(rr, bg, 8);

        double midY = y + ClipRowH * 0.5;
        double contentX = 48;
        double iconCenterX = it->appIcon ? 59 : 26;
        if (it->appIcon) {
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                it->appIcon, sel_registerName("drawInRect:fromRect:operation:fraction:"), clipAppRect(midY), CGRectZero,
                2, 1.);
            if (it->thumb)
                contentX += 32;
        }
        if (it->kind == ClipKindImage && it->thumb) {
            CGRect tr = CGRectMake(it->appIcon ? 48 : 16, midY - 13, 58, 26);
            contentX = CGRectGetMaxX(tr) + 10;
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
        } else if (!it->appIcon) {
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
            CGSize size = ONE(CGSize, STR(badge), "sizeWithAttributes:", id, clip.badgeAttrs);
            double width = fmax(14, ceil(size.width) + 5);
            double cx = 41 - width / 2, cy = midY - 7;
            CGRect dot = CGRectMake(cx - width / 2, cy - 7, width, 14);
            orbitPanelFill(dot, accent, 7);
            clipDrawText(badge, CGRectMake(cx - size.width / 2, cy - size.height / 2, size.width + 1, size.height + 1),
                         clip.badgeAttrs, false);
        }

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
        CGRect tagRect = clipTagRect(midY);
        orbitPanelFill(tagRect, clipTagBg(tk), 5);
        clipDrawText(tag,
                     CGRectMake(CGRectGetMidX(tagRect) - tagSz.width / 2, midY - tagSz.height / 2, tagSz.width + 2,
                                tagSz.height + 1),
                     clip.tagAttrs[tk], false);
        double metaLeft = tagRect.origin.x - 10;

        char line[160];
        clipUtf8Copy(it->text, line, sizeof line, true);
        clipDrawText(line, CGRectMake(contentX, midY - 8, fmax(0., metaLeft - contentX), 16), clip.titleAttrs, false);
    }
}
