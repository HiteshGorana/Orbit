#pragma once

// Keep running apps first. Scan installed apps only once per search session.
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
    selectRuleRow(rulesUI.directory && rulesUI.rows > 1 ? 1 : 0);
    ruleSelection(NULL, NULL, NULL);
    ONE(void, rulesUI.message, "setStringValue:", id,
        rulesUI.directory ? rulesUI.directory
                          : STR(searching ? !rulesUI.rows ? "No matches. Browse for an app." : "Applications"
                                : cfg.ruleCount || rulesUI.replacing ? "Choose an application"
                                                                     : "No rules yet. Choose an app to create one."));
}
static void loadRuleApps(id folder) {
    MSG(void, folder, "retain");
    MSG(void, rulesUI.directory, "release");
    rulesUI.directory = folder;
    ONE(void, rulesUI.browse, "setHidden:", BOOL, folder != NULL);
    ONE(void, rulesUI.scroll, "setFrame:", CGRect, folder ? CGRectMake(10, 6, 440, 160) : CGRectMake(10, 40, 440, 120));
    bool back = folder || rulesUI.replacing || cfg.ruleCount;
    ONE(void, rulesUI.back, "setHidden:", BOOL, !back);
    ruleHint(folder              ? "↑↓ Navigate      ↵ Open"
             : rulesUI.replacing ? "↑↓ Navigate      ↵ Select"
             : back              ? "↑↓ Navigate      ↵ Add Rule"
                                 : "↑↓ Navigate      ↵ Add Rule      Esc Close");
    rulesUI.installed = false;
    MSG(void, rulesUI.apps, "removeAllObjects");
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR(""));
    if (folder)
        ruleFolder(folder, true);
    else {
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
    else
        refreshRules(-1);
}
static void showPickedApp(id bundle) {
    ONE(void, rulesUI.icon, "setImage:", id, ruleIcon(bundle));
    ONE(void, rulesUI.bundle, "setStringValue:", id, bundle);
    ONE(void, rulesUI.name, "setStringValue:", id, ruleAppName(bundle));
    MSG(void, rulesUI.name, "sizeToFit");
    double width = fmin(180., ceil(rect(rulesUI.name, "frame").size.width) + 4);
    ONE(void, rulesUI.name, "setFrame:", CGRect, CGRectMake(54, 163, width, 20));
    ONE(void, rulesUI.bundle, "setFrame:", CGRect, CGRectMake(62 + width, 163, 350 - width, 20));
}
static void styleRuleChip(id button, bool active) {
    ONE(void, button, "setState:", long, active);
    clipStyleSeparatorChip(button, 0, active);
}
static void ruleChips(void) {
    id ws = GET(rulesUI.workspace, "stringValue");
    for (int i = 0; i < 9; i++) {
        id chip = rulesUI.chips[i];
        ONE(void, chip, "setHidden:", BOOL, rulesUI.custom);
        bool active = ONE(BOOL, GET(chip, "title"), "isEqual:", id, ws);
        styleRuleChip(chip, active);
        if (active)
            ONE(void, GET(chip, "layer"), "setBackgroundColor:", CGColorRef,
                MSG(CGColorRef, orbitPanelBlue(.72), "CGColor"));
    }
    ONE(void, rulesUI.workspace, "setHidden:", BOOL, !rulesUI.custom);
    styleRuleChip(rulesUI.plus, rulesUI.custom);
    ONE(void, rulesUI.plus, "setTitle:", id, STR(rulesUI.custom ? "−" : "+"));
    for (int i = 0; i < 3; i++)
        styleRuleChip(rulesUI.layout[i], i == rulesUI.layoutIndex);
    updateRuleSave();
}
static void chooseWorkspace(int digit) {
    id name = GET(rulesUI.chips[digit - 1], "title");
    if (ONE(BOOL, name, "isEqual:", id, GET(rulesUI.workspace, "stringValue")))
        name = STR("");
    ONE(void, rulesUI.workspace, "setStringValue:", id, name);
    rulesUI.custom = false;
    ruleChips();
}
static void showRuleTitle(void) {
    BOOL on = MSG(long, rulesUI.advanced, "state") != 0;
    ONE(void, rulesUI.title, "setHidden:", BOOL, !on);
    ONE(void, rulesUI.any, "setHidden:", BOOL, on);
    ONE(void, rulesUI.disclosure, "setImage:", id,
        clipSymbol(on ? "chevron.up" : "chevron.down", "Window title", 12., .1));
    updateRuleSave();
}
static const char *readRuleDraft(WindowRule *r) {
    id bundle = GET(rulesUI.bundle, "stringValue");
    if (!MSG(unsigned long, bundle, "length"))
        return "Select an app from the list or click Browse.";
    if (strlcpy(r->app, MSG(const char *, bundle, "UTF8String"), sizeof r->app) >= sizeof r->app)
        return "The app identifier is too long.";
    id ws = GET(rulesUI.workspace, "stringValue");
    ws = ONE(id, ws, "stringByTrimmingCharactersInSet:", id,
             GET(CLS("NSCharacterSet"), "whitespaceAndNewlineCharacterSet"));
    if (strlcpy(r->workspace, MSG(const char *, ws, "UTF8String"), sizeof r->workspace) >= sizeof r->workspace ||
        *r->workspace == '-' || strpbrk(r->workspace, " \t\r\n"))
        return "Use a short name without spaces or an initial dash.";
    long layout = rulesUI.layoutIndex;
    strlcpy(r->layout, layout == 1 ? "tiling" : layout == 2 ? "floating" : "", sizeof r->layout);
    if (!*r->workspace && !*r->layout)
        return "Choose a workspace or select Tiling or Floating.";
    if (!MSG(long, rulesUI.advanced, "state")) {
        r->title[0] = 0;
        return NULL;
    }
    if (strlcpy(r->title, MSG(const char *, GET(rulesUI.title, "stringValue"), "UTF8String"), sizeof r->title) >=
        sizeof r->title)
        return "Shorten the window title filter.";
    if (!*r->title)
        return "Enter title text or turn off the title filter.";
    return NULL;
}
static void updateRuleSave(void) {
    if (rulesUI.page != RulesEditor)
        return;
    WindowRule draft = rulesUI.draft;
    const char *error = readRuleDraft(&draft);
    ONE(void, rulesUI.save, "setEnabled:", BOOL, !error);
    ONE(void, rulesUI.save, "setContentTintColor:", id,
        error ? uiInkColor(.45) : GET(CLS("NSColor"), "systemBlueColor"));
    ruleHint(error ? error : "Tab Next      1–9 Workspace      ←→ Layout");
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
    ruleHint("Rule saved     ↵ Edit     ⌘N Add Rule     Esc Close");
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
    MSG(void, rulesUI.workspace, "removeAllItems");
    for (int i = 0; i < cfg.n; i++)
        ONE(void, rulesUI.workspace, "addItemWithObjectValue:", id, STR(cfg.names[i]));
    ONE(void, rulesUI.workspace, "setStringValue:", id, STR(draft.workspace));
    rulesUI.custom = *draft.workspace && (strlen(draft.workspace) != 1 || !strchr("123456789", *draft.workspace));
    rulesUI.layoutIndex = !*draft.layout ? 0 : *draft.layout == 'f' ? 2 : 1;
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
        WindowRule draft = {0};
        if (current >= 0 && current < cfg.n)
            strlcpy(draft.workspace, cfg.names[current], sizeof draft.workspace);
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
    for (int y = SwHeaderH; y <= 150; y += 50)
        uiDivider(v, CGRectMake(14, y, SwW - 28, 1));
    rulesUI.icon = ruleView("NSImageView", v, CGRectMake(14, 157, 34, 34));
    ONE(void, rulesUI.icon, "setImageScaling:", long, 3);
    rulesUI.name = panelLabel(v, STR(""), CGRectZero, uiInkColor(.92), 13.);
    rulesUI.bundle = panelLabel(v, STR(""), CGRectZero, uiInkColor(.5), 12.);
    id appRow = ruleButton(v, CGRectMake(12, 143, 400, 62), "", "replaceRuleApp:");
    ONE(void, appRow, "setAccessibilityLabel:", id, STR("Change application"));
    rulesUI.replace =
        ruleSymbol(v, CGRectMake(418, 160, 28, 28), "chevron.down", "Change application", "replaceRuleApp:");
    panelLabel(v, STR("Workspace"), CGRectMake(18, 108, 95, 20), uiInkColor(.88), 13.);
    for (int i = 0; i < 9; i++) {
        char label[2] = {(char)('1' + i), 0};
        rulesUI.chips[i] = ruleChip(CGRectMake(118 + 33 * i, 106, 27, SwChipH), label, i + 1);
    }
    rulesUI.plus = ruleChip(CGRectMake(415, 106, 27, SwChipH), "+", 10);
    ONE(void, rulesUI.plus, "setToolTip:", id, STR("Choose or type a workspace name"));
    ONE(void, rulesUI.plus, "setAccessibilityLabel:", id, STR("Named workspace"));
    rulesUI.workspace = ruleView("NSComboBox", v, CGRectMake(118, 105, 284, 26));
    ONE(void, rulesUI.workspace, "setPlaceholderString:", id, STR("Current workspace"));
    ONE(void, rulesUI.workspace, "setAccessibilityLabel:", id, STR("Workspace name"));
    panelLabel(v, STR("Layout"), CGRectMake(18, 58, 94, 20), uiInkColor(.88), 13.);
    const char *labels[] = {"Default", "Tiling", "Floating"};
    const char *icons[] = {"rectangle", "rectangle.split.2x1", "macwindow.on.rectangle"};
    for (int i = 0; i < 3; i++) {
        id b = rulesUI.layout[i] = ruleChip(CGRectMake(118 + 110 * i, 56, 104, SwChipH), labels[i], 11 + i);
        ONE(void, b, "setImage:", id, clipSymbol(icons[i], labels[i], 12., 0.));
        ONE(void, b, "setImagePosition:", long, 2);
        ONE(void, b, "setImageHugsTitle:", BOOL, YES);
    }
    ONE(void, rulesUI.layout[0], "setToolTip:", id,
        STR("Keep Orbit’s normal layout for this app. Only the workspace changes."));
    rulesUI.advanced = ruleButton(v, CGRectMake(20, 8, 128, 30), "Window title", "titleRule:");
    ONE(void, rulesUI.advanced, "setButtonType:", long, 1);
    ONE(void, rulesUI.advanced, "setBordered:", BOOL, NO);
    ONE(void, rulesUI.advanced, "setAlignment:", long, 0);
    ONE(void, rulesUI.advanced, "setContentTintColor:", id, uiInkColor(.88));
    rulesUI.disclosure =
        ruleSymbol(v, CGRectMake(418, 9, 28, 28), "chevron.down", "Toggle window title filter", "discloseRule:");
    rulesUI.any = panelLabel(v, STR("Any"), CGRectMake(380, 11, 36, 20), uiInkColor(.5), 12.);
    rulesUI.title = ruleView("NSTextField", v, CGRectMake(158, 11, 252, 24));
    ONE(void, rulesUI.title, "setDelegate:", id, rulesTarget());
    ONE(void, rulesUI.workspace, "setDelegate:", id, rulesTarget());
    ONE(void, rulesUI.title, "setPlaceholderString:", id, STR("Title contains…"));
    ONE(void, rulesUI.title, "setAccessibilityLabel:", id, STR("Window title contains"));
}
