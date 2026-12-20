#pragma once

enum {
    SwW = 460,
    SwHeaderH = 42,
    SwRowH = 40,
    SwVisibleRows = 10,
    SwFootH = 28,
    SwMaxIcons = 6,
    SwChipH = 24,
    SwChipGap = 6,
    SwChipPadY = 7,
};

static const char *const swDefaultHint = "Tab / ←→ Browse   ↵ Keep   ⇧↵ Move Window   1–9 Jump   Esc Back";

typedef struct {
    int ws, appCount, windowCount;
    bool pinned;
    id icons[8]; // retained NSImage
    char names[8][64];
    char summary[256];
} SwRow;

static struct {
    SwRow rows[SPACES];
    int count;
    int filtered[SPACES];
    int filteredCount;
    int empty[SPACES];
    int emptyCount;
    int selected;
    int scrollOffset;
    int hoverRow;
    char query[128];
    bool visible;
    bool suspendedKeys;
    WorkspaceOrigin origin;
    uint64_t openGen;
    double anchorTopY;
    id prevApp;
    id panel, fxView, searchIcon, headerPipe, searchField, closeBtn, headerSep, listView, footSep, hintLabel, target;
    id keyMonitor, outsideMonitor, resignObserver, resignKeyObserver;
    id badgeAttrs, activeBadgeAttrs, emptyBadgeAttrs, appAttrs, emptyAttrs, activeAttrs, countAttrs, moreAttrs;
} sw;

static void switcherClearRows(void) {
    for (int i = 0; i < sw.count; i++)
        for (int j = 0; j < sw.rows[i].appCount; j++) {
            if (sw.rows[i].icons[j]) {
                MSG(void, sw.rows[i].icons[j], "release");
                sw.rows[i].icons[j] = NULL;
            }
        }
    sw.count = 0;
}

static void switcherEnsureAttrs(void) {
    if (sw.badgeAttrs)
        return;
    sw.badgeAttrs = clipAttrsRetained(12., 0.35, uiInkColor(0.88), true);
    sw.activeBadgeAttrs = clipAttrsRetained(12., 0.45, GET(CLS("NSColor"), "systemBlueColor"), true);
    sw.emptyBadgeAttrs = clipAttrsRetained(12., 0.25, uiInkColor(0.38), true);
    sw.appAttrs = clipAttrsRetained(12., -0.05, uiInkColor(0.72), false);
    sw.emptyAttrs = clipAttrsRetained(12., -0.05, uiInkColor(0.34), false);
    sw.activeAttrs = clipAttrsRetained(9.5, 0.25, GET(CLS("NSColor"), "systemBlueColor"), false);
    sw.countAttrs = clipAttrsRetained(10.5, 0., uiInkColor(0.42), true);
    sw.moreAttrs = clipAttrsRetained(10., 0.25, uiInkColor(0.65), true);
}

static bool swContainsCI(const char *hay, const char *needle) {
    if (!needle[0])
        return true;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t k = 0;
        while (k < nlen && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)needle[k]))
            k++;
        if (k == nlen)
            return true;
    }
    return false;
}

static void switcherResetHint(void) {
    if (!sw.hintLabel)
        return;
    ONE(void, sw.hintLabel, "setStringValue:", id, STR(swDefaultHint));
    ONE(void, sw.hintLabel, "setTextColor:", id, uiInkColor(0.45));
}

static void switcherShowHintError(const char *msg) {
    if (!sw.hintLabel)
        return;
    ONE(void, sw.hintLabel, "setStringValue:", id, STR(msg));
    ONE(void, sw.hintLabel, "setTextColor:", id, GET(CLS("NSColor"), "systemOrangeColor"));
}

static void switcherLoadRows(void) {
    switcherClearRows();
    WorkspaceEntry entries[SPACES];
    int nEntries = workspaceSnapshot(entries, SPACES);
    for (int i = 0; i < nEntries; i++) {
        SwRow *r = &sw.rows[sw.count++];
        memset(r, 0, sizeof *r);
        r->ws = entries[i].ws;
        r->windowCount = entries[i].windowCount;
        r->pinned = entries[i].windowCount > 0 || entries[i].ws == current;
        size_t pos = 0;
        for (int j = 0; j < entries[i].appCount; j++) {
            id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", int,
                             (int)entries[i].pids[j]);
            if (!running)
                continue;
            id icon = GET(running, "icon");
            id name = GET(running, "localizedName");
            const char *utf8 = name ? MSG(const char *, name, "UTF8String") : "";
            int idx = r->appCount++;
            r->icons[idx] = icon ? MSG(id, icon, "retain") : NULL;
            strlcpy(r->names[idx], utf8 ? utf8 : "", sizeof r->names[idx]);
            if (r->names[idx][0]) {
                int wrote = snprintf(r->summary + pos, sizeof r->summary - pos, "%s%s", pos ? ", " : "", r->names[idx]);
                if (wrote > 0)
                    pos = pos + (size_t)wrote < sizeof r->summary ? pos + (size_t)wrote : sizeof r->summary - 1;
            }
        }
    }
}

static int switcherItemCount(void) { return sw.filteredCount + (sw.query[0] ? 0 : sw.emptyCount); }

static int switcherRowIndex(int item) {
    if (item < 0)
        return -1;
    if (item < sw.filteredCount)
        return sw.filtered[item];
    int e = item - sw.filteredCount;
    return (!sw.query[0] && e >= 0 && e < sw.emptyCount) ? sw.empty[e] : -1;
}

static void switcherEnsureVisible(void) {
    if (sw.filteredCount <= SwVisibleRows) {
        sw.scrollOffset = 0;
        return;
    }
    if (sw.selected >= sw.filteredCount)
        return;
    if (sw.selected < sw.scrollOffset)
        sw.scrollOffset = sw.selected;
    else if (sw.selected >= sw.scrollOffset + SwVisibleRows)
        sw.scrollOffset = sw.selected - SwVisibleRows + 1;
    int maxOff = sw.filteredCount - SwVisibleRows;
    if (sw.scrollOffset > maxOff)
        sw.scrollOffset = maxOff;
    if (sw.scrollOffset < 0)
        sw.scrollOffset = 0;
}

static void switcherRebuildFilter(bool pickDefault) {
    sw.filteredCount = 0;
    sw.emptyCount = 0;
    for (int i = 0; i < sw.count; i++) {
        SwRow *r = &sw.rows[i];
        if (!sw.query[0]) {
            if (r->pinned)
                sw.filtered[sw.filteredCount++] = i;
            else
                sw.empty[sw.emptyCount++] = i;
            continue;
        }
        bool match = swContainsCI(cfg.names[r->ws], sw.query) || swContainsCI(compactTitle(cfg.names[r->ws]), sw.query);
        for (int j = 0; !match && j < r->appCount; j++)
            match = swContainsCI(r->names[j], sw.query);
        if (match)
            sw.filtered[sw.filteredCount++] = i;
    }
    int total = switcherItemCount();
    if (!total) {
        sw.selected = 0;
        sw.scrollOffset = 0;
        return;
    }
    if (pickDefault && !sw.query[0]) {
        int pick = 0;
        for (int i = 0; i < total; i++) {
            int ri = switcherRowIndex(i);
            if (ri >= 0 && sw.rows[ri].ws == current) {
                pick = i;
                break;
            }
        }
        sw.selected = pick;
    } else if (sw.selected >= total) {
        sw.selected = 0;
    }
    switcherEnsureVisible();
}

static double switcherChipLayout(CGRect *rects, double width) {
    if (sw.query[0] || !sw.emptyCount)
        return 0;
    switcherEnsureAttrs();
    double startX = 60, maxX = width - 14;
    double x = startX;
    int line = 0;
    double widths[SPACES];
    int lines[SPACES];
    double xs[SPACES];
    for (int i = 0; i < sw.emptyCount; i++) {
        const char *label = compactTitle(cfg.names[sw.rows[sw.empty[i]].ws]);
        CGSize sz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, sw.emptyBadgeAttrs);
        double cw = fmax(26, ceil(sz.width) + 14);
        if (x > startX && x + cw > maxX) {
            x = startX;
            line++;
        }
        xs[i] = x;
        widths[i] = cw;
        lines[i] = line;
        x += cw + SwChipGap;
    }
    int numLines = line + 1;
    double barH = numLines * SwChipH + (numLines - 1) * SwChipGap + SwChipPadY * 2;
    if (rects) {
        for (int i = 0; i < sw.emptyCount; i++)
            rects[i] = CGRectMake(xs[i], barH - SwChipPadY - (lines[i] + 1) * SwChipH - lines[i] * SwChipGap, widths[i],
                                  SwChipH);
    }
    return barH;
}

static double switcherContentHeight(void) {
    int rows = sw.filteredCount < 1 ? 1 : sw.filteredCount > SwVisibleRows ? SwVisibleRows : sw.filteredCount;
    return rows * SwRowH + 8 + switcherChipLayout(NULL, SwW);
}

static void switcherRefreshColors(void) {
    if (!sw.panel || !sw.fxView)
        return;
    id appearance = GET(sw.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(sw.fxView, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      CGColorRef sepCG = MSG(CGColorRef, uiInkColor(0.07), "CGColor");
      ONE(void, GET(sw.headerSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, GET(sw.footSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, GET(sw.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(0.14), "CGColor"));
      ONE(void, sw.closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
}

static void switcherLayoutPanel(void) {
    if (!sw.panel || !sw.fxView)
        return;
    double listH = switcherContentHeight();
    double h = SwHeaderH + listH + SwFootH;
    CGRect cur = rect(sw.panel, "frame");
    double y = sw.anchorTopY - h;
    CGRect vis = clipVisibleFrameFor(CGPointMake(CGRectGetMidX(cur), sw.anchorTopY));
    if (!CGRectIsEmpty(vis)) {
        if (y < CGRectGetMinY(vis) + 8)
            y = CGRectGetMinY(vis) + 8;
        if (y + h > CGRectGetMaxY(vis) - 8)
            y = CGRectGetMaxY(vis) - h - 8;
    }
    CGRect f = CGRectMake(cur.origin.x, round(y), SwW, h);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(sw.panel, sel_registerName("setFrame:display:"), f, YES);
    ONE(void, sw.fxView, "setFrame:", CGRect, CGRectMake(0, 0, SwW, h));
    ONE(void, sw.searchIcon, "setFrame:", CGRect, CGRectMake(14, h - SwHeaderH + 12, 18, 18));
    ONE(void, sw.headerPipe, "setFrame:", CGRect, CGRectMake(40, h - SwHeaderH + 13, 1, 16));
    ONE(void, sw.searchField, "setFrame:", CGRect, CGRectMake(48, h - SwHeaderH + 10, SwW - 82, 22));
    ONE(void, sw.closeBtn, "setFrame:", CGRect, CGRectMake(SwW - 32, h - SwHeaderH + 10, 22, 22));
    ONE(void, sw.headerSep, "setFrame:", CGRect, CGRectMake(0, h - SwHeaderH, SwW, 1));
    ONE(void, sw.listView, "setFrame:", CGRect, CGRectMake(0, SwFootH, SwW, listH));
    ONE(void, sw.footSep, "setFrame:", CGRect, CGRectMake(0, SwFootH, SwW, 1));
    ONE(void, sw.hintLabel, "setFrame:", CGRect, CGRectMake(12, 6, SwW - 24, 15));
}

static void switcherClosePanel(bool restoreApp) {
    if (!sw.visible)
        return;
    sw.visible = false;
    sw.openGen++;
    transitionCancel();
    if (sw.keyMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, sw.keyMonitor);
        sw.keyMonitor = NULL;
    }
    if (sw.outsideMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, sw.outsideMonitor);
        sw.outsideMonitor = NULL;
    }
    if (sw.resignObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, sw.resignObserver);
        sw.resignObserver = NULL;
    }
    if (sw.resignKeyObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, sw.resignKeyObserver);
        sw.resignKeyObserver = NULL;
    }
    if (sw.panel)
        ONE(void, sw.panel, "orderOut:", id, NULL);
    switcherClearRows();
    if (sw.suspendedKeys) {
        sw.suspendedKeys = false;
        if (!quitting && !captureRunning()) {
            char restore[sizeof boundMode];
            strlcpy(restore, boundMode[0] ? boundMode : "main", sizeof restore);
            mode(restore);
        }
    }
    id prev = sw.prevApp;
    sw.prevApp = NULL;
    if (prev) {
        if (restoreApp)
            ONE(BOOL, prev, "activateWithOptions:", unsigned long, 0);
        MSG(void, prev, "release");
    }
}

static void switcherCancel(void) {
    WorkspaceOrigin origin = sw.origin;
    bool wasOpen = sw.visible;
    transitionCancel();
    if (wasOpen)
        workspaceRestoreOrigin(origin);
    switcherClosePanel(true);
}

static void switcherDismissAndKeep(bool raise) {
    if (sw.visible)
        workspaceFinishSwitch(current, sw.origin, raise);
    switcherClosePanel(false);
}

static void switcherCommit(int item, bool moveWindow) {
    int ri = switcherRowIndex(item);
    if (ri < 0)
        return;
    WorkspaceOrigin origin = sw.origin;
    int target = sw.rows[ri].ws;
    if (moveWindow) {
        if (target == origin.ws) {
            workspaceRestoreOrigin(origin);
            switcherClosePanel(true);
            return;
        }
        if (!origin.winID) {
            switcherShowHintError("No window on starting workspace to move");
            return;
        }
        switcherClosePanel(false);
        if (!workspaceMoveOriginAndFollow(target, origin))
            workspaceFinishSwitch(target, origin, true);
        return;
    }
    bool sameOrigin = target == origin.ws;
    switcherClosePanel(sameOrigin);
    workspaceFinishSwitch(target, origin, true);
}

static void switcherMoveSelection(int delta) {
    int total = switcherItemCount();
    if (!total)
        return;
    sw.selected = (sw.selected + total + delta) % total;
    switcherEnsureVisible();
    int ri = switcherRowIndex(sw.selected);
    if (ri >= 0)
        transitionPreviewTo(sw.rows[ri].ws, delta, sw.panel);
    ONE(void, sw.listView, "setNeedsDisplay:", BOOL, YES);
}

static int switcherRowForDigit(int digit) {
    char name[4];
    snprintf(name, sizeof name, "%d", digit);
    int total = switcherItemCount();
    for (int i = 0; i < total; i++) {
        int ri = switcherRowIndex(i);
        if (ri >= 0 && !strcmp(cfg.names[sw.rows[ri].ws], name))
            return i;
    }
    return digit - 1 < total ? digit - 1 : -1;
}

static void switcherListDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    CGRect bounds = rect(self, "bounds");
    switcherEnsureAttrs();
    if (!switcherItemCount()) {
        const char *msg = "No matching workspace";
        id ns = STR(msg);
        CGSize sz = ONE(CGSize, ns, "sizeWithAttributes:", id, sw.emptyAttrs);
        clipDrawText(msg,
                     CGRectMake((bounds.size.width - sz.width) * 0.5, (bounds.size.height - sz.height) * 0.5,
                                sz.width + 2, sz.height + 2),
                     sw.emptyAttrs, false);
        return;
    }

    id accent = GET(CLS("NSColor"), "systemBlueColor");
    id focusBg = ONE(id, accent, "colorWithAlphaComponent:", double, 0.18);
    id hoverBg = uiInkColor(0.045);
    id activePillBg = ONE(id, accent, "colorWithAlphaComponent:", double, 0.22);
    id occPillBg = uiInkColor(0.09);
    id emptyPillBg = uiInkColor(0.04);
    id moreBg = uiInkColor(0.10);

    // Align badge column cleanly across single digits and longer names.
    double badgeW = 28;
    for (int i = 0; i < sw.filteredCount; i++) {
        const char *label = compactTitle(cfg.names[sw.rows[sw.filtered[i]].ws]);
        CGSize sz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, sw.badgeAttrs);
        double w = ceil(sz.width) + 12;
        if (w > badgeW)
            badgeW = w;
    }
    if (badgeW > 76)
        badgeW = 76;

    for (int row = 0; row < SwVisibleRows; row++) {
        int fi = sw.scrollOffset + row;
        if (fi >= sw.filteredCount)
            break;
        SwRow *r = &sw.rows[sw.filtered[fi]];
        bool isCurrent = r->ws == sw.origin.ws;
        double y = bounds.size.height - 4 - (row + 1) * SwRowH;
        CGRect rr = CGRectMake(8, y + 2, bounds.size.width - 16, SwRowH - 4);
        id bg = fi == sw.selected ? focusBg : fi == sw.hoverRow ? hoverBg : NULL;
        if (bg) {
            MSG(void, bg, "setFill");
            id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), rr, 6.5, 6.5);
            MSG(void, path, "fill");
        }

        double midY = y + SwRowH * 0.5;
        CGRect pill = CGRectMake(16, midY - 12, badgeW, 24);
        id pillBg = isCurrent ? activePillBg : r->windowCount > 0 ? occPillBg : emptyPillBg;
        MSG(void, pillBg, "setFill");
        id pillPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pill, 6., 6.);
        MSG(void, pillPath, "fill");

        const char *label = compactTitle(cfg.names[r->ws]);
        id bAttrs = isCurrent ? sw.activeBadgeAttrs : r->windowCount > 0 ? sw.badgeAttrs : sw.emptyBadgeAttrs;
        CGSize bsz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, bAttrs);
        double bx = pill.origin.x + fmax(4, (pill.size.width - bsz.width) * 0.5);
        clipDrawText(label,
                     CGRectMake(bx, pill.origin.y + (pill.size.height - bsz.height) * 0.5,
                                pill.size.width - 8 < bsz.width ? pill.size.width - 8 : bsz.width + 2, bsz.height + 1),
                     bAttrs, false);

        double rightReserved = 18;
        if (isCurrent) {
            const char *tag = "Current";
            CGSize tsz = ONE(CGSize, STR(tag), "sizeWithAttributes:", id, sw.activeAttrs);
            rightReserved = tsz.width + 26;
            clipDrawText(
                tag,
                CGRectMake(bounds.size.width - 18 - tsz.width, midY - tsz.height * 0.5, tsz.width + 2, tsz.height + 1),
                sw.activeAttrs, false);
        } else if (r->windowCount > 1) {
            char cbuf[16];
            snprintf(cbuf, sizeof cbuf, "%d", r->windowCount);
            CGSize csz = ONE(CGSize, STR(cbuf), "sizeWithAttributes:", id, sw.countAttrs);
            rightReserved = csz.width + 26;
            clipDrawText(
                cbuf,
                CGRectMake(bounds.size.width - 18 - csz.width, midY - csz.height * 0.5, csz.width + 2, csz.height + 1),
                sw.countAttrs, false);
        }

        double x = CGRectGetMaxX(pill) + 12;
        double maxTextX = bounds.size.width - rightReserved;
        if (r->appCount > 0) {
            int shown = r->appCount < SwMaxIcons ? r->appCount : SwMaxIcons;
            for (int j = 0; j < shown; j++) {
                if (r->icons[j]) {
                    CGRect ir = CGRectMake(x, midY - 11, 22, 22);
                    ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                        r->icons[j], sel_registerName("drawInRect:fromRect:operation:fraction:"), ir, CGRectZero, 2,
                        1.0);
                }
                x += 26;
            }
            if (r->appCount > SwMaxIcons) {
                char mbuf[8];
                snprintf(mbuf, sizeof mbuf, "+%d", r->appCount - SwMaxIcons);
                CGSize msz = ONE(CGSize, STR(mbuf), "sizeWithAttributes:", id, sw.moreAttrs);
                double mw = ceil(msz.width) + 10;
                CGRect mr = CGRectMake(x, midY - 9, mw, 18);
                MSG(void, moreBg, "setFill");
                id mp = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                    (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), mr, 5.,
                    5.);
                MSG(void, mp, "fill");
                clipDrawText(mbuf, CGRectMake(mr.origin.x + 5, midY - msz.height * 0.5, msz.width + 2, msz.height + 1),
                             sw.moreAttrs, false);
                x += mw + 6;
            }
            if (r->summary[0] && maxTextX - x > 40) {
                x += 6;
                CGSize ssz = ONE(CGSize, STR("Ag"), "sizeWithAttributes:", id, sw.appAttrs);
                clipDrawText(r->summary, CGRectMake(x, midY - ssz.height * 0.5, maxTextX - x, ssz.height + 1),
                             sw.appAttrs, false);
            }
        } else {
            char fallback[24];
            const char *text = "Empty";
            if (r->windowCount > 0) {
                snprintf(fallback, sizeof fallback, r->windowCount == 1 ? "1 window" : "%d windows", r->windowCount);
                text = fallback;
            }
            CGSize esz = ONE(CGSize, STR(text), "sizeWithAttributes:", id, sw.emptyAttrs);
            clipDrawText(text, CGRectMake(x, midY - esz.height * 0.5, maxTextX - x, esz.height + 1), sw.emptyAttrs,
                         false);
        }
    }

    CGRect chipRects[SPACES];
    double chipBarH = switcherChipLayout(chipRects, bounds.size.width);
    if (chipBarH > 0) {
        MSG(void, uiInkColor(0.07), "setFill");
        id line = ONE(id, CLS("NSBezierPath"), "bezierPathWithRect:", CGRect,
                      CGRectMake(12, chipBarH - 1, bounds.size.width - 24, 1));
        MSG(void, line, "fill");
        const char *heading = "Empty";
        CGSize hsz = ONE(CGSize, STR(heading), "sizeWithAttributes:", id, sw.countAttrs);
        clipDrawText(heading,
                     CGRectMake(16, CGRectGetMidY(chipRects[0]) - hsz.height * 0.5, hsz.width + 2, hsz.height + 1),
                     sw.countAttrs, false);
        for (int i = 0; i < sw.emptyCount; i++) {
            int itemIdx = sw.filteredCount + i;
            SwRow *r = &sw.rows[sw.empty[i]];
            bool chipSelected = itemIdx == sw.selected;
            bool chipHover = itemIdx == sw.hoverRow;
            id bg = chipSelected ? activePillBg : chipHover ? occPillBg : emptyPillBg;
            MSG(void, bg, "setFill");
            id cp = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), chipRects[i],
                6., 6.);
            MSG(void, cp, "fill");
            const char *label = compactTitle(cfg.names[r->ws]);
            id attrs = chipSelected ? sw.activeBadgeAttrs : sw.emptyBadgeAttrs;
            CGSize lsz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, attrs);
            clipDrawText(
                label,
                CGRectMake(chipRects[i].origin.x + fmax(4, (chipRects[i].size.width - lsz.width) * 0.5),
                           chipRects[i].origin.y + (chipRects[i].size.height - lsz.height) * 0.5,
                           chipRects[i].size.width - 8 < lsz.width ? chipRects[i].size.width - 8 : lsz.width + 2,
                           lsz.height + 1),
                attrs, false);
        }
    }
}

static int switcherHitItem(id self, id event) {
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    CGRect bounds = rect(self, "bounds");
    CGRect chipRects[SPACES];
    double chipBarH = switcherChipLayout(chipRects, bounds.size.width);
    if (chipBarH > 0 && pt.y < chipBarH) {
        for (int i = 0; i < sw.emptyCount; i++)
            if (CGRectContainsPoint(chipRects[i], pt))
                return sw.filteredCount + i;
        return -1;
    }
    double dy = bounds.size.height - 4 - pt.y;
    if (dy < 0)
        return -1;
    int row = (int)(dy / SwRowH);
    int fi = sw.scrollOffset + row;
    return (row >= 0 && row < SwVisibleRows && fi >= 0 && fi < sw.filteredCount) ? fi : -1;
}

static void switcherListMouseDown(id self, SEL cmd, id event) {
    (void)cmd;
    int itemIdx = switcherHitItem(self, event);
    if (itemIdx >= 0) {
        sw.selected = itemIdx;
        bool move = (MSG(unsigned long, event, "modifierFlags") & (1UL << 17)) != 0;
        switcherCommit(itemIdx, move);
    }
}

static void switcherListMouseMoved(id self, SEL cmd, id event) {
    (void)cmd;
    int itemIdx = switcherHitItem(self, event);
    if (itemIdx != sw.hoverRow) {
        sw.hoverRow = itemIdx;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void switcherListMouseExited(id self, SEL cmd, id event) {
    (void)cmd;
    (void)event;
    if (sw.hoverRow != -1) {
        sw.hoverRow = -1;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void switcherListScroll(id self, SEL cmd, id event) {
    (void)cmd;
    if (sw.filteredCount <= SwVisibleRows)
        return;
    double dy = MSG(double, event, "scrollingDeltaY");
    if (dy == 0)
        return;
    int next = sw.scrollOffset + (dy < 0 ? 1 : -1);
    int maxOff = sw.filteredCount - SwVisibleRows;
    if (next < 0)
        next = 0;
    if (next > maxOff)
        next = maxOff;
    if (next != sw.scrollOffset) {
        sw.scrollOffset = next;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void switcherSearchChanged(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    id s = NULL;
    if (note) {
        id info = GET(note, "userInfo");
        id editor = info ? ONE(id, info, "objectForKey:", id, STR("NSFieldEditor")) : NULL;
        if (editor)
            s = GET(editor, "string");
    }
    if (!s)
        s = GET(sw.searchField, "stringValue");
    const char *utf8 = s ? MSG(const char *, s, "UTF8String") : "";
    clipUtf8Copy(utf8 ? utf8 : "", sw.query, sizeof sw.query, false);
    sw.selected = 0;
    sw.scrollOffset = 0;
    sw.hoverRow = -1;
    switcherResetHint();
    switcherRebuildFilter(false);
    switcherLayoutPanel();
    ONE(void, sw.listView, "setNeedsDisplay:", BOOL, YES);
}

static void switcherCloseClicked(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    switcherCancel();
}

static bool switcherHandleKey(unsigned short code, unsigned long mods, bool isRepeat) {
    bool cmd = (mods & (1UL << 20)) != 0;
    bool ctrl = (mods & (1UL << 18)) != 0;
    bool shift = (mods & (1UL << 17)) != 0;
    bool emptyQuery = sw.query[0] == '\0';
    if (code == kVK_Escape) {
        if (!emptyQuery) {
            sw.query[0] = '\0';
            ONE(void, sw.searchField, "setStringValue:", id, STR(""));
            switcherResetHint();
            switcherRebuildFilter(true);
            switcherLayoutPanel();
            ONE(void, sw.listView, "setNeedsDisplay:", BOOL, YES);
        } else {
            switcherCancel();
        }
        return true;
    }
    if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        if (!isRepeat)
            switcherCommit(sw.selected, shift);
        return true;
    }
    if (code == kVK_UpArrow || (ctrl && code == kVK_ANSI_P) || (shift && code == kVK_Tab) ||
        (emptyQuery && code == kVK_LeftArrow)) {
        switcherMoveSelection(-1);
        return true;
    }
    if (code == kVK_DownArrow || (ctrl && code == kVK_ANSI_N) || code == kVK_Tab ||
        (emptyQuery && code == kVK_RightArrow)) {
        switcherMoveSelection(1);
        return true;
    }
    bool plain = !(mods & ((1UL << 17) | (1UL << 18) | (1UL << 19) | (1UL << 20)));
    bool cmdOnly = cmd && !ctrl && !(mods & ((1UL << 17) | (1UL << 19)));
    if (cmdOnly || (emptyQuery && plain)) {
        static const unsigned short numKeys[9] = {kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4, kVK_ANSI_5,
                                                  kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8, kVK_ANSI_9};
        for (int i = 0; i < 9; i++) {
            if (code == numKeys[i]) {
                int fi = switcherRowForDigit(i + 1);
                if (fi >= 0) {
                    if (!isRepeat)
                        switcherCommit(fi, false);
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

static void switcherEnsurePanel(void) {
    if (sw.panel)
        return;
    double initH = SwHeaderH + SwRowH + 8 + SwFootH;
    CGRect frame = CGRectMake(0, 0, SwW, initH);
    Class panelCls = CLS("OrbitSwitcherPanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitSwitcherPanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)clipPanelCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)clipPanelCanBecomeMain, "c@:");
        objc_registerClassPair(panelCls);
    }
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, NO);
    ONE(void, panel, "setAcceptsMouseMovedEvents:", BOOL, YES);

    id fx = newGlassView(frame, UIPopover, BehindWindow, 14);
    ONE(void, GET(fx, "layer"), "setBorderWidth:", double, 0.5);
    ONE(void, panel, "setContentView:", id, fx);

    id iconView = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImage());
    ONE(void, iconView, "setImageScaling:", long, 3);
    ONE(void, fx, "addSubview:", id, iconView);

    id pipe = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(40, 13, 1, 16));
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);

    id search = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectMake(48, 0, SwW - 82, 22));
    ONE(void, search, "setPlaceholderString:", id, STR("Switch workspace or app…"));
    ONE(void, search, "setBordered:", BOOL, NO);
    ONE(void, search, "setDrawsBackground:", BOOL, NO);
    ONE(void, search, "setEditable:", BOOL, YES);
    ONE(void, search, "setSelectable:", BOOL, YES);
    ONE(void, search, "setEnabled:", BOOL, YES);
    ONE(void, search, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, search, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, search, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, -0.05));
    ONE(void, search, "setFocusRingType:", long, 1);
    ONE(void, fx, "addSubview:", id, search);

    Class delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitSwitcherDelegate", 0);
    class_addMethod(delCls, sel_registerName("controlTextDidChange:"), (IMP)switcherSearchChanged, "v@:@");
    class_addMethod(delCls, sel_registerName("closePanel:"), (IMP)switcherCloseClicked, "v@:@");
    objc_registerClassPair(delCls);
    sw.target = GET(delCls, "new");
    ONE(void, search, "setDelegate:", id, sw.target);

    id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("xmark", "Close", 11., 0.25), sw.target, sel_registerName("closePanel:"));
    ONE(void, closeBtn, "setBordered:", BOOL, NO);
    ONE(void, closeBtn, "setBezelStyle:", long, 0);
    ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
    ONE(void, fx, "addSubview:", id, closeBtn);

    id hSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, SwW, 1));
    ONE(void, hSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, hSep);

    Class viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitSwitcherListView", 0);
    class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)switcherListDraw,
                    "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(viewCls, sel_registerName("mouseDown:"), (IMP)switcherListMouseDown, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseMoved:"), (IMP)switcherListMouseMoved, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseExited:"), (IMP)switcherListMouseExited, "v@:@");
    class_addMethod(viewCls, sel_registerName("scrollWheel:"), (IMP)switcherListScroll, "v@:@");
    class_addMethod(viewCls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
    class_addMethod(viewCls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
    objc_registerClassPair(viewCls);
    id listView = ONE(id, GET(viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, SwFootH, SwW, SwRowH + 8));
    ONE(void, fx, "addSubview:", id, listView);

    id fSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, SwW, 1));
    ONE(void, fSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, fSep);

    id hint = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(swDefaultHint));
    ONE(void, hint, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 10.));
    ONE(void, hint, "setTextColor:", id, uiInkColor(0.45));
    ONE(void, hint, "setAlignment:", long, 1);
    ONE(void, fx, "addSubview:", id, hint);

    MSG(void, fSep, "release");
    MSG(void, hSep, "release");
    MSG(void, pipe, "release");
    MSG(void, listView, "release");
    MSG(void, search, "release");
    MSG(void, fx, "release");

    sw.panel = panel;
    sw.fxView = fx;
    sw.searchIcon = iconView;
    sw.headerPipe = pipe;
    sw.searchField = search;
    sw.closeBtn = closeBtn;
    sw.headerSep = hSep;
    sw.listView = listView;
    sw.footSep = fSep;
    sw.hintLabel = hint;
    switcherRefreshColors();
}

static void toggleSwitcher(void) {
    if (sw.visible) {
        switcherDismissAndKeep(true);
        return;
    }
    if (quitting || sessionLocked || captureRunning())
        return;
    clipClosePanel(false);
    switcherEnsurePanel();
    id prev = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
    if (prev && MSG(pid_t, prev, "processIdentifier") != getpid())
        sw.prevApp = MSG(id, prev, "retain");

    // Suspend configured global shortcuts so Escape and typing go to this panel even in service mode.
    clearKeysFrom(0);
    sw.suspendedKeys = true;
    sw.origin = workspaceCaptureOrigin();

    sw.query[0] = '\0';
    sw.hoverRow = -1;
    sw.selected = 0;
    sw.scrollOffset = 0;
    ONE(void, sw.searchField, "setStringValue:", id, STR(""));
    switcherResetHint();
    switcherLoadRows();
    switcherRebuildFilter(true);

    double h = SwHeaderH + switcherContentHeight() + SwFootH;
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    double x = round(CGRectGetMidX(vis) - SwW * 0.5);
    double y = round(CGRectGetMidY(vis) - h * 0.5 + vis.size.height * 0.06);
    if (y + h > CGRectGetMaxY(vis) - 8)
        y = CGRectGetMaxY(vis) - h - 8;
    if (y < CGRectGetMinY(vis) + 8)
        y = CGRectGetMinY(vis) + 8;
    CGRect f = CGRectMake(x, y, SwW, h);
    sw.anchorTopY = CGRectGetMaxY(f);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(sw.panel, sel_registerName("setFrame:display:"), f, YES);
    switcherLayoutPanel();
    switcherRefreshColors();
    ONE(void, sw.listView, "setNeedsDisplay:", BOOL, YES);
    sw.visible = true;
    uint64_t gen = ++sw.openGen;
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, sw.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, sw.panel, "makeFirstResponder:", id, sw.searchField);

    sw.keyMonitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          if (!sw.visible || sw.openGen != gen || GET(app, "keyWindow") != sw.panel || GET(ev, "window") != sw.panel)
              return ev;
          id editor = GET(sw.searchField, "currentEditor");
          if (editor && MSG(BOOL, editor, "hasMarkedText"))
              return ev;
          return switcherHandleKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags"),
                                   MSG(BOOL, ev, "isARepeat"))
                     ? NULL
                     : ev;
        });

    sw.outsideMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (sw.visible && sw.openGen == gen)
              switcherDismissAndKeep(false);
        });

    void (^dismiss)(id) = ^(id note) {
      (void)note;
      if (sw.visible && sw.openGen == gen)
          switcherDismissAndKeep(false);
    };
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    SEL observe = sel_registerName("addObserverForName:object:queue:usingBlock:");
    id queue = GET(CLS("NSOperationQueue"), "mainQueue");
    sw.resignObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSApplicationDidResignActiveNotification, app, queue, dismiss);
    sw.resignKeyObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSWindowDidResignKeyNotification, sw.panel, queue, dismiss);
}

static void switcherAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    toggleSwitcher();
}
