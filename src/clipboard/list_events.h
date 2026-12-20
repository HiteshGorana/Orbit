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
    clip.userMoved = true;
    clip.selected = 0;
    clip.scrollOffset = 0;
    clip.scrollRemainder = 0;
    clip.hoverRow = -1;
    clip.preview = false;
    clipResetHint();
    clipRebuildFilter(0);
    clipLayoutPanel();
    if (clip.listView)
        ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}
