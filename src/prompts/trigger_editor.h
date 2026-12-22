#pragma once

static void pmSingleLine(id field) {
    ONE(void, field, "setUsesSingleLineMode:", BOOL, YES);
    id cell = GET(field, "cell");
    ONE(void, cell, "setWraps:", BOOL, NO);
    ONE(void, cell, "setScrollable:", BOOL, YES);
}

static void pmRebuildTriggerChips(void);
static void pmSyncAppPickerButtons(void);
static void pmCloseAppPicker(void);

static int pmParseTokenList(const char *src, char out[][64], int cap) {
    int count = 0;
    if (!src)
        return 0;
    const char *p = src;
    while (*p && count < cap) {
        while (*p == ' ' || *p == '\t' || *p == ',' || *p == '\n' || *p == '\r')
            p++;
        if (!*p)
            break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != ',' && *p != '\n' && *p != '\r')
            p++;
        size_t len = (size_t)(p - start);
        if (len >= 64)
            len = 63;
        memcpy(out[count], start, len);
        out[count][len] = '\0';
        count++;
    }
    return count;
}

static bool pmJoinTokenList(char tokens[][64], int count, char *out, size_t outSize) {
    out[0] = '\0';
    size_t pos = 0;
    for (int i = 0; i < count; i++) {
        if (!tokens[i][0])
            continue;
        size_t need = (pos ? 2 : 0) + strlen(tokens[i]);
        if (pos + need >= outSize)
            return false;
        if (pos) {
            out[pos++] = ',';
            out[pos++] = ' ';
        }
        size_t len = strlen(tokens[i]);
        memcpy(out + pos, tokens[i], len);
        pos += len;
        out[pos] = '\0';
    }
    return true;
}

static const char *pmRuleConflict(const TriggerRule *rule, const char *skip) {
    if (!rule->keys[0])
        return NULL;
    const char *sep = ", \t";
    if (!rule->keys[strspn(rule->keys, sep)] || strpbrk(rule->keys, "\r\n"))
        return "Invalid trigger";
    for (const char *p = rule->keys; *(p += strspn(p, sep)); p += strcspn(p, sep))
        if (strcspn(p, sep) >= TriggerBytes)
            return "Trigger too long";
    if (triggerConflicts(rule, rule))
        return "Duplicate or overlapping triggers";
    for (int i = 0; i < pm.store.count; i++) {
        PromptItem *it = &pm.store.items[i];
        if (strcmp(it->id, skip) && triggerConflicts(rule, &it->trigger))
            return it->title;
    }
    return NULL;
}

static void pmWriteChipsToField(void) {
    char joined[sizeof((TriggerRule){0}).keys];
    if (!pmJoinTokenList(pm.chips, pm.chipCount, joined, sizeof joined))
        return;
    ONE(void, pm.ruleFields[0], "setStringValue:", id, STR(joined));
}

static void pmSyncChipsFromField(void) {
    const char *s = pm.ruleFields[0] ? MSG(const char *, GET(pm.ruleFields[0], "stringValue"), "UTF8String") : "";
    pm.chipCount = pmParseTokenList(s, pm.chips, 16);
    pmRebuildTriggerChips();
}

static void pmStyleChipButton(id btn, bool conflict, bool focused) {
    id layer = GET(btn, "layer");
    if (!layer)
        return;
    id bg = conflict  ? ONE(id, GET(CLS("NSColor"), "systemOrangeColor"), "colorWithAlphaComponent:", double, 0.16)
            : focused ? orbitPanelBlue(0.22)
                      : uiInkColor(0.08);
    id border = conflict  ? ONE(id, GET(CLS("NSColor"), "systemOrangeColor"), "colorWithAlphaComponent:", double, 0.65)
                : focused ? orbitPanelBlue(0.50)
                          : uiInkColor(0.14);
    id fg = conflict ? GET(CLS("NSColor"), "systemOrangeColor") : uiInkColor(0.92);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, bg, "CGColor"));
    ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
    ONE(void, btn, "setContentTintColor:", id, fg);
}

static void pmRefreshChipPlaceholder(void) {
    if (!pm.chipEditField)
        return;
    id mono = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 11.5, 0.0);
    id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName};
    id vals[] = {mono, uiInkColor(0.45)};
    id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
    id ph = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                    sel_registerName("initWithString:attributes:"), STR(":sig"), attrs);
    ONE(void, pm.chipEditField, "setPlaceholderAttributedString:", id, ph);
    MSG(void, ph, "release");
}

static void pmRefreshRuleFields(void) {
    for (int i = 0; i < pm.chipCount; i++)
        if (pm.chipBtns[i])
            pmStyleChipButton(pm.chipBtns[i], pm.ruleConflict, i == pm.chipFocusIndex);
    if (pm.chipAddBtn)
        ONE(void, pm.chipAddBtn, "setContentTintColor:", id, uiInkColor(0.68));
    if (pm.chipEditBox) {
        id fl = GET(pm.chipEditBox, "layer");
        if (fl) {
            ONE(void, fl, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.08), "CGColor"));
            ONE(void, fl, "setBorderColor:", CGColorRef, MSG(CGColorRef, orbitPanelBlue(0.55), "CGColor"));
        }
    }
    if (pm.chipEditField) {
        ONE(void, pm.chipEditField, "setTextColor:", id, uiInkColor(0.92));
        pmRefreshChipPlaceholder();
    }
    if (pm.ruleLabels[0])
        ONE(void, pm.ruleLabels[0], "setTextColor:", id, uiInkColor(0.62));
    if (pm.ruleLabels[1])
        ONE(void, pm.ruleLabels[1], "setTextColor:", id, uiInkColor(0.62));
    if (pm.ruleLabels[2])
        ONE(void, pm.ruleLabels[2], "setTextColor:", id, uiInkColor(0.62));
    if (pm.advancedBtn)
        ONE(void, pm.advancedBtn, "setContentTintColor:", id, uiInkColor(0.62));
    pmSyncAppPickerButtons();
}

static void pmLayoutChipStrip(void) {
    if (!pm.chipWrap)
        return;
    double x = 0, gap = 6;
    for (int i = 0; i < 16; i++) {
        id b = pm.chipBtns[i];
        if (!b)
            continue;
        ONE(void, pm.chipRemove[i], "setHidden:", BOOL, YES);
        bool visible = i < pm.chipCount && i != pm.chipEditIndex;
        ONE(void, b, "setHidden:", BOOL, !visible);
        if (i < pm.chipCount) {
            id title = STR(pm.chips[i]);
            ONE(void, b, "setTitle:", id, title);
            MSG(void, b, "sizeToFit");
            double w = fmax(34, ceil(rect(b, "frame").size.width) + 14);
            id remove = pm.chipRemove[i];
            ONE(void, remove, "setHidden:", BOOL, !visible || !pm.snippets);
            if (pm.snippets && visible) {
                w += 15;
                ONE(void, remove, "setFrame:", CGRect, CGRectMake(x + w - 19, 1, 19, 22));
                ONE(void, b, "setTitle:", id, ONE(id, title, "stringByAppendingString:", id, STR("   ")));
            }
            if (visible)
                ONE(void, b, "setFrame:", CGRect, CGRectMake(x, 1, w, 22));
            else if (i == pm.chipEditIndex && pm.chipEditBox) {
                double ew = fmax(76, fmin(148, w + 24));
                ONE(void, pm.chipEditBox, "setFrame:", CGRect, CGRectMake(x, 1, ew, 22));
                ONE(void, pm.chipEditField, "setFrame:", CGRect, CGRectMake(7, 3, ew - 14, 16));
                w = ew;
            }
            pmStyleChipButton(b, pm.ruleConflict, i == pm.chipFocusIndex);
            x += w + gap;
        }
    }
    if (pm.chipEditIndex == pm.chipCount && pm.chipEditBox) {
        double ew = fmax(76, fmin(138, 360 - x));
        ONE(void, pm.chipEditBox, "setFrame:", CGRect, CGRectMake(x, 1, ew, 22));
        ONE(void, pm.chipEditField, "setFrame:", CGRect, CGRectMake(7, 3, ew - 14, 16));
        ONE(void, pm.chipEditBox, "setHidden:", BOOL, NO);
        ONE(void, pm.chipAddBtn, "setHidden:", BOOL, YES);
    } else {
        if (pm.chipEditBox)
            ONE(void, pm.chipEditBox, "setHidden:", BOOL, pm.chipEditIndex < 0);
        if (pm.chipAddBtn) {
            ONE(void, pm.chipAddBtn, "setHidden:", BOOL, pm.chipCount >= 16);
            ONE(void, pm.chipAddBtn, "setAlignment:", long, pm.chipCount ? 1 : 0);
            ONE(void, pm.chipAddBtn, "setFrame:", CGRect, CGRectMake(x, 1, 22, 22));
        }
    }
    id active = pm.chipEditIndex >= 0 ? pm.chipEditBox : pm.chipAddBtn;
    double end = fmax(x, CGRectGetMaxX(rect(active, "frame")));
    ONE(void, pm.chipWrap, "setFrameSize:", CGSize, CGSizeMake(fmax(pmWidth() - 98, end), 24));
    if (pm.chipEditIndex >= 0 || pm.chipFocusIndex >= 0) {
        id focus = pm.chipEditIndex >= 0 ? active : pm.chipBtns[pm.chipFocusIndex];
        ONE(BOOL, pm.chipWrap, "scrollRectToVisible:", CGRect, rect(focus, "frame"));
    }
}

static void pmRebuildTriggerChips(void) {
    if (!pm.chipWrap)
        return;
    pmLayoutChipStrip();
}

static void pmBeginChipEdit(int idx) {
    if (!pm.chipEditField || idx < 0 || idx > pm.chipCount || idx >= 16)
        return;
    pm.chipEditIndex = idx;
    pm.chipFocusIndex = idx < pm.chipCount ? idx : -1;
    ONE(void, pm.chipEditField, "setStringValue:", id, STR(idx < pm.chipCount ? pm.chips[idx] : ""));
    pmRefreshChipPlaceholder();
    pmLayoutChipStrip();
    ONE(void, pm.chipEditBox, "setHidden:", BOOL, NO);
    ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.chipEditField);
}

static void pmCommitChipEdit(bool cancel) {
    if (pm.chipEditIndex < 0)
        return;
    int idx = pm.chipEditIndex;
    if (!cancel && pm.chipEditField) {
        const char *raw = MSG(const char *, GET(pm.chipEditField, "stringValue"), "UTF8String");
        char parsed[16][64];
        int n = pmParseTokenList(raw, parsed, 16);
        int count = pm.chipCount - (idx < pm.chipCount) + n;
        size_t bytes = count ? 2 * (count - 1) : 0;
        for (int i = 0; i < pm.chipCount; i++)
            if (i != idx)
                bytes += strlen(pm.chips[i]);
        int tokens = 0;
        const char *sep = ", \t\r\n";
        for (const char *p = raw ? raw : ""; *(p += strspn(p, sep));) {
            size_t len = strcspn(p, sep);
            if (len >= TriggerBytes)
                bytes = sizeof pm.originalRule.keys;
            bytes += len;
            tokens++;
            p += len;
        }
        if (tokens != n || count > 16 || bytes >= sizeof pm.originalRule.keys) {
            pmSetHint("Use shorter or fewer triggers", true);
            ONE(void, pm.editorSaveBtn, "setEnabled:", BOOL, NO);
            return;
        }
        int tail = idx + (idx < pm.chipCount);
        if (tail < pm.chipCount)
            memmove(pm.chips + idx + n, pm.chips + tail, (pm.chipCount - tail) * sizeof pm.chips[0]);
        memcpy(pm.chips + idx, parsed, n * sizeof parsed[0]);
        pm.chipCount = count;
        pm.chipEditIndex = -1;
        pm.chipFocusIndex = -1;
        pmWriteChipsToField();
        pmSetEditorDraftState();
    }
    pm.chipEditIndex = -1;
    ONE(void, pm.chipEditBox, "setHidden:", BOOL, YES);
    pmLayoutChipStrip();
    pmRefreshEditorSaveBtn();
}

static void pmRemoveChip(int idx) {
    if (idx < 0 || idx >= pm.chipCount)
        return;
    for (int i = idx; i < pm.chipCount - 1; i++)
        strlcpy(pm.chips[i], pm.chips[i + 1], sizeof pm.chips[i]);
    pm.chipCount--;
    if (pm.chipFocusIndex >= pm.chipCount)
        pm.chipFocusIndex = pm.chipCount - 1;
    pmWriteChipsToField();
    pmLayoutChipStrip();
    pmSetEditorDraftState();
    pmRefreshEditorSaveBtn();
}

static id pmAppIconForBundleId(const char *bundleId) {
    if (!bundleId || !bundleId[0])
        return NULL;
    id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id url = ONE(id, ws, "URLForApplicationWithBundleIdentifier:", id, STR(bundleId));
    return url ? ONE(id, ws, "iconForFile:", id, GET(url, "path")) : NULL;
}

static void pmScanAppCatalog(void) {
    if (!pm.appCatalog)
        pm.appCatalog = GET(CLS("NSMutableArray"), "new");
    MSG(void, pm.appCatalog, "removeAllObjects");
    id seen = GET(CLS("NSMutableSet"), "new");
    id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id fm = GET(CLS("NSFileManager"), "defaultManager");
    // Running apps first (most relevant).
    id running = GET(ws, "runningApplications");
    for (unsigned long i = 0, n = MSG(unsigned long, running, "count"); i < n; i++) {
        id app = ONE(id, running, "objectAtIndex:", unsigned long, i);
        if (MSG(long, app, "activationPolicy") != 0)
            continue;
        id bid = GET(app, "bundleIdentifier");
        id name = GET(app, "localizedName");
        if (!bid || !name || ONE(BOOL, seen, "containsObject:", id, bid))
            continue;
        ONE(void, seen, "addObject:", id, bid);
        id icon = GET(app, "icon");
        id keys[] = {STR("name"), STR("bundleId"), STR("icon")};
        id vals[] = {name, bid, icon ? icon : GET(CLS("NSNull"), "null")};
        id row = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
        ONE(void, pm.appCatalog, "addObject:", id, row);
    }
    const char *dirs[] = {"/Applications", "/System/Applications", "/System/Applications/Utilities"};
    for (size_t d = 0; d < 3; d++) {
        id entries = ((id (*)(id, SEL, id, id))objc_msgSend)(fm, sel_registerName("contentsOfDirectoryAtPath:error:"),
                                                             STR(dirs[d]), NULL);
        if (!entries)
            continue;
        for (unsigned long i = 0, n = MSG(unsigned long, entries, "count"); i < n; i++) {
            id entry = ONE(id, entries, "objectAtIndex:", unsigned long, i);
            if (!ONE(BOOL, entry, "hasSuffix:", id, STR(".app")))
                continue;
            id full = ONE(id, STR(dirs[d]), "stringByAppendingPathComponent:", id, entry);
            id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id, full);
            id bid = bundle ? GET(bundle, "bundleIdentifier") : NULL;
            if (!bid || ONE(BOOL, seen, "containsObject:", id, bid))
                continue;
            ONE(void, seen, "addObject:", id, bid);
            id name = GET(entry, "stringByDeletingPathExtension");
            id icon = ONE(id, ws, "iconForFile:", id, full);
            id keys[] = {STR("name"), STR("bundleId"), STR("icon")};
            id vals[] = {name, bid, icon ? icon : GET(CLS("NSNull"), "null")};
            id row = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
                (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
            ONE(void, pm.appCatalog, "addObject:", id, row);
        }
    }
    // Include any custom/uninstalled bundle IDs already saved on the snippet.
    for (int f = 1; f <= 2; f++) {
        const char *s = pm.ruleFields[f] ? MSG(const char *, GET(pm.ruleFields[f], "stringValue"), "UTF8String") : "";
        char ids[16][64];
        int cnt = pmParseTokenList(s, ids, 16);
        for (int k = 0; k < cnt; k++) {
            id bid = STR(ids[k]);
            if (ONE(BOOL, seen, "containsObject:", id, bid))
                continue;
            ONE(void, seen, "addObject:", id, bid);
            id icon = pmAppIconForBundleId(ids[k]);
            id keys[] = {STR("name"), STR("bundleId"), STR("icon")};
            id vals[] = {bid, bid, icon ? icon : GET(CLS("NSNull"), "null")};
            id row = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
                (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
            ONE(void, pm.appCatalog, "addObject:", id, row);
        }
    }
    MSG(void, seen, "release");
    ((void (*)(id, SEL, long (^)(id, id)))objc_msgSend)(
        pm.appCatalog, sel_registerName("sortUsingComparator:"), ^long(id a, id b) {
          return (long)((long (*)(id, SEL, id))objc_msgSend)(ONE(id, a, "objectForKey:", id, STR("name")),
                                                             sel_registerName("localizedCaseInsensitiveCompare:"),
                                                             ONE(id, b, "objectForKey:", id, STR("name")));
        });
}

static bool pmAppSelected(int fieldIdx, const char *bundleId) {
    const char *s =
        pm.ruleFields[fieldIdx] ? MSG(const char *, GET(pm.ruleFields[fieldIdx], "stringValue"), "UTF8String") : "";
    char ids[16][64];
    int cnt = pmParseTokenList(s, ids, 16);
    for (int i = 0; i < cnt; i++)
        if (!strcasecmp(ids[i], bundleId))
            return true;
    return false;
}

static void pmToggleAppSelection(int fieldIdx, const char *bundleId) {
    const char *s =
        pm.ruleFields[fieldIdx] ? MSG(const char *, GET(pm.ruleFields[fieldIdx], "stringValue"), "UTF8String") : "";
    char ids[16][64];
    int cnt = pmParseTokenList(s, ids, 16);
    int found = -1;
    for (int i = 0; i < cnt; i++)
        if (!strcasecmp(ids[i], bundleId))
            found = i;
    if (found >= 0) {
        for (int i = found; i < cnt - 1; i++)
            strlcpy(ids[i], ids[i + 1], sizeof ids[i]);
        cnt--;
    } else if (cnt < 16) {
        strlcpy(ids[cnt++], bundleId, sizeof ids[0]);
    }
    char joined[sizeof((TriggerRule){0}).apps];
    if (!pmJoinTokenList(ids, cnt, joined, sizeof joined)) {
        pmSetHint("App list too long", true);
        return;
    }
    ONE(void, pm.ruleFields[fieldIdx], "setStringValue:", id, STR(joined));
    pmSyncAppPickerButtons();
    pmSetEditorDraftState();
}

static void pmAppDisplayName(const char *bundleId, char *out, size_t size) {
    id url =
        ONE(id, GET(CLS("NSWorkspace"), "sharedWorkspace"), "URLForApplicationWithBundleIdentifier:", id, STR(bundleId));
    id name = url ? GET(GET(url, "lastPathComponent"), "stringByDeletingPathExtension") : STR(bundleId);
    strlcpy(out, MSG(const char *, name, "UTF8String"), size);
}

static void pmAppendAppDetails(const char *heading, char ids[][64], int count, char *out, size_t size) {
    size_t pos = strlen(out);
    if (pos)
        pos += (size_t)snprintf(out + pos, pos < size ? size - pos : 0, "\n");
    pos += (size_t)snprintf(out + pos, pos < size ? size - pos : 0, "%s: ", heading);
    for (int i = 0; i < count && pos + 1 < size; i++) {
        char name[128];
        pmAppDisplayName(ids[i], name, sizeof name);
        if (i)
            pos += (size_t)snprintf(out + pos, size - pos, ", ");
        if (!strcmp(name, ids[i]))
            pos += (size_t)snprintf(out + pos, size - pos, "%s", ids[i]);
        else
            pos += (size_t)snprintf(out + pos, size - pos, "%s (%s)", name, ids[i]);
    }
}

static void pmScopeButton(id button, const char *apps, const char *excluded, bool preview) {
    char incIds[16][64], excIds[16][64];
    int incCount = pmParseTokenList(apps, incIds, 16);
    int excCount = pmParseTokenList(excluded, excIds, 16);
    char label[256], tip[1024] = "";
    id icon = incCount ? pmAppIconForBundleId(incIds[0]) : NULL;
    if (incCount && excCount) {
        snprintf(label, sizeof label, "%d allowed · %d excluded", incCount, excCount);
    } else if (incCount) {
        char first[128];
        pmAppDisplayName(incIds[0], first, sizeof first);
        if (incCount > 1)
            snprintf(label, sizeof label, "%s +%d", first, incCount - 1);
        else
            strlcpy(label, first, sizeof label);
    } else if (excCount) {
        char first[128];
        pmAppDisplayName(excIds[0], first, sizeof first);
        if (excCount > 1)
            snprintf(label, sizeof label, "All except %s +%d", first, excCount - 1);
        else
            snprintf(label, sizeof label, "All except %s", first);
    } else {
        strlcpy(label, "All Apps", sizeof label);
    }
    if (!preview)
        strlcat(label, " ▾", sizeof label);
    if (incCount)
        pmAppendAppDetails("Allowed", incIds, incCount, tip, sizeof tip);
    if (excCount)
        pmAppendAppDetails("Excluded", excIds, excCount, tip, sizeof tip);
    if (!tip[0])
        strlcpy(tip, "All Apps", sizeof tip);
    ONE(void, button, "setTitle:", id, STR(label));
    ONE(void, button, "setToolTip:", id, STR(tip));
    id copy = icon ? MSG(id, icon, "copy") : NULL;
    if (copy)
        ONE(void, copy, "setSize:", CGSize, CGSizeMake(pm.snippets ? 16 : 14, pm.snippets ? 16 : 14));
    ONE(void, button, "setImage:", id, copy);
    if (copy)
        MSG(void, copy, "release");
    ONE(void, button, "setImagePosition:", long, 2);
    ONE(void, button, "setImageHugsTitle:", BOOL, YES);
    ONE(void, button, "setContentTintColor:", id, uiInkColor(.86));
    MSG(void, button, "sizeToFit");
    ONE(void, button, "setFrameSize:", CGSize,
        CGSizeMake(fmin(320, fmax(76, ceil(rect(button, "frame").size.width) + 6)), 22));
}

static void pmSyncAppPickerButtons(void) {
    if (!pm.appsBtn)
        return;
    const char *apps = MSG(const char *, GET(pm.ruleFields[1], "stringValue"), "UTF8String");
    const char *excluded = MSG(const char *, GET(pm.ruleFields[2], "stringValue"), "UTF8String");
    pmScopeButton(pm.appsBtn, apps, pm.snippets ? excluded : "", false);
    if (!pm.snippets) {
        pmScopeButton(pm.excludeBtn, excluded, "", false);
        if (!*excluded)
            ONE(void, pm.excludeBtn, "setTitle:", id, STR("None ▾"));
        if (!*apps)
            ONE(void, pm.appsBtn, "setTitle:", id, STR("All apps ▾"));
    }
}

static void pmFilterAppCatalog(void) {
    if (!pm.appFiltered)
        pm.appFiltered = GET(CLS("NSMutableArray"), "new");
    MSG(void, pm.appFiltered, "removeAllObjects");
    const char *q = pm.appSearchField ? MSG(const char *, GET(pm.appSearchField, "stringValue"), "UTF8String") : "";
    while (q && *q == ' ')
        q++;
    id qNS = q && *q ? STR(q) : NULL;
    for (unsigned long i = 0, n = MSG(unsigned long, pm.appCatalog, "count"); i < n; i++) {
        id row = ONE(id, pm.appCatalog, "objectAtIndex:", unsigned long, i);
        if (qNS) {
            id name = ONE(id, row, "objectForKey:", id, STR("name"));
            id bid = ONE(id, row, "objectForKey:", id, STR("bundleId"));
            PmRange r1 = ((PmRange (*)(id, SEL, id, unsigned long))objc_msgSend)(
                name, sel_registerName("rangeOfString:options:"), qNS, 1UL);
            PmRange r2 = ((PmRange (*)(id, SEL, id, unsigned long))objc_msgSend)(
                bid, sel_registerName("rangeOfString:options:"), qNS, 1UL);
            if (!r1.length && !r2.length)
                continue;
        }
        ONE(void, pm.appFiltered, "addObject:", id, row);
    }
    if (pm.appTable)
        MSG(void, pm.appTable, "reloadData");
}

static long pmAppTableRows(id self, SEL cmd, id table) {
    (void)self;
    (void)cmd;
    (void)table;
    return pm.appFiltered ? (long)MSG(unsigned long, pm.appFiltered, "count") : 0;
}

static id pmAppTableViewForCol(id self, SEL cmd, id table, id col, long rowIdx) {
    (void)self;
    (void)cmd;
    (void)table;
    (void)col;
    if (!pm.appFiltered || rowIdx < 0 || rowIdx >= (long)MSG(unsigned long, pm.appFiltered, "count"))
        return NULL;
    id row = ONE(id, pm.appFiltered, "objectAtIndex:", unsigned long, (unsigned long)rowIdx);
    id name = ONE(id, row, "objectForKey:", id, STR("name"));
    id bid = ONE(id, row, "objectForKey:", id, STR("bundleId"));
    id icon = ONE(id, row, "objectForKey:", id, STR("icon"));
    const char *bidStr = MSG(const char *, bid, "UTF8String");
    bool checked = pmAppSelected(pm.appPickerTarget, bidStr);

    id cell = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 240, 28));
    if (icon && icon != GET(CLS("NSNull"), "null")) {
        id iv = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, icon);
        ONE(void, iv, "setFrame:", CGRect, CGRectMake(6, 6, 16, 16));
        ONE(void, iv, "setImageScaling:", long, 3);
        ONE(void, cell, "addSubview:", id, iv);
    }
    id nl = panelLabel(cell, name, CGRectMake(28, 6, 178, 16), uiInkColor(0.92), 12);
    ONE(void, nl, "setLineBreakMode:", long, 4);
    ONE(void, cell, "setToolTip:", id, bid);
    if (checked) {
        id chk =
            ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, clipSymbol("checkmark", "Selected", 11.0, 0.35));
        ONE(void, chk, "setFrame:", CGRect, CGRectMake(214, 7, 14, 14));
        ONE(void, chk, "setContentTintColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
        ONE(void, cell, "addSubview:", id, chk);
    }
    return MSG(id, cell, "autorelease");
}

static void pmAppTableClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    long rowIdx = MSG(long, pm.appTable, "clickedRow");
    if (rowIdx < 0 || !pm.appFiltered || rowIdx >= (long)MSG(unsigned long, pm.appFiltered, "count"))
        return;
    id row = ONE(id, pm.appFiltered, "objectAtIndex:", unsigned long, (unsigned long)rowIdx);
    const char *bid = MSG(const char *, ONE(id, row, "objectForKey:", id, STR("bundleId")), "UTF8String");
    if (bid) {
        if (pm.snippets)
            ONE(void, pm.appMode, "setSelectedSegment:", long, pm.appPickerTarget);
        pmToggleAppSelection(pm.appPickerTarget, bid);
        MSG(void, pm.appTable, "reloadData");
    }
}

static void pmCloseAppPicker(void) {
    if (pm.appPopover && MSG(BOOL, pm.appPopover, "isShown"))
        ONE(void, pm.appPopover, "performClose:", id, NULL);
}

static void pmOpenAppPicker(id sender, int fieldIdx) {
    pm.appPickerTarget = fieldIdx;
    pmScanAppCatalog();
    if (!pm.appPopover) {
        pm.appPopover = GET(CLS("NSPopover"), "new");
        ONE(void, pm.appPopover, "setBehavior:", long, 1); // NSPopoverBehaviorTransient
        ONE(void, pm.appPopover, "setContentSize:", CGSize, CGSizeMake(252, 240));
        id vc = GET(CLS("NSViewController"), "new");
        id root = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 252, 240));
        id search = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectMake(10, 206, 232, 24));
        ONE(void, search, "setPlaceholderString:", id, STR("Search apps…"));
        ONE(void, search, "setBezeled:", BOOL, NO);
        ONE(void, search, "setBordered:", BOOL, NO);
        ONE(void, search, "setDrawsBackground:", BOOL, NO);
        ONE(void, search, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(search, "layer"), "setCornerRadius:", double, 5.);
        ONE(void, GET(search, "layer"), "setBorderWidth:", double, 1.);
        ONE(void, GET(search, "layer"), "setBackgroundColor:", CGColorRef,
            MSG(CGColorRef, uiInkColor(0.06), "CGColor"));
        ONE(void, GET(search, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.12), "CGColor"));
        ONE(void, search, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12));
        ONE(void, search, "setDelegate:", id, pm.target);
        pmSingleLine(search);
        ONE(void, root, "addSubview:", id, search);
        pm.appSearchField = search;

        uiDivider(root, CGRectMake(0, 198, 252, 1));
        id scroll = ONE(id, GET(CLS("NSScrollView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(4, 34, 244, 160));
        ONE(void, scroll, "setHasVerticalScroller:", BOOL, YES);
        ONE(void, scroll, "setAutohidesScrollers:", BOOL, YES);
        ONE(void, scroll, "setDrawsBackground:", BOOL, NO);
        id table = ONE(id, GET(CLS("NSTableView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 236, 160));
        ONE(void, table, "setHeaderView:", id, NULL);
        ONE(void, table, "setRowHeight:", double, 28.);
        ONE(void, table, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
        ONE(void, table, "setDataSource:", id, pm.target);
        ONE(void, table, "setDelegate:", id, pm.target);
        ONE(void, table, "setTarget:", id, pm.target);
        ONE(void, table, "setAction:", SEL, sel_registerName("pmAppTableClick:"));
        id col = ONE(id, GET(CLS("NSTableColumn"), "alloc"), "initWithIdentifier:", id, STR("app"));
        ONE(void, col, "setWidth:", double, 232.);
        ONE(void, table, "addTableColumn:", id, col);
        MSG(void, col, "release");
        ONE(void, scroll, "setDocumentView:", id, table);
        ONE(void, root, "addSubview:", id, scroll);
        pm.appTable = table;

        uiDivider(root, CGRectMake(0, 32, 252, 1));
        pm.appClearBtn =
            pmMakeFlatButton(CGRectMake(10, 4, 72, 24), "All apps", "pmAppPickerClear:", 11.5, uiInkColor(0.62));
        ONE(void, pm.appClearBtn, "setAlignment:", long, 0);
        ONE(void, root, "addSubview:", id, pm.appClearBtn);
        pm.appDoneBtn = pmMakeFlatButton(CGRectMake(188, 4, 54, 24), "Done", "pmAppPickerDone:", 11.5,
                                         GET(CLS("NSColor"), "systemBlueColor"));
        ONE(void, pm.appDoneBtn, "setAlignment:", long, 2);
        ONE(void, root, "addSubview:", id, pm.appDoneBtn);
        ONE(void, vc, "setView:", id, root);
        ONE(void, pm.appPopover, "setContentViewController:", id, vc);
        MSG(void, search, "release");
        MSG(void, table, "release");
        MSG(void, scroll, "release");
        MSG(void, root, "release");
        MSG(void, vc, "release");
    }
    id root = GET(GET(pm.appPopover, "contentViewController"), "view");
    if (pm.snippets && !pm.appMode) {
        id labels = GET(CLS("NSMutableArray"), "array");
        ONE(void, labels, "addObject:", id, STR("All Apps"));
        ONE(void, labels, "addObject:", id, STR("Include"));
        ONE(void, labels, "addObject:", id, STR("Exclude"));
        pm.appMode = ((id (*)(id, SEL, id, long, id, SEL))objc_msgSend)(
            (id)CLS("NSSegmentedControl"), sel_registerName("segmentedControlWithLabels:trackingMode:target:action:"),
            labels, 0, pm.target, sel_registerName("pmAppMode:"));
        ONE(void, pm.appMode, "setFrame:", CGRect, CGRectMake(8, 239, 236, 27));
        ONE(void, root, "addSubview:", id, pm.appMode);
    }
    ONE(void, pm.appMode, "setHidden:", BOOL, !pm.snippets);
    ONE(void, pm.appPopover, "setContentSize:", CGSize, CGSizeMake(252, pm.snippets ? 274 : 240));
    if (pm.snippets) {
        bool includes = MSG(unsigned long, GET(pm.ruleFields[1], "stringValue"), "length");
        bool excludes = MSG(unsigned long, GET(pm.ruleFields[2], "stringValue"), "length");
        pm.appPickerTarget = excludes && !includes ? 2 : 1;
        ONE(void, pm.appMode, "setSelectedSegment:", long, includes || excludes ? pm.appPickerTarget : 0);
    }
    ONE(void, pm.appClearBtn, "setTitle:", id, STR(!pm.snippets && fieldIdx == 1 ? "All apps" : "Clear"));
    ONE(void, pm.appSearchField, "setStringValue:", id, STR(""));
    pmFilterAppCatalog();
    ((void (*)(id, SEL, CGRect, id, unsigned long))objc_msgSend)(
        pm.appPopover, sel_registerName("showRelativeToRect:ofView:preferredEdge:"), rect(sender, "bounds"), sender,
        1UL);
}

static void pmMakeTriggerEditor(id parent) {
    const char *labels[] = {"Triggers", "Apps", "Exclude"};
    for (int i = 0; i < 3; i++) {
        pm.ruleLabels[i] = panelLabel(parent, STR(labels[i]), CGRectZero, uiInkColor(.62), 12);
        // Hidden backing fields preserve compatibility with Rule validation, drafts, and tests.
        id field = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
        ONE(void, field, "setHidden:", BOOL, YES);
        ONE(void, parent, "addSubview:", id, field);
        pm.ruleFields[i] = field;
    }

    pm.conflictLabel = panelLabel(parent, STR(""), CGRectZero, GET(CLS("NSColor"), "systemOrangeColor"), 11);
    ONE(void, pm.conflictLabel, "setHidden:", BOOL, YES);
    // Trigger chip strip
    id chipWrap = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
    pm.chipScroll = GET(CLS("NSScrollView"), "new");
    ONE(void, pm.chipScroll, "setDrawsBackground:", BOOL, NO);
    ONE(void, pm.chipScroll, "setDocumentView:", id, chipWrap);
    ONE(void, parent, "addSubview:", id, pm.chipScroll);
    MSG(void, pm.chipScroll, "release");
    pm.chipWrap = chipWrap;
    MSG(void, chipWrap, "release");

    id mono = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 11.5, 0.0);
    for (int i = 0; i < 16; i++) {
        id b = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)CLS("NSButton"),
                                                            sel_registerName("buttonWithTitle:target:action:"), STR(""),
                                                            pm.target, sel_registerName("pmChipClick:"));
        ONE(void, b, "setTag:", long, i);
        ONE(void, b, "setBordered:", BOOL, NO);
        ONE(void, b, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(b, "layer"), "setCornerRadius:", double, 5.);
        ONE(void, GET(b, "layer"), "setBorderWidth:", double, 0.5);
        ONE(void, b, "setFont:", id, mono);
        ONE(void, b, "setToolTip:", id, STR("Click to edit trigger"));
        ONE(void, b, "setHidden:", BOOL, YES);
        ONE(void, chipWrap, "addSubview:", id, b);
        pm.chipBtns[i] = b;
        id remove = pmMakeFlatButton(CGRectZero, "×", "pmRemoveChip:", 12, uiInkColor(.8));
        ONE(void, remove, "setTag:", long, i);
        ONE(void, remove, "setAccessibilityLabel:", id, STR("Remove trigger"));
        ONE(void, chipWrap, "addSubview:", id, remove);
        pm.chipRemove[i] = remove;
    }
    id addBtn = pmMakeFlatButton(CGRectZero, "+", "pmChipAdd:", 15.0, uiInkColor(0.68));
    ONE(void, addBtn, "setToolTip:", id, STR("Add trigger"));
    ONE(void, addBtn, "setAccessibilityLabel:", id, STR("Add trigger"));
    ONE(void, chipWrap, "addSubview:", id, addBtn);
    pm.chipAddBtn = addBtn;

    id editBox = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
    ONE(void, editBox, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(editBox, "layer"), "setCornerRadius:", double, 5.);
    ONE(void, GET(editBox, "layer"), "setBorderWidth:", double, 1.);
    ONE(void, editBox, "setHidden:", BOOL, YES);
    ONE(void, chipWrap, "addSubview:", id, editBox);
    pm.chipEditBox = editBox;
    MSG(void, editBox, "release");

    id editField = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
    ONE(void, editField, "setBezeled:", BOOL, NO);
    ONE(void, editField, "setBordered:", BOOL, NO);
    ONE(void, editField, "setDrawsBackground:", BOOL, NO);
    ONE(void, editField, "setFocusRingType:", long, 1);
    ONE(void, editField, "setFont:", id, mono);
    ONE(void, editField, "setDelegate:", id, pm.target);
    pmSingleLine(editField);
    ONE(void, editBox, "addSubview:", id, editField);
    pm.chipEditField = editField;
    MSG(void, editField, "release");

    pm.appsBtn = pmMakeFlatButton(CGRectZero, "All apps ▾", "pmAppsPicker:", 12.0, uiInkColor(0.82));
    ONE(void, pm.appsBtn, "setAlignment:", long, 0);
    ONE(void, parent, "addSubview:", id, pm.appsBtn);

    pm.excludeBtn = pmMakeFlatButton(CGRectZero, "None ▾", "pmExcludePicker:", 12.0, uiInkColor(0.82));
    ONE(void, pm.excludeBtn, "setAlignment:", long, 0);
    ONE(void, parent, "addSubview:", id, pm.excludeBtn);

    pm.advancedBtn = pmMakeFlatButton(CGRectZero, "Advanced ›", "pmAdvanced:", 12.0, uiInkColor(.62));
    ONE(void, pm.advancedBtn, "setAlignment:", long, 2);
    ONE(void, parent, "addSubview:", id, pm.advancedBtn);

    const char *options[] = {"Match case", "Whole word", "After Space", "Disabled"};
    for (int i = 0; i < 4; i++) {
        id button = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
            (id)CLS("NSButton"), sel_registerName("checkboxWithTitle:target:action:"), STR(options[i]), pm.target,
            sel_registerName("pmRuleChange:"));
        ONE(void, button, "setFrame:", CGRect, CGRectMake(16 + i * 107, 0, 106, 22));
        ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.5));
        ONE(void, parent, "addSubview:", id, button);
        pm.options[i] = button;
    }
    pm.chipEditIndex = -1;
    pm.chipFocusIndex = -1;
    pmRefreshRuleFields();
}

static void pmCenterY(id view, double midY, double height) {
    CGRect f = rect(view, "frame");
    ONE(void, view, "setFrame:", CGRect, CGRectMake(f.origin.x, round(midY - height * 0.5), f.size.width, height));
}

static void pmRuleLayout(double height) {
    // Title row at top
    double titleMidY = height - 24;
    MSG(void, pm.editorTitle, "sizeToFit");
    double th = ceil(rect(pm.editorTitle, "frame").size.height);
    ONE(void, pm.editorTitle, "setFrame:", CGRect, CGRectMake(16, round(titleMidY - th * 0.5), pmWidth() - 170, th));
    ONE(void, pm.editorFolderBtn, "setFrame:", CGRect,
        CGRectMake(pmWidth() - 16 - 130, round(titleMidY - 11), 130, 22));

    bool collapsed = !pm.snippets && !pm.advanced;
    id controls[] = {pm.ruleLabels[0], pm.ruleLabels[1], pm.chipWrap, pm.chipScroll, pm.appsBtn};
    for (size_t i = 0; i < sizeof controls / sizeof *controls; i++)
        ONE(void, controls[i], "setHidden:", BOOL, collapsed);
    // Triggers row
    double trigMidY = titleMidY - 30;
    MSG(void, pm.ruleLabels[0], "sizeToFit");
    double lh = ceil(rect(pm.ruleLabels[0], "frame").size.height);
    ONE(void, pm.ruleLabels[0], "setFrame:", CGRect, CGRectMake(16, round(trigMidY - lh * 0.5), 62, lh));
    ONE(void, pm.chipScroll, "setFrame:", CGRect, CGRectMake(82, round(trigMidY - 12), pmWidth() - 98, 24));
    pmLayoutChipStrip();

    // Apps row + right-aligned Advanced toggle
    ONE(void, pm.conflictLabel, "setFrame:", CGRect, CGRectMake(82, trigMidY - 33, pmWidth() - 100, 17));
    double appsMidY = trigMidY - 28 - (pm.snippets && pm.ruleConflict ? 20 : 0);
    ONE(void, pm.ruleLabels[1], "setFrame:", CGRect, CGRectMake(16, round(appsMidY - lh * 0.5), 62, lh));
    ONE(void, pm.appsBtn, "setFrameOrigin:", CGPoint, CGPointMake(82, 0));
    pmCenterY(pm.appsBtn, appsMidY, 22);
    ONE(void, pm.advancedBtn, "setFrame:", CGRect,
        CGRectMake(pmWidth() - 16 - 86, collapsed ? 9 : round(appsMidY - 11), 86, 22));
    ONE(void, pm.advancedBtn, "setTitle:", id, STR(pm.advanced ? "Advanced ⌄" : "Advanced ›"));

    double sepY = collapsed ? height - 44 : appsMidY - 22;
    if (pm.advanced) {
        double exMidY = appsMidY - 28;
        ONE(void, pm.ruleLabels[2], "setFrame:", CGRect, CGRectMake(16, round(exMidY - lh * 0.5), 62, lh));
        ONE(void, pm.excludeBtn, "setFrameOrigin:", CGPoint, CGPointMake(82, 0));
        pmCenterY(pm.excludeBtn, exMidY, 22);
        double optY = exMidY - (pm.snippets ? 10 : 36);
        for (int i = 0; i < 4; i++)
            ONE(void, pm.options[i], "setFrame:", CGRect,
                CGRectMake(16 + i * (pm.snippets ? 150 : 107), round(optY), pm.snippets ? 146 : 106, 22));
        sepY = optY - 10;
    }
    ONE(void, pm.ruleLabels[2], "setHidden:", BOOL, pm.snippets || !pm.advanced);
    ONE(void, pm.excludeBtn, "setHidden:", BOOL, pm.snippets || !pm.advanced);
    for (int i = 0; i < 4; i++)
        ONE(void, pm.options[i], "setHidden:", BOOL, !pm.advanced);

    if (pm.editorSep)
        ONE(void, pm.editorSep, "setFrame:", CGRect, CGRectMake(16, round(sepY), pmWidth() - 32, 1));
    if (pm.editorScroll) {
        double scrollH = fmax(60, round(sepY) - 46);
        ONE(void, pm.editorScroll, "setFrame:", CGRect, CGRectMake(12, 36, pmWidth() - 24, scrollH));
        if (pm.editorPlaceholder)
            ONE(void, pm.editorPlaceholder, "setFrame:", CGRect, CGRectMake(8, 6, pmWidth() - 44, 18));
    }
}

static void pmLoadRule(TriggerRule rule) {
    pm.advanced = false;
    pm.ruleConflict = false;
    ONE(void, pm.conflictLabel, "setHidden:", BOOL, YES);
    ONE(void, pm.options[2], "setTitle:", id, STR(pm.snippets ? "Expand after space" : "After Space"));
    pm.chipEditIndex = -1;
    pm.chipFocusIndex = -1;
    pmCloseAppPicker();
    const char *values[] = {rule.keys, rule.apps, rule.excluded};
    for (int i = 0; i < 3; i++)
        ONE(void, pm.ruleFields[i], "setStringValue:", id, STR(values[i]));
    for (int i = 0; i < 4; i++)
        ONE(void, pm.options[i], "setState:", long, (rule.flags >> i) & 1);
    pmSyncChipsFromField();
    ONE(void, pm.chipWrap, "scrollPoint:", CGPoint, CGPointZero);
    pmSyncAppPickerButtons();
}

static bool pmReadRule(TriggerRule *rule) {
    *rule = (TriggerRule){0};
    char *values[] = {rule->keys, rule->apps, rule->excluded};
    for (int i = 0; i < 3; i++) {
        const char *s = MSG(const char *, GET(pm.ruleFields[i], "stringValue"), "UTF8String");
        if (!s || strlcpy(values[i], s, sizeof rule->keys) >= sizeof rule->keys)
            return false;
    }
    for (int i = 0; i < 4; i++)
        if (MSG(long, pm.options[i], "state"))
            rule->flags |= 1u << i;
    return true;
}
