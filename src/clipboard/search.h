#pragma once

static uint64_t clipSelectedID(void) {
    if (clip.selected >= 0 && clip.selected < clip.filteredCount)
        return clip.items[clip.filtered[clip.selected]].id;
    return 0;
}

enum { ClipTypeFilter, ClipAppFilter, ClipPinFilter };

static void clipSetFilter(int key, int kind, const char *source) {
    for (int i = 0; i < clip.filterCount; i++)
        if (clip.filters[i] == key) {
            clip.filterCount--;
            memmove(clip.filters + i, clip.filters + i + 1, (clip.filterCount - i) * sizeof *clip.filters);
            break;
        }
    if (key == ClipTypeFilter)
        clip.typeFilter = kind + 1;
    else if (key == ClipAppFilter)
        clipUtf8Copy(source, clip.source, sizeof clip.source, false);
    else
        clip.pinnedOnly = true;
    clip.filters[clip.filterCount++] = key;
    clip.filtersDirty = true;
}

static void clipRemoveFilter(int index) {
    clip.filtersDirty = true;
    int key = clip.filters[index];
    if (key == ClipTypeFilter)
        clip.typeFilter = 0;
    else if (key == ClipAppFilter)
        clip.source[0] = 0;
    else
        clip.pinnedOnly = false;
    clip.filterCount--;
    memmove(clip.filters + index, clip.filters + index + 1, (clip.filterCount - index) * sizeof *clip.filters);
}

// Commit type and pin prefixes immediately. Leave an unfinished app name editable.
static bool clipParsePrefixes(char *query) {
    char *p = query;
    while (*p) {
        if (!strncasecmp(p, "app:", 4)) {
            char *name = p + 4;
            bool quoted = *name == '"';
            name += quoted;
            char *end = strchr(name, quoted ? '"' : ' ');
            if (!end || end == name)
                break;
            *end = 0;
            clipSetFilter(ClipAppFilter, 0, name);
            p = end + 1;
        } else {
            if (!strncasecmp(p, "pin:", 4))
                clipSetFilter(ClipPinFilter, 0, NULL);
            else {
                int kind = !strncasecmp(p, "img:", 4)   ? ClipKindImage
                           : !strncasecmp(p, "url:", 4) ? ClipKindURL
                           : !strncasecmp(p, "txt:", 4) ? ClipKindText
                                                        : -1;
                if (kind < 0)
                    break;
                clipSetFilter(ClipTypeFilter, kind, NULL);
            }
            p += 4;
        }
        while (*p == ' ')
            p++;
    }
    if (p == query)
        return false;
    memmove(query, p, strlen(p) + 1);
    return true;
}

static bool clipMatchesFilters(const ClipItem *it, id needle, id appNeedle) {
    if (clip.pinnedOnly && !it->pinned)
        return false;
    if (clip.typeFilter && it->kind + 1 != clip.typeFilter &&
        !(clip.typeFilter == ClipKindText + 1 && it->kind == ClipKindRTF))
        return false;
    if (appNeedle)
        return ONE(BOOL, STR(it->appName), "localizedCaseInsensitiveContainsString:", id, appNeedle);
    return (!clip.source[0] || !strcasecmp(clip.source, it->appName)) && clipMatches(it, needle);
}

static void clipRebuildFilter(uint64_t keepID) {
    clip.rangeAnchor = -1;
    clip.filteredCount = 0;
    bool editingApp = !strncasecmp(clip.query, "app:", 4);
    const char *appName = clip.query + 4;
    if (editingApp && *appName == '"')
        appName++;
    id appNeedle = editingApp && *appName ? STR(appName) : NULL;
    id needleNS = !editingApp && clip.query[0] ? STR(clip.query) : NULL;
    int restored = -1;
    for (int i = 0; i < clip.count; i++) {
        const ClipItem *it = &clip.items[i];
        if (clipMatchesFilters(it, needleNS, appNeedle)) {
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
    if (clip.scrollOffset > clip.filteredCount - ClipVisibleRows)
        clip.scrollOffset = clip.filteredCount - ClipVisibleRows;
    if (clip.scrollOffset < 0)
        clip.scrollOffset = 0;
}
