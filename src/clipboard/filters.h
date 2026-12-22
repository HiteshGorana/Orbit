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
            chip = clip.chips[i] = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
                (id)CLS("NSButton"), sel_registerName("buttonWithTitle:target:action:"), STR(""), clip.target,
                sel_registerName("filterAction:"));
            ONE(void, chip, "setTag:", long, i);
            ONE(void, chip, "setBordered:", BOOL, NO);
            ONE(void, chip, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.));
            ONE(void, chip, "setWantsLayer:", BOOL, YES);
            ONE(void, GET(chip, "layer"), "setCornerRadius:", double, 5.);
            ONE(void, GET(chip, "cell"), "setLineBreakMode:", long, 5);
            ONE(void, clipSurface.fxView, "addSubview:", id, chip);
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
        char text[96];
        snprintf(text, sizeof text, "%s  ×", name);
        ONE(void, chip, "setTitle:", id, STR(text));
        snprintf(text, sizeof text, "Remove %s filter", name);
        ONE(void, chip, "setAccessibilityLabel:", id, STR(text));
        ONE(void, chip, "setToolTip:", id, STR(text));
        double width = fmin(130, ceil(MSG(CGSize, chip, "intrinsicContentSize").width) + 10);
        ONE(void, chip, "setFrame:", CGRect, CGRectMake(x, y + 1, width, 20));
        ONE(void, chip, "setHidden:", BOOL, NO);
        x += width + 5;
    }
    if (clip.filtersDirty)
        clipStyleFilters();
    clip.filtersDirty = false;
    // Borderless NSTextField draws at the top of its frame. Center its native line beside the chips.
    double height = ceil(MSG(CGSize, clip.searchField, "intrinsicContentSize").height);
    ONE(void, clip.searchField, "setFrame:", CGRect, CGRectMake(x, y + (22 - height) / 2, ClipW - 34 - x, height));
}
