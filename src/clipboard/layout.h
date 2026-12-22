#pragma once

static double clipContentHeight(void) {
    if (clip.preview && (clip.filteredCount > 0 || clip.combined))
        return ClipPreviewH;
    int rows = clip.filteredCount;
    if (rows < 1)
        rows = 1;
    if (rows > ClipVisibleRows)
        rows = ClipVisibleRows;
    return rows * ClipRowH + 8;
}

static void clipMakeGroupBar(id fx);

// Plain clipboard data has no language metadata. Prefer prose unless syntax is recognizable.
static bool clipLooksLikeCode(const char *text) {
    if (!text)
        return false;
    text += strspn(text, " \t\r\n");
    static const char *const starts[] = {"#!",        "#include ",      "#define ", "def ", "func ",   "fn ",
                                         "function ", "const ",         "let ",     "var ", "import ", "class ",
                                         "package ",  "public static ", "SELECT ",  "if (", "for ("};
    for (size_t i = 0; i < sizeof starts / sizeof *starts; i++)
        if (!strncmp(text, starts[i], strlen(starts[i])))
            return true;
    return strstr(text, ") {") || strstr(text, ");") || strstr(text, " => ") || strstr(text, "\n    return ") ||
           ((*text == '{' || *text == '[') && strstr(text, "\":"));
}

static void clipLayoutPreview(void) {
    ClipItem *it = NULL;
    if (clip.preview) {
        int row = clip.combined ? clipMarkedRow(0) : clip.filteredCount ? clip.filtered[clip.selected] : -1;
        if (row >= 0)
            it = &clip.items[row];
    }
    if (!it || (!clip.combined && (it->kind == ClipKindImage || !it->text))) {
        ONE(void, clip.previewScroll, "setHidden:", BOOL, YES);
        if (clip.previewID) {
            ONE(void, GET(clip.previewScroll, "documentView"), "setString:", id, STR(""));
            clip.previewID = 0;
        }
        return;
    }
    if (!clip.previewScroll) {
        clip.previewScroll = GET(CLS("NSTextView"), "scrollableTextView");
        ONE(void, clip.previewScroll, "setFrame:", CGRect, CGRectInset(rect(clip.listView, "bounds"), 16, 14));
        ONE(void, clip.previewScroll, "setDrawsBackground:", BOOL, NO);
        ONE(void, clip.previewScroll, "setAutohidesScrollers:", BOOL, YES);
        id view = GET(clip.previewScroll, "documentView");
        ONE(void, view, "setEditable:", BOOL, NO);
        ONE(void, view, "setDrawsBackground:", BOOL, NO);
        ONE(void, view, "setAccessibilityLabel:", id, STR("Clipboard preview"));
        ONE(void, clip.listView, "addSubview:", id, clip.previewScroll);
    }
    ONE(void, clip.previewScroll, "setHidden:", BOOL, NO);
    if (clip.previewID == it->id && clip.previewGen == clip.marksGen && clip.previewWasCombined == clip.combined)
        return;
    clip.previewID = it->id;
    clip.previewGen = clip.marksGen;
    clip.previewWasCombined = clip.combined;
    id view = GET(clip.previewScroll, "documentView");
    id text = NULL;
    if (clip.combined) {
        id bytes = clipGroupText();
        if (bytes)
            text = ((id (*)(id, SEL, id, unsigned long))objc_msgSend)(
                GET(CLS("NSString"), "alloc"), sel_registerName("initWithData:encoding:"), bytes, 4);
        clip.previewFailed = !text;
        ONE(void, clip.pasteButton, "setHidden:", BOOL, clip.previewFailed);
        ONE(void, clip.clearButton, "setHidden:", BOOL, clip.previewFailed);
    } else if (it->textLen >= ClipMaxTextBytes - 3 && it->snapCount == 1) {
        const ClipItemSnap *snap = it->snaps;
        for (int i = 0; i < snap->formatCount; i++)
            if (!strcmp(snap->formats[i].type, "public.utf8-plain-text") && snap->formats[i].data) {
                text = ((id (*)(id, SEL, id, unsigned long))objc_msgSend)(GET(CLS("NSString"), "alloc"),
                                                                          sel_registerName("initWithData:encoding:"),
                                                                          snap->formats[i].data, 4);
                break;
            }
    }
    ONE(void, view, "setString:", id,
        text ? text : STR(clip.combined ? "Cannot combine selection (32 MiB maximum)" : it->text));
    MSG(void, text, "release");
    bool code = it->kind != ClipKindURL && clipLooksLikeCode(it->text);
    id font = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName(code ? "monospacedSystemFontOfSize:weight:" : "systemFontOfSize:weight:"),
        12., code ? 0. : -.05);
    ONE(void, view, "setFont:", id, font);
    ONE(void, view, "setTextColor:", id, GET(CLS("NSColor"), "labelColor"));
    if (!clip.combined && it->kind == ClipKindRTF && it->snapCount == 1) {
        const ClipItemSnap *snap = it->snaps;
        for (int i = 0; i < snap->formatCount; i++)
            if (!strcmp(snap->formats[i].type, "public.rtf") && snap->formats[i].data) {
                id rich = ((id (*)(id, SEL, id, id *))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                                    sel_registerName("initWithRTF:documentAttributes:"),
                                                                    snap->formats[i].data, NULL);
                if (rich) {
                    ONE(void, GET(view, "textStorage"), "setAttributedString:", id, rich);
                    MSG(void, rich, "release");
                }
                break;
            }
    }
    ONE(void, view, "scrollRangeToVisible:", CFRange, CFRangeMake(0, 0));
}

static void clipLayoutPanel(void) {
    if (!clip.panel || !clipSurface.fxView)
        return;
    enum ClipPriority kind = clipGroupKind();
    bool combined = clip.preview && clip.marked > 1 && kind == ClipTextData;
    clip.combined = combined;
    if (!combined && !clip.filteredCount)
        clip.preview = false;
    bool unsupported = (clip.marked > 1 && kind == ClipCustomData) ||
                       (kind == ClipImageData && clipImageGroupCount(0) > ClipMaxPasteImages);
    if (!combined)
        clip.previewFailed = clip.preview && unsupported;
    bool group = combined || (!clip.preview && clip.marked && clip.filteredCount);
    double listH = clipContentHeight();
    double foot = group ? ClipGroupBarH : ClipFootH;
    double h = ClipHeaderH + listH + foot;
    if (group && !clip.groupBar)
        clipMakeGroupBar(clipSurface.fxView);
    if (!group)
        clipResetHint();
    ONE(void, clip.hintLabel, "setHidden:", BOOL, group);
    ONE(void, clip.groupBar, "setHidden:", BOOL, !group);
    ONE(void, clip.moreButton, "setHidden:", BOOL, clip.preview || clip.marked || !clip.filteredCount);
    if (!group)
        clipResetPasteHover();
    if (group) {
        char title[32];
        snprintf(title, sizeof title, "%d selected", clip.marked);
        ONE(void, clip.countLabel, "setStringValue:", id, STR(combined ? "Tab / Esc Back" : title));
        ONE(void, clip.clearButton, "setTitle:", id, STR(combined ? "Copy" : "Clear"));
        if (!combined) {
            ONE(void, clip.clearButton, "setHidden:", BOOL, NO);
            ONE(void, clip.pasteButton, "setHidden:", BOOL, unsupported);
        }
        snprintf(title, sizeof title, "Paste %d ↵", clip.marked);
        ONE(void, clip.pasteButton, "setTitle:", id, STR(title));
        bool allText = kind == ClipTextData;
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
    layoutOrbitPanel(clipSurface, listH + foot - ClipFootH);
    ONE(void, clipSurface.searchIcon, "setHidden:", BOOL, clip.preview);
    ONE(void, clip.backButton, "setHidden:", BOOL, !clip.preview);
    ONE(void, clip.backButton, "setFrame:", CGRect, CGRectMake(12, h - ClipHeaderH + 10, 22, 22));
    clipLayoutFilters(h - ClipHeaderH + 10);
    ONE(void, clip.listView, "setFrame:", CGRect, CGRectMake(0, foot, ClipW, listH));
    ONE(void, clip.hintLabel, "setFrame:", CGRect, CGRectMake(42, 6, ClipW - 84, 15));
    ONE(void, clipSurface.footSep, "setFrame:", CGRect, CGRectMake(0, foot, ClipW, 1));
    clipSyncScroller();
    clipLayoutPreview();
}
