#pragma once

// Keep active/frontmost app first, then running apps. Scan installed apps only once per search session.
static void ruleFolder(id folder, bool includeFolders) {
    id fm = GET(CLS("NSFileManager"), "defaultManager");
    id files = ((id (*)(id, SEL, id, id *))objc_msgSend)(fm, sel_registerName("contentsOfDirectoryAtPath:error:"),
                                                         folder, NULL);
    files = ONE(id, files, "sortedArrayUsingSelector:", SEL, sel_registerName("localizedCaseInsensitiveCompare:"));
    for (unsigned long i = 0; i < MSG(unsigned long, files, "count"); i++) {
        id file = ONE(id, files, "objectAtIndex:", unsigned long, i);
        if (ONE(BOOL, file, "hasPrefix:", id, STR(".")))
            continue;
        id path = ONE(id, folder, "stringByAppendingPathComponent:", id, file);
        if (!ruleAppPath(path)) {
            BOOL dir = NO;
            if (!includeFolders ||
                !((BOOL (*)(id, SEL, id, BOOL *))objc_msgSend)(fm, sel_registerName("fileExistsAtPath:isDirectory:"),
                                                               path, &dir) ||
                !dir)
                continue;
        }
        ONE(void, rulesUI.apps, "addObject:", id, path);
    }
}

static void filterRuleApps(void) {
    id query = GET(rulesUI.panel.searchField, "stringValue");
    bool searching = MSG(unsigned long, query, "length") != 0;
    if (searching && !rulesUI.directory && !rulesUI.installed) {
        const char *folders[] = {"/Applications", "/System/Applications", "/System/Applications/Utilities",
                                 "/Applications/Utilities", "~/Applications"};
        for (size_t i = 0; i < sizeof folders / sizeof *folders; i++)
            ruleFolder(GET(STR(folders[i]), "stringByExpandingTildeInPath"), false);
        rulesUI.installed = true;
    }
    MSG(void, rulesUI.matches, "removeAllObjects");
    if (rulesUI.directory)
        ONE(void, rulesUI.matches, "addObject:", id, GET(rulesUI.directory, "stringByDeletingLastPathComponent"));
    id paths = GET(rulesUI.apps, "objectEnumerator");
    for (id path = GET(paths, "nextObject"); path; path = GET(paths, "nextObject")) {
        if (!searching && !rulesUI.directory && MSG(unsigned long, rulesUI.matches, "count") >= rulesUI.running)
            break;
        if (!searching ||
            ONE(BOOL, GET(path, "lastPathComponent"), "localizedCaseInsensitiveContainsString:", id, query))
            ONE(void, rulesUI.matches, "addObject:", id, path);
    }
    rulesUI.rows = (int)MSG(unsigned long, rulesUI.matches, "count");
    MSG(void, rulesUI.table, "reloadData");
    layoutRulesPanel();
    selectRuleRow(rulesUI.directory && rulesUI.rows > 1 ? 1 : 0);
    ruleSelection(NULL, NULL, NULL);
    ONE(void, rulesUI.message, "setStringValue:", id,
        rulesUI.directory ? rulesUI.directory
                          : STR(searching && !rulesUI.rows ? "No matches. Browse for an app." : ""));
}

static void loadRuleApps(id folder) {
    MSG(void, folder, "retain");
    MSG(void, rulesUI.directory, "release");
    rulesUI.directory = folder;
    ONE(void, rulesUI.browse, "setHidden:", BOOL, folder != NULL);
    bool back = folder || rulesUI.replacing || cfg.ruleCount;
    ruleHint(folder ? "↵ Open   Esc Back" : back ? "↵ Choose   Esc Back" : "↵ Choose   Esc Close");
    rulesUI.installed = false;
    MSG(void, rulesUI.apps, "removeAllObjects");
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR(""));
    if (folder)
        ruleFolder(folder, true);
    else {
        if (rulesUI.frontPath)
            ONE(void, rulesUI.apps, "addObject:", id, rulesUI.frontPath);
        id apps = GET(GET(rulesWorkspace(), "runningApplications"), "objectEnumerator");
        for (id a = GET(apps, "nextObject"); a; a = GET(apps, "nextObject")) {
            id path = GET(GET(a, "bundleURL"), "path");
            if (path && !MSG(long, a, "activationPolicy") && GET(a, "bundleIdentifier"))
                ONE(void, rulesUI.apps, "addObject:", id, path);
        }
        rulesUI.running = MSG(unsigned long, rulesUI.apps, "count");
    }
    filterRuleApps();
    ONE(BOOL, rulesUI.panel.panel, "makeFirstResponder:", id, rulesUI.panel.searchField);
}

static void updateRuleSave(void);
static void ruleTextChanged(id self, SEL sel, id note) {
    (void)self;
    (void)sel;
    if (rulesUI.page == RulesEditor) {
        updateRuleSave();
        return;
    }
    if (GET(note, "object") != rulesUI.panel.searchField)
        return;
    if (rulesUI.page == RulesPicker)
        filterRuleApps();
    else if (rulesUI.page == RulesList)
        refreshRules(-1);
}

static void showPickedApp(id bundle) {
    ONE(void, rulesUI.icon, "setImage:", id, ruleIcon(bundle));
    ONE(void, rulesUI.bundle, "setStringValue:", id, bundle);
    ONE(void, rulesUI.name, "setStringValue:", id, ruleAppName(bundle));
    MSG(void, rulesUI.name, "sizeToFit");
    double width = fmin(360., ceil(rect(rulesUI.name, "frame").size.width) + 4);
    ONE(void, rulesUI.name, "setFrame:", CGRect, CGRectMake(58, 129, width, 20));
    ONE(void, rulesUI.bundle, "setFrame:", CGRect, CGRectMake(66 + width, 129, 510 - width, 20));
}

static void styleRuleChip(id button, bool active) {
    ONE(void, button, "setState:", long, active);
    clipStyleSeparatorChip(button, 0, active);
}

static void ruleChips(void) {
    for (int i = 0; i < 2; i++)
        styleRuleChip(rulesUI.layout[i], i == rulesUI.layoutIndex);
    updateRuleSave();
}

static void showRuleTitle(void) {
    BOOL on = MSG(long, rulesUI.advanced, "state") != 0;
    ONE(void, rulesUI.title, "setHidden:", BOOL, !on);
    ONE(void, rulesUI.titleMode, "setHidden:", BOOL, !on);
    ONE(void, rulesUI.any, "setHidden:", BOOL, on);
    ONE(void, rulesUI.disclosure, "setImage:", id,
        clipSymbol(on ? "chevron.up" : "chevron.down", "Window title", 12., .1));
    updateRuleSave();
}

static bool ruleConflictsWithExisting(const WindowRule *r, int skipIndex) {
    if (r->disabled)
        return false;
    for (int i = 0; i < cfg.ruleCount; i++) {
        if (i == skipIndex || cfg.rules[i].disabled)
            continue;
        const WindowRule *o = &cfg.rules[i];
        if (!strcmp(o->app, r->app) && !strcasecmp(o->title, r->title))
            return true;
    }
    return false;
}

static const char *readRuleDraft(WindowRule *r) {
    id bundle = GET(rulesUI.bundle, "stringValue");
    if (!MSG(unsigned long, bundle, "length"))
        return "Select an app from the list or click Browse.";
    if (strlcpy(r->app, MSG(const char *, bundle, "UTF8String"), sizeof r->app) >= sizeof r->app)
        return "The app identifier is too long.";
    strlcpy(r->layout, rulesUI.layoutIndex == 1 ? "floating" : "tiling", sizeof r->layout);
    if (!MSG(long, rulesUI.advanced, "state")) {
        r->title[0] = 0;
    } else {
        if (strlcpy(r->title, MSG(const char *, GET(rulesUI.title, "stringValue"), "UTF8String"), sizeof r->title) >=
            sizeof r->title)
            return "Shorten the window title filter.";
        if (!*r->title)
            return "Enter title text or switch back to Any title.";
    }
    if (ruleConflictsWithExisting(r, rulesUI.editing))
        return "A rule already exists for this app and title.";
    return NULL;
}

static void updateRuleSave(void) {
    if (rulesUI.page != RulesEditor)
        return;
    WindowRule draft = rulesUI.draft;
    const char *error = readRuleDraft(&draft);
    bool conflict = error && strstr(error, "already exists");
    ONE(void, rulesUI.save, "setEnabled:", BOOL, !error);
    ONE(void, rulesUI.save, "setContentTintColor:", id,
        error ? uiInkColor(.40) : GET(CLS("NSColor"), "systemBlueColor"));
    if (rulesUI.conflict) {
        ONE(void, rulesUI.conflict, "setHidden:", BOOL, !conflict);
        if (conflict) {
            bool dark = ONE(BOOL, GET(GET(rulesUI.panel.panel, "effectiveAppearance"), "name"), "containsString:", id,
                            STR("Dark"));
            ONE(void, rulesUI.conflict, "setTextColor:", id,
                dark ? clipRgba(1., .66, .20, 1.) : clipRgba(.72, .32, 0., 1.));
            ONE(void, rulesUI.conflict, "setStringValue:", id, STR("⚠  Duplicate rule for this app and scope."));
        }
    }
    bool isEdit = rulesUI.editing < rulesUI.originalCount;
    ruleHint(error && !conflict ? error : isEdit ? "Esc Cancel" : "Esc Back");
}

static void saveRuleDraft(void) {
    WindowRule r = rulesUI.draft;
    const char *error = readRuleDraft(&r);
    int index = rulesUI.editing, count = cfg.ruleCount;
    if (count != rulesUI.originalCount || memcmp(cfg.rules, rulesUI.original, sizeof cfg.rules))
        error = "Rules changed. Go back and reopen this rule.";
    if (!error) {
        WindowRule next[64];
        memcpy(next, cfg.rules, sizeof next);
        next[index] = r;
        error = saveWindowRules(rulesPath(), &cfg, next, count + (index == count));
    }
    if (error) {
        ruleHint(error);
        return;
    }
    showRulePage(RulesList);
    selectRuleRow(index);
    ruleHint("Rule saved");
}

static void editRule(int index, WindowRule draft, const char *suggestion) {
    if (index < 0 || index >= 64) {
        ruleHint("Orbit supports up to 64 rules.");
        return;
    }
    rulesUI.editing = index;
    rulesUI.draft = draft;
    rulesUI.originalCount = cfg.ruleCount;
    memcpy(rulesUI.original, cfg.rules, sizeof cfg.rules);
    showPickedApp(STR(draft.app));
    rulesUI.layoutIndex = *draft.layout == 'f' ? 1 : 0;
    ONE(void, rulesUI.title, "setStringValue:", id, STR(*draft.title ? draft.title : suggestion));
    ONE(void, rulesUI.advanced, "setState:", long, *draft.title != 0);
    showRuleTitle();
    ruleChips();
    showRulePage(RulesEditor);
}

static void pickRulePath(long row) {
    if (row < 0 && !rulesUI.directory) {
        loadRuleApps(STR("/Applications"));
        return;
    }
    id path = rulePath(row);
    if (!path)
        return;
    if (!ruleAppPath(path)) {
        if (ONE(BOOL, path, "isEqual:", id, rulesUI.directory))
            loadRuleApps(NULL);
        else
            loadRuleApps(path);
        return;
    }
    id bundle = GET(ONE(id, CLS("NSBundle"), "bundleWithPath:", id, path), "bundleIdentifier");
    if (!bundle) {
        ruleHint("This app has no bundle identifier.");
        return;
    }
    if (rulesUI.replacing) {
        showPickedApp(bundle);
        showRulePage(RulesEditor);
    } else {
        WindowRule draft = {.layout = "floating"};
        if (strlcpy(draft.app, MSG(const char *, bundle, "UTF8String"), sizeof draft.app) >= sizeof draft.app) {
            ruleHint("The app identifier is too long.");
            return;
        }
        editRule(cfg.ruleCount, draft, "");
    }
}

static id ruleChip(CGRect frame, const char *label, int tag) {
    id b = ruleView("NSButton", rulesUI.editor, frame);
    ONE(void, b, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(b, "layer"), "setCornerRadius:", double, 6.);
    ONE(void, GET(b, "layer"), "setBorderWidth:", double, .5);
    ONE(void, b, "setButtonType:", long, 1);
    ONE(void, b, "setBordered:", BOOL, NO);
    ONE(void, b, "setTitle:", id, STR(label));
    ONE(void, b, "setTag:", long, tag);
    ONE(void, b, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
    ruleAction(b, "ruleControl:");
    return b;
}

static void makeRuleEditor(void) {
    id v = rulesUI.editor;
    // Subtle hairline below app row
    uiDivider(v, CGRectMake(16, 112, RulesW - 32, 1));
    rulesUI.icon = ruleView("NSImageView", v, CGRectMake(20, 124, 30, 30));
    ONE(void, rulesUI.icon, "setImageScaling:", long, 3);
    rulesUI.name = panelLabel(v, STR(""), CGRectZero, uiInkColor(.94), 14.);
    ONE(void, rulesUI.name, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        14., .15));
    rulesUI.bundle = panelLabel(v, STR(""), CGRectZero, uiInkColor(.46), 11.5);
    id appRow = ruleButton(v, CGRectMake(16, 116, RulesW - 60, 44), "", "replaceRuleApp:");
    ONE(void, appRow, "setAccessibilityLabel:", id, STR("Change application"));
    rulesUI.replace =
        ruleSymbol(v, CGRectMake(RulesW - 44, 125, 28, 28), "chevron.down", "Change application", "replaceRuleApp:");

    double chipStart = 144;
    panelLabel(v, STR("Window Behavior"), CGRectMake(20, 74, 118, 20), uiInkColor(.86), 13.);
    const char *labels[] = {"Tiling", "Floating"};
    const char *icons[] = {"rectangle.split.2x1", "macwindow.on.rectangle"};
    for (int i = 0; i < 2; i++) {
        id b = rulesUI.layout[i] = ruleChip(CGRectMake(chipStart + 154 * i, 70, 146, 28), labels[i], 11 + i);
        ONE(void, b, "setImage:", id, clipSymbol(icons[i], labels[i], 12., 0.));
        ONE(void, b, "setImagePosition:", long, 2);
        ONE(void, b, "setImageHugsTitle:", BOOL, YES);
    }

    // Window title row: defaults to Any title; reveals inline [Contains] + field on demand
    rulesUI.advanced = ruleButton(v, CGRectMake(20, 24, 108, 28), "Window title", "titleRule:");
    ONE(void, rulesUI.advanced, "setButtonType:", long, 1);
    ONE(void, rulesUI.advanced, "setBordered:", BOOL, NO);
    ONE(void, rulesUI.advanced, "setAlignment:", long, 0);
    ONE(void, rulesUI.advanced, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13.));
    ONE(void, rulesUI.advanced, "setContentTintColor:", id, uiInkColor(.86));
    rulesUI.disclosure = ruleSymbol(v, CGRectMake(RulesW - 44, 24, 28, 28), "chevron.down",
                                    "Toggle window title filter", "discloseRule:");
    rulesUI.any = panelLabel(v, STR("Any title"), CGRectMake(RulesW - 114, 28, 66, 20), uiInkColor(.56), 12.);
    ONE(void, rulesUI.any, "setAlignment:", long, 2);
    rulesUI.titleMode = ruleButton(v, CGRectMake(chipStart, 25, 96, 26), "Contains ▾", "titleRule:");
    ONE(void, rulesUI.titleMode, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(rulesUI.titleMode, "layer"), "setCornerRadius:", double, 6.);
    ONE(void, GET(rulesUI.titleMode, "layer"), "setBorderWidth:", double, .5);
    ONE(void, GET(rulesUI.titleMode, "layer"), "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, uiInkColor(.06), "CGColor"));
    ONE(void, GET(rulesUI.titleMode, "layer"), "setBorderColor:", CGColorRef,
        MSG(CGColorRef, uiInkColor(.12), "CGColor"));
    ONE(void, rulesUI.titleMode, "setToolTip:", id, STR("Case-insensitive substring match (click to clear)"));
    rulesUI.title = ruleView("NSTextField", v, CGRectMake(chipStart + 106, 26, RulesW - chipStart - 160, 24));
    ONE(void, rulesUI.title, "setBezeled:", BOOL, NO);
    ONE(void, rulesUI.title, "setBordered:", BOOL, NO);
    ONE(void, rulesUI.title, "setDrawsBackground:", BOOL, NO);
    ONE(void, rulesUI.title, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(rulesUI.title, "layer"), "setCornerRadius:", double, 6.);
    ONE(void, GET(rulesUI.title, "layer"), "setBorderWidth:", double, 1.);
    ONE(void, GET(rulesUI.title, "layer"), "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, uiInkColor(.05), "CGColor"));
    ONE(void, GET(rulesUI.title, "layer"), "setBorderColor:", CGColorRef,
        MSG(CGColorRef, orbitPanelBlue(.55), "CGColor"));
    ONE(void, rulesUI.title, "setFocusRingType:", long, 1);
    ONE(void, rulesUI.title, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, GET(rulesUI.title, "cell"), "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, GET(rulesUI.title, "cell"), "setScrollable:", BOOL, YES);
    ONE(void, rulesUI.title, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.5));
    ONE(void, rulesUI.title, "setDelegate:", id, rulesTarget());
    ONE(void, rulesUI.title, "setPlaceholderString:", id, STR("Title contains…"));
    ONE(void, rulesUI.title, "setAccessibilityLabel:", id, STR("Window title contains"));

    rulesUI.conflict = panelLabel(v, STR(""), CGRectMake(chipStart, 2, RulesW - chipStart - 20, 18),
                                  GET(CLS("NSColor"), "systemOrangeColor"), 11.);
    ONE(void, rulesUI.conflict, "setHidden:", BOOL, YES);
}
