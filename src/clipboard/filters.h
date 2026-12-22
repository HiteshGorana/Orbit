#pragma once

static void clipApplySearch(void) {
    clip.userMoved = true;
    clip.selected = 0;
    clip.scrollOffset = 0;
    clip.scrollRemainder = 0;
    clip.hoverRow = -1;
    clip.preview = false;
    clipResetHint();
    clipRebuildFilter(0);
    clipLayoutPanel();
    ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
}

static void clipFilterAction(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    int index = sender ? (int)MSG(long, sender, "tag") : clip.filterCount - 1;
    if (index < 0 || index >= clip.filterCount)
        return;
    clipRemoveFilter(index);
    clipApplySearch();
    if (!GET(clip.searchField, "currentEditor"))
        ONE(BOOL, clip.panel, "makeFirstResponder:", id, clip.searchField);
}

static void clipStyleFilters(void) {
    for (int i = 0; i < clip.filterCount; i++) {
        id chip = clip.chips[i];
        int key = clip.filters[i];
        id color = key == ClipTypeFilter ? clipTagBg(clip.typeFilter - 1) : orbitPanelBlue(.18);
        ONE(void, GET(chip, "layer"), "setBackgroundColor:", CGColorRef, MSG(CGColorRef, color, "CGColor"));
    }
}

static void clipLayoutFilters(double y) {
    double x = 48;
    for (int i = 0; i < ClipFilterCount; i++) {
        id chip = clip.chips[i];
        if (i >= clip.filterCount) {
            ONE(void, chip, "setHidden:", BOOL, YES);
            continue;
        }
        if (!chip) {
            chip = clip.chips[i] =
                orbitFilterButton(clipSurface.fxView, clip.target, sel_registerName("filterAction:"));
            ONE(void, chip, "setTag:", long, i);
        }
        if (!clip.filtersDirty) {
            CGRect frame = rect(chip, "frame");
            frame.origin.y = y + 1;
            ONE(void, chip, "setFrame:", CGRect, frame);
            x = CGRectGetMaxX(frame) + 5;
            continue;
        }
        int key = clip.filters[i];
        const char *name = key == ClipTypeFilter  ? clipKindTag(clip.typeFilter - 1)
                           : key == ClipAppFilter ? clip.source
                                                  : "Pinned";
        x = orbitLayoutFilter(chip, name, x, y);
    }
    if (clip.filtersDirty)
        clipStyleFilters();
    clip.filtersDirty = false;
    orbitLayoutSearch(clip.searchField, x, y, ClipW - 34);
}
