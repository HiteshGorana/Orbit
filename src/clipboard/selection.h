#pragma once

static void clipGroupChanged(void) {
    clip.marksGen++;
    clipLayoutPanel();
    ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}

static void clipToggleMark(void) {
    uint64_t itemID = clipSelectedID();
    if (!itemID)
        return;
    clip.userMoved = true;
    clip.rangeAnchor = -1;
    int i = clipMarkIndex(itemID);
    if (i < 0)
        clip.marks[clip.marked++] = itemID;
    else {
        clip.marked--;
        memmove(clip.marks + i, clip.marks + i + 1, (clip.marked - i) * sizeof *clip.marks);
    }
    clipGroupChanged();
}

static void clipTogglePin(void) {
    if (clip.selected < 0 || clip.selected >= clip.filteredCount)
        return;
    clip.userMoved = true;
    int idx = clip.filtered[clip.selected];
    clip.items[idx].pinned = !clip.items[idx].pinned;
    historyEdit(clip.items[idx].token, clip.items[idx].pinned);
    if (clip.pinnedOnly) {
        clipRebuildFilter(0);
        if (!clip.filteredCount)
            clip.preview = false;
        clipLayoutPanel();
    }
    clipResetHint();
    if (clip.listView)
        ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}

static void clipDeleteSelected(void) {
    if (clip.selected < 0 || clip.selected >= clip.filteredCount)
        return;
    int idx = clip.filtered[clip.selected];
    if (clipMarkIndex(clip.items[idx].id) >= 0)
        clipToggleMark();
    historyEdit(clip.items[idx].token, -1);
    clipRemoveAt(idx);
    clipRebuildFilter(0);
    if (clip.filteredCount == 0)
        clip.preview = false;
    clipLayoutPanel();
    if (clip.listView)
        ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}

static void clipSyncScroller(void) {
    int limit = clip.filteredCount - ClipVisibleRows;
    bool show = limit > 0 && !clip.preview;
    ONE(void, clip.scroller, "setHidden:", BOOL, !show);
    if (show) {
        ONE(void, clip.scroller, "setKnobProportion:", double, (double)ClipVisibleRows / clip.filteredCount);
        ONE(void, clip.scroller, "setDoubleValue:", double, (double)clip.scrollOffset / limit);
    }
}

static void clipSelectRow(int next, bool extend) {
    if (clip.filteredCount <= 0)
        return;
    clip.userMoved = true;
    if (next < 0)
        next = 0;
    if (next >= clip.filteredCount)
        next = clip.filteredCount - 1;
    if (extend) {
        // Rebuild only the range suffix so reversing direction preserves earlier picks.
        if (clip.rangeAnchor < 0) {
            clip.rangeAnchor = clip.selected;
            clip.rangeBase = clip.marked;
        }
        clip.marked = clip.rangeBase;
        int step = next < clip.rangeAnchor ? -1 : 1;
        for (int i = clip.rangeAnchor;; i += step) {
            uint64_t itemID = clip.items[clip.filtered[i]].id;
            if (clipMarkIndex(itemID) < 0)
                clip.marks[clip.marked++] = itemID;
            if (i == next)
                break;
        }
    } else {
        clip.rangeAnchor = -1;
    }
    clip.selected = next;
    if (clip.selected < clip.scrollOffset)
        clip.scrollOffset = clip.selected;
    if (clip.selected >= clip.scrollOffset + ClipVisibleRows)
        clip.scrollOffset = clip.selected - ClipVisibleRows + 1;
    if (extend) {
        clipGroupChanged();
        return;
    }
    if (clip.preview)
        clipLayoutPanel();
    else
        clipSyncScroller();
    if (clip.listView)
        ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}

static void clipMoveSelection(int delta) { clipSelectRow(clip.selected + delta, false); }
