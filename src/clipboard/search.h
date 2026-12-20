#pragma once

static bool clipContainsCI(const char *hay, id needleNS) {
    if (!hay || !hay[0])
        return false;
    id hayNS = STR(hay);
    if (!hayNS)
        return false;
    return ONE(BOOL, hayNS, "localizedCaseInsensitiveContainsString:", id, needleNS);
}

static uint64_t clipSelectedID(void) {
    if (clip.selected >= 0 && clip.selected < clip.filteredCount)
        return clip.items[clip.filtered[clip.selected]].id;
    return 0;
}

static bool clipMatches(const ClipItem *it, id needle) {
    return !needle || clipContainsCI(it->text, needle) || clipContainsCI(it->appName, needle) ||
           clipContainsCI(clipKindTag(it->kind), needle);
}

static void clipRebuildFilter(uint64_t keepID) {
    clip.rangeAnchor = -1;
    clip.filteredCount = 0;
    id needleNS = clip.query[0] ? STR(clip.query) : NULL;
    int restored = -1;
    for (int i = 0; i < clip.count; i++) {
        const ClipItem *it = &clip.items[i];
        if (clipMatches(it, needleNS)) {
            if (keepID && it->id == keepID)
                restored = clip.filteredCount;
            clip.filtered[clip.filteredCount++] = i;
        }
    }
    if (restored >= 0)
        clip.selected = restored;
    if (clip.selected >= clip.filteredCount)
        clip.selected = clip.filteredCount > 0 ? clip.filteredCount - 1 : 0;
    if (clip.selected < 0)
        clip.selected = 0;
    if (clip.selected < clip.scrollOffset)
        clip.scrollOffset = clip.selected;
    if (clip.selected >= clip.scrollOffset + ClipVisibleRows)
        clip.scrollOffset = clip.selected - ClipVisibleRows + 1;
    if (clip.scrollOffset < 0)
        clip.scrollOffset = 0;
}
