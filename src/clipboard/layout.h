#pragma once

static double clipContentHeight(void) {
    if (clip.preview && clip.filteredCount > 0)
        return ClipPreviewH;
    int rows = clip.filteredCount;
    if (rows < 1)
        rows = 1;
    if (rows > ClipVisibleRows)
        rows = ClipVisibleRows;
    return rows * ClipRowH + 8;
}

static void clipMakeGroupBar(id fx);

static void clipLayoutPanel(void) {
    if (!clip.panel || !clip.fxView)
        return;
    double listH = clipContentHeight();
    double foot = ClipFootH + (clip.marked ? ClipGroupBarH + ClipGroupTopGap : 0);
    double h = ClipHeaderH + listH + foot;
    if (clip.marked && !clip.groupBar)
        clipMakeGroupBar(clip.fxView);
    ONE(void, clip.groupBar, "setHidden:", BOOL, !clip.marked);
    if (!clip.marked)
        clipResetPasteHover();
    if (clip.marked) {
        char title[32];
        snprintf(title, sizeof title, "%d selected", clip.marked);
        ONE(void, clip.countLabel, "setStringValue:", id, STR(title));
        snprintf(title, sizeof title, "Paste %d ↵", clip.marked);
        ONE(void, clip.pasteButton, "setTitle:", id, STR(title));
        bool allText = clipTextGroup();
        ONE(void, clip.separatorBar, "setHidden:", BOOL, !allText);
        bool custom = allText && clip.separatorIndex == ClipCustomSeparator;
        ONE(void, clip.customFieldBox, "setHidden:", BOOL, !custom);
        ONE(void, clip.customField, "setHidden:", BOOL, !custom);
    }
    CGRect cur = rect(clip.panel, "frame");
    double top = clip.anchorTopY;
    double y = top - h;
    CGRect vis = clipVisibleFrameFor(CGPointMake(CGRectGetMidX(cur), top));
    if (!CGRectIsEmpty(vis)) {
        if (y < CGRectGetMinY(vis) + 8)
            y = CGRectGetMinY(vis) + 8;
        if (y + h > CGRectGetMaxY(vis) - 8)
            y = CGRectGetMaxY(vis) - h - 8;
    }
    CGRect f = CGRectMake(cur.origin.x, round(y), ClipW, h);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(clip.panel, sel_registerName("setFrame:display:"), f, YES);
    ONE(void, clip.fxView, "setFrame:", CGRect, CGRectMake(0, 0, ClipW, h));
    ONE(void, clip.searchIcon, "setFrame:", CGRect, CGRectMake(14, h - ClipHeaderH + 12, 18, 18));
    ONE(void, clip.headerPipe, "setFrame:", CGRect, CGRectMake(40, h - ClipHeaderH + 13, 1, 16));
    ONE(void, clip.searchField, "setFrame:", CGRect, CGRectMake(48, h - ClipHeaderH + 10, ClipW - 82, 22));
    ONE(void, clip.closeBtn, "setFrame:", CGRect, CGRectMake(ClipW - 32, h - ClipHeaderH + 10, 22, 22));
    ONE(void, clip.headerSep, "setFrame:", CGRect, CGRectMake(0, h - ClipHeaderH, ClipW, 1));
    ONE(void, clip.listView, "setFrame:", CGRect, CGRectMake(0, foot, ClipW, listH));
    clipSyncScroller();
    ONE(void, clip.footSep, "setFrame:", CGRect, CGRectMake(0, foot, ClipW, 1));
    ONE(void, clip.hintLabel, "setFrame:", CGRect, CGRectMake(12, 6, ClipW - 24, 15));
}
