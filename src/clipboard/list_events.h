#pragma once

static void clipScrollTo(int offset) {
    int limit = clip.filteredCount - ClipVisibleRows;
    if (clip.preview || limit <= 0)
        return;
    offset = offset < 0 ? 0 : offset > limit ? limit : offset;
    if (offset == clip.scrollOffset)
        return;
    clip.scrollOffset = offset;
    clip.hoverRow = -1;
    // Keep Return tied to a visible row without changing any marked items.
    int last = offset + ClipVisibleRows - 1;
    clipSelectRow(clip.selected < offset ? offset : clip.selected > last ? last : clip.selected, false);
}

static void clipListScroll(id self, SEL cmd, id event) {
    (void)self;
    (void)cmd;
    if (clip.preview || clip.filteredCount <= ClipVisibleRows)
        return;
    double delta = -MSG(double, event, "scrollingDeltaY");
    if (!delta)
        return;
    if (MSG(BOOL, event, "hasPreciseScrollingDeltas")) {
        if (MSG(unsigned long, event, "phase") & 1 || delta * clip.scrollRemainder < 0)
            clip.scrollRemainder = 0;
        clip.scrollRemainder += delta;
        delta = trunc(clip.scrollRemainder / ClipRowH);
        clip.scrollRemainder -= delta * ClipRowH;
    } else {
        clip.scrollRemainder = 0;
        delta = copysign(fmax(1, round(fabs(delta))), delta);
    }
    clipScrollTo(clip.scrollOffset + (int)delta);
}

static void clipScrollerChanged(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    enum { DecrementPage = 1, IncrementPage = 3 };
    long part = MSG(long, sender, "hitPart");
    clip.scrollRemainder = 0;
    if (part == DecrementPage || part == IncrementPage)
        clipScrollTo(clip.scrollOffset + (part == DecrementPage ? -ClipVisibleRows : ClipVisibleRows));
    else
        clipScrollTo((int)round(MSG(double, sender, "doubleValue") * (clip.filteredCount - ClipVisibleRows)));
}

static bool clipCanSaveText(const ClipItem *it) {
    return it->text && it->text[0] && it->kind != ClipKindImage && it->kind != ClipKindFile &&
           it->kind != ClipKindDir && it->kind != ClipKindMulti;
}

static bool clipHandleKey(unsigned short code, unsigned long mods, bool isRepeat);

static void clipItemAction(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    static const unsigned short codes[] = {kVK_ANSI_C, kVK_ANSI_P, kVK_ANSI_S, kVK_ANSI_S, kVK_Delete};
    long index = MSG(long, sender, "tag");
    if (clip.visible && clipSelectedID() == MSG(uint64_t, GET(sender, "representedObject"), "unsignedLongLongValue") &&
        index >= 0 && index < 5)
        clipHandleKey(codes[index], (1UL << 20) | (index == 3 ? 1UL << 17 : 0), false);
}

static id clipActionsMenu(void) {
    id menu = MSG(id, GET(CLS("NSMenu"), "new"), "autorelease");
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    const ClipItem *it = &clip.items[clip.filtered[clip.selected]];
    id identity = ONE(id, CLS("NSNumber"), "numberWithUnsignedLongLong:", uint64_t, it->id);
    const char *labels[] = {clip.marked ? "Copy Selection" : "Copy", it->pinned ? "Unpin" : "Pin", "Save as Prompt",
                            "Save as Snippet", "Delete"};
    for (int i = 0; i < 5; i++) {
        id item = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
            menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR(labels[i]),
            sel_registerName("itemAction:"), STR(""));
        ONE(void, item, "setTag:", long, i);
        ONE(void, item, "setTarget:", id, clip.target);
        ONE(void, item, "setRepresentedObject:", id, identity);
        if (i == 2 || i == 3)
            ONE(void, item, "setEnabled:", BOOL, clipCanSaveText(it));
    }
    return menu;
}

static void clipMoreActions(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    if (!clip.filteredCount)
        return;
    clip.userMoved = true;
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        clipActionsMenu(), sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, CGPointZero, sender);
}

static void clipListMouseDown(id self, SEL cmd, id event) {
    (void)cmd;
    if (clip.preview)
        return;
    if (GET(clip.customField, "currentEditor"))
        ONE(BOOL, clip.panel, "makeFirstResponder:", id, clip.searchField);
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    CGRect bounds = rect(self, "bounds");
    double dy = bounds.size.height - 4 - pt.y;
    if (dy < 0)
        return;
    int row = (int)(dy / ClipRowH);
    int fi = clip.scrollOffset + row;
    if (row >= 0 && row < ClipVisibleRows && fi >= 0 && fi < clip.filteredCount) {
        unsigned long mods = MSG(unsigned long, event, "modifierFlags");
        if (MSG(long, event, "type") == 3 || (mods & (1UL << 18))) {
            clipSelectRow(fi, false);
            ((void (*)(id, SEL, id, id, id))objc_msgSend)((id)CLS("NSMenu"),
                                                          sel_registerName("popUpContextMenu:withEvent:forView:"),
                                                          clipActionsMenu(), event, self);
            return;
        }
        ClipItem *it = &clip.items[clip.filtered[fi]];
        double midY = bounds.size.height - 4 - (row + .5) * ClipRowH;
        if (!(mods & ((1UL << 17) | (1UL << 20)))) {
            if (CGRectContainsPoint(clipTagRect(midY), pt)) {
                clipSetFilter(ClipTypeFilter, it->kind, NULL);
                clipApplySearch();
                return;
            }
            if (it->appIcon && it->appName[0] && CGRectContainsPoint(clipAppRect(midY), pt)) {
                clipSetFilter(ClipAppFilter, 0, it->appName);
                clipApplySearch();
                return;
            }
        }
        if (mods & (1UL << 17)) {
            clipSelectRow(fi, true);
            return;
        }
        clip.userMoved = true;
        clip.selected = fi;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
        if (clip.marked || (mods & (1UL << 20)))
            clipToggleMark();
        else if (MSG(long, event, "clickCount") >= 1)
            clipCommitSelection(true);
    }
}

static void clipListMouseMoved(id self, SEL cmd, id event) {
    (void)cmd;
    if (clip.preview)
        return;
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    CGRect bounds = rect(self, "bounds");
    double dy = bounds.size.height - 4 - pt.y;
    int row = dy < 0 ? -1 : (int)(dy / ClipRowH);
    int fi = (row >= 0 && row < ClipVisibleRows && clip.scrollOffset + row < clip.filteredCount)
                 ? clip.scrollOffset + row
                 : -1;
    if (fi != clip.hoverRow) {
        clip.hoverRow = fi;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void clipListMouseExited(id self, SEL cmd, id event) {
    (void)cmd;
    (void)event;
    if (clip.hoverRow != -1) {
        clip.hoverRow = -1;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void clipListUpdateTracking(id self, SEL cmd) {
    (void)cmd;
    id areas = GET(self, "trackingAreas");
    unsigned long n = MSG(unsigned long, areas, "count");
    for (unsigned long i = 0; i < n; i++)
        ONE(void, self, "removeTrackingArea:", id, ONE(id, areas, "objectAtIndex:", unsigned long, i));
    CGRect bounds = rect(self, "bounds");
    unsigned long opts = 0x01 | 0x02 | 0x80 | 0x200;
    id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        GET(CLS("NSTrackingArea"), "alloc"), sel_registerName("initWithRect:options:owner:userInfo:"), bounds, opts,
        self, NULL);
    ONE(void, self, "addTrackingArea:", id, area);
    MSG(void, area, "release");
}

static void clipSearchChanged(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    if (note && clip.customField && GET(note, "object") == clip.customField) {
        clip.marksGen++;
        if (clip.visible && clip.combined)
            clipLayoutPreview();
        return;
    }
    if (!clip.searchField)
        return;
    id s = NULL;
    if (note) {
        id info = GET(note, "userInfo");
        id editor = info ? ONE(id, info, "objectForKey:", id, STR("NSFieldEditor")) : NULL;
        if (editor)
            s = GET(editor, "string");
    }
    if (!s)
        s = GET(clip.searchField, "stringValue");
    const char *utf8 = s ? MSG(const char *, s, "UTF8String") : "";
    clipUtf8Copy(utf8 ? utf8 : "", clip.query, sizeof clip.query, false);
    if (!MSG(BOOL, GET(clip.searchField, "currentEditor"), "hasMarkedText") && clipParsePrefixes(clip.query)) {
        ONE(void, clip.searchField, "setStringValue:", id, STR(clip.query));
        id editor = GET(clip.searchField, "currentEditor");
        if (editor) {
            ONE(void, editor, "setString:", id, STR(clip.query));
            ONE(void, editor, "setSelectedRange:", CFRange, CFRangeMake(MSG(long, GET(editor, "string"), "length"), 0));
        }
    }
    clipApplySearch();
}
