#pragma once

enum RulePage { RulesList, RulesPicker, RulesEditor };
enum { RulesBody = 206 };
static id ruleShortcut;
static struct {
    OrbitPanel panel;
    enum RulePage page;
    id scroll, save, back, replace, table, list, editor, toolbar, message, reveal, monitor, left, right, remove,
        duplicate, edit;
    id icon, name, bundle, workspace, title, advanced, disclosure, chips[9], layout[3], plus, any;
    id apps, matches, directory, browse, ruledPaths;
    unsigned long running;
    bool visible, replacing, installed, custom;
    int lastSelection, visibleRules[64], rows, editing, deleting, layoutIndex;
    WindowRule draft, original[64];
    int originalCount;
} rulesUI;
static id rulesTarget(void) { return GET(app, "delegate"); }
static id rulesWorkspace(void) { return GET(CLS("NSWorkspace"), "sharedWorkspace"); }
static id ruleURL(id bundle) { return ONE(id, rulesWorkspace(), "URLForApplicationWithBundleIdentifier:", id, bundle); }
static id ruleAppName(id bundle) {
    id url = ruleURL(bundle);
    return url ? GET(GET(url, "lastPathComponent"), "stringByDeletingPathExtension") : bundle;
}
static id ruleIcon(id bundle) {
    id url = ruleURL(bundle);
    return url ? ONE(id, rulesWorkspace(), "iconForFile:", id, GET(url, "path")) : indicatorImage();
}
static void updateRuleShortcut(void) {
    id front = GET(rulesWorkspace(), "frontmostApplication");
    id bundle = GET(front, "bundleIdentifier");
    bool available = MSG(unsigned long, bundle, "length") && MSG(pid_t, front, "processIdentifier") != getpid();
    ONE(void, ruleShortcut, "setRepresentedObject:", id, available ? front : NULL);
    id label = STR("Create Rule for Focused Window…");
    if (available) {
        id name = GET(front, "localizedName");
        label = ONE(id, STR("Create Rule for "), "stringByAppendingString:", id, name ? name : bundle);
        label = ONE(id, label, "stringByAppendingString:", id, STR("…"));
    }
    ONE(void, ruleShortcut, "setTitle:", id, label);
    ONE(void, ruleShortcut, "setEnabled:", BOOL, available);
}
static id ruleView(const char *name, id parent, CGRect r) {
    id v = ONE(id, GET(CLS(name), "alloc"), "initWithFrame:", CGRect, r);
    ONE(void, parent, "addSubview:", id, v);
    MSG(void, v, "release");
    return v;
}
static void ruleHint(const char *text) {
    id hint = rulesUI.panel.hintLabel;
    ONE(void, hint, "setStringValue:", id, STR(text));
    ONE(void, hint, "setToolTip:", id, STR(text));
    // Center the visible text groups, including the clickable footer actions.
    bool save = !MSG(BOOL, rulesUI.save, "isHidden"), back = !MSG(BOOL, rulesUI.back, "isHidden");
    double gap = 18, saveWidth = 60, backWidth = 44;
    double actions = (save ? saveWidth + gap : 0) + (back ? backWidth + gap : 0);
    double width = fmin(ceil(MSG(CGSize, GET(hint, "cell"), "cellSize").width), SwW - 24 - actions);
    double x = round((SwW - width - actions) / 2);
    ONE(void, hint, "setFrame:", CGRect, CGRectMake(x, 8, width, 15));
    x += width + gap;
    if (save) {
        ONE(void, rulesUI.save, "setFrame:", CGRect, CGRectMake(x - 6, 3, saveWidth + 12, 26));
        x += saveWidth + gap;
    }
    if (back)
        ONE(void, rulesUI.back, "setFrame:", CGRect, CGRectMake(x - 6, 3, backWidth + 12, 26));
}
static void ruleAction(id v, const char *action) {
    ONE(void, v, "setTarget:", id, rulesTarget());
    ONE(void, v, "setAction:", SEL, sel_registerName(action));
}
static id ruleButton(id parent, CGRect frame, const char *text, const char *action) {
    id button = ruleView("NSButton", parent, frame);
    ONE(void, button, "setBordered:", BOOL, NO);
    ONE(void, button, "setContentTintColor:", id, uiInkColor(.82));
    ONE(void, button, "setTitle:", id, STR(text));
    ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
    ruleAction(button, action);
    return button;
}
static id ruleSymbol(id parent, CGRect frame, const char *name, const char *label, const char *action) {
    id b = ruleButton(parent, frame, "", action);
    ONE(void, b, "setImage:", id, clipSymbol(name, label, 12., .1));
    ONE(void, b, "setImagePosition:", long, 1);
    ONE(void, b, "setContentTintColor:", id, uiInkColor(.72));
    ONE(void, b, "setToolTip:", id, STR(label));
    ONE(void, b, "setAccessibilityLabel:", id, STR(label));
    return b;
}
static int selectedRule(void) {
    long row = MSG(long, rulesUI.table, "selectedRow");
    return rulesUI.page == RulesList && row >= 0 && row < rulesUI.rows ? rulesUI.visibleRules[row] : -1;
}
static void ruleSelection(id self, SEL sel, id note) {
    (void)self;
    (void)sel;
    (void)note;
    if (rulesUI.page == RulesPicker) {
        long selected = MSG(long, rulesUI.table, "selectedRow");
        bool browse = selected < 0 && !rulesUI.directory;
        ONE(void, rulesUI.browse, "setContentTintColor:", id,
            browse ? GET(CLS("NSColor"), "systemBlueColor") : uiInkColor(.85));
        ONE(void, rulesUI.browse, "setTitle:", id, STR(browse ? "    Browse…  ↵" : "    Browse…"));
        long changed[] = {rulesUI.lastSelection, selected};
        rulesUI.lastSelection = (int)selected;
        for (int i = 0; i < 2; i++) {
            long row = changed[i];
            if (row < 0 || row >= rulesUI.rows)
                continue;
            id view = ((id (*)(id, SEL, long, long, BOOL))objc_msgSend)(
                rulesUI.table, sel_registerName("viewAtColumn:row:makeIfNecessary:"), 0, row, NO);
            ONE(void, ONE(id, view, "viewWithTag:", long, 99), "setHidden:", BOOL, row != selected);
        }
        return;
    }
    int i = selectedRule();
    rulesUI.deleting = -1;
    ONE(void, rulesUI.remove, "setTitle:", id, STR("Delete"));
    ONE(void, rulesUI.edit, "setEnabled:", BOOL, i >= 0);
    ONE(void, rulesUI.remove, "setEnabled:", BOOL, i >= 0);
    ONE(void, rulesUI.duplicate, "setEnabled:", BOOL, i >= 0 && cfg.ruleCount < 64);
    bool sorted = rulesUI.rows == cfg.ruleCount;
    ONE(void, rulesUI.left, "setEnabled:", BOOL, sorted && (i > 0));
    ONE(void, rulesUI.right, "setEnabled:", BOOL, sorted && (i >= 0) && i + 1 < cfg.ruleCount);
    if (rulesUI.page == RulesList)
        ruleHint("↑↓ Navigate     ↵ Edit     ⌘N Add Rule     Esc Close");
}
static void selectRuleRow(long row) {
    if (row < 0 || row >= rulesUI.rows)
        return;
    ((void (*)(id, SEL, id, BOOL))objc_msgSend)(
        rulesUI.table, sel_registerName("selectRowIndexes:byExtendingSelection:"),
        ONE(id, CLS("NSIndexSet"), "indexSetWithIndex:", unsigned long, row), NO);
    ONE(void, rulesUI.table, "scrollRowToVisible:", long, row);
}
static void showRulePage(enum RulePage page);
static void refreshRules(int select) {
    if (!rulesUI.visible || rulesUI.page != RulesList)
        return;
    if (!cfg.ruleCount) {
        showRulePage(RulesPicker);
        return;
    }
    id query = GET(rulesUI.panel.searchField, "stringValue");
    rulesUI.rows = 0;
    int row = -1;
    for (int i = 0; i < cfg.ruleCount; i++) {
        WindowRule *r = &cfg.rules[i];
        if (MSG(unsigned long, query, "length") &&
            !ONE(BOOL, ruleAppName(STR(r->app)), "localizedCaseInsensitiveContainsString:", id, query) &&
            !ONE(BOOL, STR(r->app), "localizedCaseInsensitiveContainsString:", id, query) &&
            !ONE(BOOL, STR(r->title), "localizedCaseInsensitiveContainsString:", id, query))
            continue;
        if (select == i)
            row = rulesUI.rows;
        rulesUI.visibleRules[rulesUI.rows++] = i;
    }
    MSG(void, rulesUI.table, "reloadData");
    selectRuleRow(row < 0 ? 0 : row);
    ruleSelection(NULL, NULL, NULL);
    char summary[100];
    snprintf(summary, sizeof summary, "%d %s · First match wins", cfg.ruleCount, cfg.ruleCount == 1 ? "rule" : "rules");
    ONE(void, rulesUI.message, "setStringValue:", id, STR(rulesUI.rows ? summary : "No matching rules"));
}
static bool commitRules(WindowRule *next, int count, int select) {
    const char *error = saveWindowRules(rulesPath(), &cfg, next, count);
    refreshRules(select);
    if (error)
        ruleHint(error);
    return !error;
}
static void changeRules(id self, SEL sel, id sender) {
    (void)self;
    if (rulesUI.page != RulesList)
        return;
    int i = selectedRule(), count = cfg.ruleCount;
    if (sel == sel_registerName("toggleRule:"))
        i = (int)MSG(long, sender, "tag");
    if (i < 0 || i >= count)
        return;
    WindowRule next[64];
    memcpy(next, cfg.rules, sizeof next);
    if (sel == sel_registerName("toggleRule:") || sel == sel_registerName("toggleSelectedRule:"))
        next[i].disabled = !next[i].disabled;
    else if (sel == sel_registerName("deleteRule:")) {
        if (rulesUI.deleting != i) {
            rulesUI.deleting = i;
            ONE(void, rulesUI.remove, "setTitle:", id, STR("Confirm"));
            ruleHint("Delete this rule?     ↵ Confirm     Esc Cancel");
            return;
        }
        memmove(next + i, next + i + 1, (count - i - 1) * sizeof *next);
        count--;
        if (i == count)
            i--;
    } else {
        if (rulesUI.rows != count)
            return;
        int dest = i + (sender == rulesUI.left ? -1 : 1);
        if (dest < 0 || dest >= count)
            return;
        WindowRule temp = next[i];
        next[i] = next[dest];
        next[dest] = temp;
        i = dest;
    }
    commitRules(next, count, i);
}
static long numberOfRules(id self, SEL sel, id table) {
    (void)self;
    (void)sel;
    (void)table;
    return rulesUI.rows;
}
static void drawRuleBadge(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    switcherEnsureAttrs();
    orbitWorkspaceBadge(rect(self, "bounds"), uiInkColor(.09), MSG(const char *, GET(self, "toolTip"), "UTF8String"),
                        sw.badgeAttrs);
}
static void ruleHighlight(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    orbitPanelFill(CGRectInset(rect(self, "bounds"), 0, 2), orbitPanelBlue(.18), 6.5);
}
static id ruleRowView(id self, SEL cmd, id table, long row) {
    (void)self;
    (void)cmd;
    (void)table;
    (void)row;
    return MSG(id, GET(CLS("OrbitRuleRow"), "new"), "autorelease");
}
static id rulePath(long row) {
    return row < 0 || row >= (long)MSG(unsigned long, rulesUI.matches, "count")
               ? NULL
               : ONE(id, rulesUI.matches, "objectAtIndex:", unsigned long, row);
}
static bool ruleAppPath(id path) {
    return path && !ONE(long, GET(path, "pathExtension"), "caseInsensitiveCompare:", id, STR("app"));
}
static id ruleRow(id self, SEL sel, id table, id column, long row) {
    (void)self;
    (void)sel;
    (void)table;
    (void)column;
    if (rulesUI.page == RulesEditor || row < 0 || row >= rulesUI.rows)
        return NULL;
    id v = ONE(id, GET(CLS("NSTableCellView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 424, SwRowH));
    id icon = ruleView("NSImageView", v, CGRectMake(10, 6, 28, 28));
    ONE(void, icon, "setImageScaling:", long, 3);
    if (rulesUI.page == RulesPicker) {
        id path = rulePath(row);
        id name = GET(path, "lastPathComponent");
        if (ruleAppPath(path))
            name = GET(name, "stringByDeletingPathExtension");
        if (rulesUI.directory && row == 0)
            name = STR("Parent folder");
        ONE(void, icon, "setImage:", id, ONE(id, rulesWorkspace(), "iconForFile:", id, path));
        bool exists = ONE(BOOL, rulesUI.ruledPaths, "containsObject:", id, path);
        panelLabel(v, name, CGRectMake(48, 8, exists ? 176 : 264, 20), uiInkColor(.92), 13.);
        if (exists)
            panelLabel(v, STR("Rule exists"), CGRectMake(230, 10, 80, 17), uiInkColor(.55), 11.);
        id action = panelLabel(v,
                               STR(!ruleAppPath(path)  ? "Open ↵"
                                   : rulesUI.replacing ? "Select ↵"
                                                       : "Add Rule ↵"),
                               CGRectMake(312, 8, 100, 20), GET(CLS("NSColor"), "systemBlueColor"), 12.);
        ONE(void, action, "setAlignment:", long, 2);
        ONE(void, action, "setTag:", long, 99);
        ONE(void, action, "setHidden:", BOOL, row != MSG(long, rulesUI.table, "selectedRow"));
    } else {
        int index = rulesUI.visibleRules[row];
        WindowRule *r = &cfg.rules[index];
        id bundle = STR(r->app);
        ONE(void, icon, "setImage:", id, ruleIcon(bundle));
        panelLabel(v, ruleAppName(bundle), CGRectMake(48, 20, 164, 18), uiInkColor(.92), 13.);
        panelLabel(v, STR(*r->title ? r->title : "All windows"), CGRectMake(48, 3, 164, 16), uiInkColor(.55), 11.);
        id badge = ruleView("OrbitRuleBadge", v, CGRectMake(216, 8, 70, SwChipH));
        ONE(void, badge, "setToolTip:", id, STR(*r->workspace ? r->workspace : "Current"));
        ONE(void, badge, "setAccessibilityLabel:", id, GET(badge, "toolTip"));
        panelLabel(v,
                   STR(!*r->layout         ? "Default"
                       : *r->layout == 'f' ? "Floating"
                                           : "Tiling"),
                   CGRectMake(296, 10, 70, 20), uiInkColor(.72), 12.);
        id track = ruleView("NSBox", v, CGRectMake(380, 12, 34, 16));
        ONE(void, track, "setBoxType:", long, 4);
        ONE(void, track, "setBorderWidth:", double, 0);
        ONE(void, track, "setCornerRadius:", double, 8);
        ONE(void, track, "setFillColor:", id,
            GET(CLS("NSColor"), !r->disabled ? "systemBlueColor" : "systemGrayColor"));
        id toggle = ruleView("NSSwitch", v, CGRectMake(374, 8, 44, 24));
        ONE(void, toggle, "setControlSize:", long, 2); // NSControlSizeMini
        MSG(void, toggle, "sizeToFit");
        CGSize tsz = rect(toggle, "frame").size;
        ONE(void, toggle, "setFrameOrigin:", CGPoint,
            CGPointMake(round(397 - tsz.width / 2), round(20 - tsz.height / 2)));
        ONE(void, toggle, "setState:", long, !r->disabled);
        ONE(void, toggle, "setTag:", long, index);
        ONE(void, toggle, "setAccessibilityLabel:", id, STR("Enable rule"));
        ruleAction(toggle, "toggleRule:");
    }
    return MSG(id, v, "autorelease");
}
static id ruleWriter(id self, SEL sel, id table, long row) {
    (void)self;
    (void)sel;
    (void)table;
    if (rulesUI.page != RulesList || rulesUI.rows != cfg.ruleCount || row < 0 || row >= cfg.ruleCount)
        return NULL;
    id p = GET(CLS("NSPasteboardItem"), "new");
    id number = ONE(id, CLS("NSNumber"), "numberWithLong:", long, row);
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(p, sel_registerName("setString:forType:"), GET(number, "stringValue"),
                                              STR("local.orbit.rule"));
    return MSG(id, p, "autorelease");
}
static unsigned long validateRuleDrop(id self, SEL sel, id table, id info, long row, long op) {
    (void)self;
    (void)sel;
    if (rulesUI.page != RulesList || GET(info, "draggingSource") != table || rulesUI.rows != cfg.ruleCount || row < 0 ||
        row > cfg.ruleCount)
        return 0;
    if (!op)
        ((void (*)(id, SEL, long, long))objc_msgSend)(table, sel_registerName("setDropRow:dropOperation:"), row, 1);
    return 16;
}
static BOOL acceptRuleDrop(id self, SEL sel, id table, id info, long row, long op) {
    if (!validateRuleDrop(self, sel, table, info, row, op))
        return NO;
    id number = ONE(id, GET(info, "draggingPasteboard"), "stringForType:", id, STR("local.orbit.rule"));
    long from = MSG(long, number, "integerValue");
    if (!number || from < 0 || from >= cfg.ruleCount)
        return NO;
    if (row > from)
        row--;
    if (row == from)
        return NO;
    WindowRule next[64];
    memcpy(next, cfg.rules, sizeof next);
    WindowRule moved = next[from];
    if (row < from)
        memmove(next + row + 1, next + row, (from - row) * sizeof *next);
    else
        memmove(next + from, next + from + 1, (row - from) * sizeof *next);
    next[row] = moved;
    return commitRules(next, cfg.ruleCount, (int)row);
}
#include "app/rule_sheet.h"
static void revealRules(id self, SEL sel, id sender) {
    (void)self;
    (void)sel;
    (void)sender;
    id file = STR(rulesPath());
    if (access(rulesPath(), F_OK))
        return;
    id url = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, file);
    ONE(void, rulesWorkspace(), "activateFileViewerSelectingURLs:", id,
        ONE(id, CLS("NSArray"), "arrayWithObject:", id, url));
}
static void showRulePage(enum RulePage page) {
    OrbitPanel p = rulesUI.panel;
    ONE(BOOL, p.panel, "makeFirstResponder:", id, NULL);
    rulesUI.rows = 0;
    MSG(void, rulesUI.table, "reloadData");
    rulesUI.lastSelection = -1;
    rulesUI.page = page;
    rulesUI.deleting = -1;
    bool editor = page == RulesEditor, picker = page == RulesPicker;
    ONE(void, rulesUI.editor, "setHidden:", BOOL, !editor);
    ONE(void, rulesUI.list, "setHidden:", BOOL, editor);
    ONE(void, rulesUI.toolbar, "setHidden:", BOOL, page != RulesList);
    ONE(void, rulesUI.browse, "setHidden:", BOOL, !picker);
    MSG(void, rulesUI.ruledPaths, "removeAllObjects");
    ONE(void, rulesUI.reveal, "setHidden:", BOOL, editor || access(rulesPath(), F_OK));
    ONE(void, p.searchField, "setEditable:", BOOL, !editor);
    ONE(void, p.searchField, "setSelectable:", BOOL, !editor);
    ONE(void, p.searchField, "setStringValue:", id,
        STR(editor ? rulesUI.editing < rulesUI.originalCount ? "Edit Rule" : "Add Rule" : ""));
    ONE(void, p.searchField, "setPlaceholderString:", id, STR(picker ? "Search applications…" : "Search rules…"));
    ONE(void, p.searchField, "setAccessibilityLabel:", id,
        GET(p.searchField, editor ? "stringValue" : "placeholderString"));
    ONE(void, rulesUI.table, "setAccessibilityLabel:", id,
        STR(picker ? "Applications" : "Application rules in priority order"));
    ONE(void, rulesUI.save, "setHidden:", BOOL, !editor);
    ONE(void, rulesUI.back, "setHidden:", BOOL, !editor);
    if (!picker) {
        MSG(void, rulesUI.apps, "removeAllObjects");
        MSG(void, rulesUI.matches, "removeAllObjects");
        MSG(void, rulesUI.directory, "release");
        rulesUI.directory = NULL;
        rulesUI.replacing = false;
    }
    if (editor) {
        updateRuleSave();
        return;
    }
    if (picker) {
        for (int i = 0; i < cfg.ruleCount; i++) {
            id path = GET(ruleURL(STR(cfg.rules[i].app)), "path");
            if (path)
                ONE(void, rulesUI.ruledPaths, "addObject:", id, path);
        }
        loadRuleApps(NULL);
    } else {
        ONE(void, rulesUI.scroll, "setFrame:", CGRect, CGRectMake(10, 40, 440, 120));
        refreshRules(-1);
    }
    ONE(BOOL, p.panel, "makeFirstResponder:", id, p.searchField);
}
static bool rulesVisible(void) { return rulesUI.visible; }
static void closeRules(void) {
    if (!rulesUI.visible)
        return;
    rulesUI.visible = false;
    MSG(void, rulesUI.ruledPaths, "removeAllObjects");
    if (rulesUI.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, rulesUI.monitor);
    rulesUI.monitor = NULL;
    ONE(void, rulesUI.panel.panel, "orderOut:", id, NULL);
    MSG(void, rulesUI.apps, "removeAllObjects");
    MSG(void, rulesUI.matches, "removeAllObjects");
    MSG(void, rulesUI.directory, "release");
    rulesUI.directory = NULL;
    rulesUI.rows = 0;
    MSG(void, rulesUI.table, "reloadData");
    ONE(void, rulesUI.title, "setStringValue:", id, STR(""));
    memset(&rulesUI.draft, 0, sizeof rulesUI.draft);
    memset(rulesUI.original, 0, sizeof rulesUI.original);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR(""));
    if (!quitting && !captureRunning() && !sessionLocked) {
        char restore[sizeof boundMode];
        strlcpy(restore, boundMode[0] ? boundMode : "main", sizeof restore);
        mode(restore);
    }
}
static void ruleBack(void) {
    if (rulesUI.deleting >= 0)
        ruleSelection(NULL, NULL, NULL);
    else if (rulesUI.page == RulesPicker && rulesUI.directory)
        loadRuleApps(NULL);
    else if (rulesUI.page == RulesPicker && rulesUI.replacing)
        showRulePage(RulesEditor);
    else if (rulesUI.page == RulesEditor || (rulesUI.page == RulesPicker && cfg.ruleCount))
        showRulePage(cfg.ruleCount ? RulesList : RulesPicker);
    else
        closeRules();
}
static void ruleCommand(id self, SEL sel, id sender) {
    (void)self;
    if (sel == sel_registerName("closeRules:")) {
        closeRules();
        return;
    }
    if (sel == sel_registerName("browseRules:")) {
        loadRuleApps(STR("/Applications"));
        return;
    }
    if (sel == sel_registerName("ruleBack:")) {
        ruleBack();
        return;
    }
    if (sel == sel_registerName("addRule:") || sel == sel_registerName("replaceRuleApp:")) {
        rulesUI.replacing = rulesUI.page == RulesEditor;
        showRulePage(RulesPicker);
    } else if (sel == sel_registerName("ruleClick:")) {
        long row = MSG(long, sender, "clickedRow");
        if (rulesUI.page == RulesPicker && row >= 0)
            pickRulePath(row);
    } else if (sel == sel_registerName("saveRule:"))
        saveRuleDraft();
    else if (sel == sel_registerName("discloseRule:"))
        ONE(void, rulesUI.advanced, "performClick:", id, NULL);
    else if (sel == sel_registerName("titleRule:")) {
        showRuleTitle();
        if (MSG(long, sender, "state"))
            ONE(BOOL, rulesUI.panel.panel, "makeFirstResponder:", id, rulesUI.title);
    } else if (sel == sel_registerName("ruleControl:")) {
        int tag = (int)MSG(long, sender, "tag");
        if (tag <= 9)
            chooseWorkspace(tag);
        else if (tag == 10) {
            rulesUI.custom = !rulesUI.custom;
            if (!rulesUI.custom)
                ONE(void, rulesUI.workspace, "setStringValue:", id, STR(""));
            ruleChips();
            if (rulesUI.custom)
                ONE(BOOL, rulesUI.panel.panel, "makeFirstResponder:", id, rulesUI.workspace);
        } else {
            rulesUI.layoutIndex = tag - 11;
            ruleChips();
        }
    } else {
        int i = selectedRule();
        if (i >= 0)
            editRule(sel == sel_registerName("duplicateRule:") ? cfg.ruleCount : i, cfg.rules[i], "");
    }
}
static bool handleRuleKey(unsigned short code, unsigned long mods) {
    bool cmd = mods & (1UL << 20), shift = mods & (1UL << 17);
    bool enter = code == kVK_Return || code == kVK_ANSI_KeypadEnter;
    if (code == kVK_Escape) {
        ruleBack();
        return true;
    }
    if (rulesUI.deleting >= 0 && enter) {
        changeRules(NULL, sel_registerName("deleteRule:"), NULL);
        return true;
    }
    if (rulesUI.page == RulesEditor) {
        if (enter) {
            saveRuleDraft();
            return true;
        }
        if (cmd)
            return false;
        if (code == kVK_Tab) {
            id controls[] = {rulesUI.replace,  rulesUI.custom ? rulesUI.workspace : rulesUI.chips[0],
                             rulesUI.plus,     rulesUI.layout[rulesUI.layoutIndex],
                             rulesUI.advanced, rulesUI.title};
            int n = MSG(long, rulesUI.advanced, "state") ? 6 : 5;
            id current = GET(rulesUI.panel.panel, "firstResponder");
            int i = 0;
            for (; i < n; i++)
                if (current == controls[i] || (i == 1 && GET(rulesUI.workspace, "currentEditor")) ||
                    (i == 5 && GET(rulesUI.title, "currentEditor")))
                    break;
            int next = i == n ? (shift ? n - 1 : 0) : (i + n + (shift ? -1 : 1)) % n;
            ONE(BOOL, rulesUI.panel.panel, "makeFirstResponder:", id, controls[next]);
            return true;
        }
        if (GET(rulesUI.title, "currentEditor") || GET(rulesUI.workspace, "currentEditor"))
            return false;
        unsigned short digits[] = {kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4, kVK_ANSI_5,
                                   kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8, kVK_ANSI_9};
        for (int i = 0; i < 9; i++)
            if (code == digits[i]) {
                chooseWorkspace(i + 1);
                return true;
            }
        if (code == kVK_LeftArrow || code == kVK_RightArrow) {
            rulesUI.layoutIndex = (rulesUI.layoutIndex + (code == kVK_LeftArrow ? 2 : 1)) % 3;
            ruleChips();
            return true;
        }
        if (code == kVK_ANSI_T) {
            ONE(void, rulesUI.advanced, "performClick:", id, NULL);
            return true;
        }
        if (code == kVK_ANSI_W) {
            ONE(void, rulesUI.plus, "performClick:", id, NULL);
            return true;
        }
        if (code == kVK_ANSI_A) {
            ONE(void, rulesUI.replace, "performClick:", id, NULL);
            return true;
        }
        return false;
    }
    if (cmd && code == kVK_ANSI_R) {
        revealRules(NULL, NULL, NULL);
        return true;
    }
    if (cmd && code == kVK_ANSI_N && rulesUI.page == RulesList) {
        ruleCommand(NULL, sel_registerName("addRule:"), NULL);
        return true;
    }
    if (code == kVK_UpArrow || code == kVK_DownArrow) {
        bool up = code == kVK_UpArrow;
        if (cmd && rulesUI.page == RulesList)
            changeRules(NULL, sel_registerName("moveRule:"), up ? rulesUI.left : rulesUI.right);
        else {
            long row = MSG(long, rulesUI.table, "selectedRow");
            if (rulesUI.page == RulesPicker && !rulesUI.directory && row < 0) {
                if (up)
                    selectRuleRow(rulesUI.rows - 1);
            } else if (rulesUI.page == RulesPicker && !rulesUI.directory && !up && row + 1 == rulesUI.rows)
                ONE(void, rulesUI.table, "deselectAll:", id, NULL);
            else
                selectRuleRow(row + (up ? -1 : 1));
        }
        return true;
    }
    if (rulesUI.page == RulesPicker) {
        if (enter)
            pickRulePath(MSG(long, rulesUI.table, "selectedRow"));
        return enter;
    }
    if (enter || (cmd && (code == kVK_ANSI_E || code == kVK_ANSI_D))) {
        ruleCommand(NULL, sel_registerName(cmd && code == kVK_ANSI_D ? "duplicateRule:" : "editRule:"), NULL);
        return true;
    }
    if (cmd && code == kVK_Delete) {
        changeRules(NULL, sel_registerName("deleteRule:"), NULL);
        return true;
    }
    if (cmd && code == kVK_ANSI_B && selectedRule() >= 0) {
        changeRules(NULL, sel_registerName("toggleSelectedRule:"), NULL);
        return true;
    }
    return false;
}
static void makeRulesWindow(void) {
    Class badge = objc_allocateClassPair(CLS("NSView"), "OrbitRuleBadge", 0);
    class_addMethod(badge, sel_registerName("drawRect:"), (IMP)drawRuleBadge, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    objc_registerClassPair(badge);
    Class row = objc_allocateClassPair(CLS("NSTableRowView"), "OrbitRuleRow", 0);
    class_addMethod(row, sel_registerName("drawSelectionInRect:"), (IMP)ruleHighlight,
                    "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    objc_registerClassPair(row);
    OrbitPanel p = rulesUI.panel =
        makeOrbitPanel(CLS("NSView"), rulesTarget(), sel_registerName("closeRules:"), "Search applications…", "");
    rulesUI.apps = GET(CLS("NSMutableOrderedSet"), "new");
    rulesUI.ruledPaths = GET(CLS("NSMutableSet"), "new");
    rulesUI.matches = GET(CLS("NSMutableArray"), "new");
    double h = SwHeaderH + RulesBody + SwFootH;
    ONE(void, p.panel, "setContentSize:", CGSize, CGSizeMake(SwW, h));
    layoutOrbitPanel(p, RulesBody);
    ONE(void, p.searchField, "setFrame:", CGRect, CGRectMake(48, h - SwHeaderH + 7, SwW - 82, 22));
    ONE(void, p.footSep, "setFrame:", CGRect, CGRectMake(0, SwFootH + 4, SwW, 1));
    ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(
        GET(CLS("NSNotificationCenter"), "defaultCenter"), sel_registerName("addObserver:selector:name:object:"),
        rulesTarget(), sel_registerName("closeRules:"), NSWindowDidResignKeyNotification, p.panel);
    ONE(void, p.panel, "setTitle:", id, STR("Application Rules"));
    CGRect body = CGRectMake(0, 0, SwW, RulesBody);
    id v = rulesUI.list = ruleView("NSView", p.listView, body);
    rulesUI.editor = ruleView("NSView", p.listView, body);
    makeRuleEditor();
    rulesUI.message = panelLabel(v, STR(""), CGRectMake(16, 173, 386, 18), uiInkColor(.62), 12.);
    rulesUI.reveal = ruleSymbol(v, CGRectMake(416, 170, 30, 26), "folder", "Show in Finder", "revealRules:");
    rulesUI.browse = ruleButton(v, CGRectMake(30, 6, 380, 31), "    Browse…", "browseRules:");
    ONE(void, rulesUI.browse, "setAlignment:", long, 0);
    ONE(void, rulesUI.browse, "setImage:", id, clipSymbol("folder", "Browse", 15., 0.));
    ONE(void, rulesUI.browse, "setImagePosition:", long, 2);
    ONE(void, rulesUI.browse, "setImageHugsTitle:", BOOL, YES);
    id scroll = rulesUI.scroll = ruleView("NSScrollView", v, CGRectMake(10, 4, 440, 160));
    Class scrollerClass = objc_allocateClassPair(CLS("NSScroller"), "OrbitRulesScroller", 0);
    SEL slot = sel_registerName("drawKnobSlotInRect:highlight:");
    class_addMethod(scrollerClass, slot, (IMP)clipDrawScrollTrack,
                    method_getTypeEncoding(class_getInstanceMethod(CLS("NSScroller"), slot)));
    class_addMethod(scrollerClass, sel_registerName("drawKnob"), (IMP)clipDrawScrollKnob, "v@:");
    objc_registerClassPair(scrollerClass);
    id scroller = ONE(id, GET(scrollerClass, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 12, 120));
    ONE(void, scroller, "setControlSize:", long, 1);
    ONE(void, scroll, "setScrollerStyle:", long, 0);
    ONE(void, scroll, "setVerticalScroller:", id, scroller);
    MSG(void, scroller, "release");
    ONE(void, scroll, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, scroll, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, scroll, "setDrawsBackground:", BOOL, NO);
    id table = rulesUI.table =
        ONE(id, GET(CLS("NSTableView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 440, 160));
    ONE(void, table, "setFocusRingType:", long, 1);
    ONE(void, table, "setIntercellSpacing:", CGSize, CGSizeZero);
    ruleAction(table, "ruleClick:");
    ONE(void, table, "setStyle:", long, 1);

    ONE(void, table, "setHeaderView:", id, NULL);
    ONE(void, table, "setRowHeight:", double, SwRowH);
    ONE(void, table, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));

    ONE(void, table, "setAllowsColumnReordering:", BOOL, NO);
    id column = ONE(id, GET(CLS("NSTableColumn"), "alloc"), "initWithIdentifier:", id, STR("rule"));
    ONE(void, column, "setWidth:", double, 422.);
    ONE(void, table, "addTableColumn:", id, column);
    MSG(void, column, "release");
    ONE(void, table, "setDelegate:", id, rulesTarget());
    ONE(void, table, "setDataSource:", id, rulesTarget());
    ONE(void, table, "setTarget:", id, rulesTarget());
    ONE(void, table, "setDoubleAction:", SEL, sel_registerName("editRule:"));
    ONE(void, table, "registerForDraggedTypes:", id,
        ONE(id, CLS("NSArray"), "arrayWithObject:", id, STR("local.orbit.rule")));
    ((void (*)(id, SEL, unsigned long, BOOL))objc_msgSend)(
        table, sel_registerName("setDraggingSourceOperationMask:forLocal:"), 16UL, YES);
    ONE(void, scroll, "setDocumentView:", id, table);
    MSG(void, table, "release");
    id bar = rulesUI.toolbar = ruleView("NSView", v, CGRectMake(12, 4, 436, 34));
    uiDivider(bar, CGRectMake(0, 33, 436, 1));
    rulesUI.left = ruleSymbol(bar, CGRectMake(0, 3, 28, 26), "arrow.up", "Move rule up", "moveRule:");
    rulesUI.right = ruleSymbol(bar, CGRectMake(34, 3, 28, 26), "arrow.down", "Move rule down", "moveRule:");
    rulesUI.remove = ruleButton(bar, CGRectMake(74, 3, 66, 26), "Delete", "deleteRule:");
    rulesUI.duplicate = ruleButton(bar, CGRectMake(152, 3, 82, 26), "Duplicate", "duplicateRule:");
    rulesUI.edit = ruleButton(bar, CGRectMake(247, 3, 58, 26), "Edit", "editRule:");
    ruleButton(bar, CGRectMake(338, 3, 94, 26), "+ Add Rule", "addRule:");
    rulesUI.save = ruleButton(p.fxView, CGRectZero, "↵ Save Rule", "saveRule:");
    rulesUI.back = ruleButton(p.fxView, CGRectZero, "Esc Back", "ruleBack:");
    id actions[] = {rulesUI.save, rulesUI.back};
    for (int i = 0; i < 2; i++) {
        ONE(void, actions[i], "setFont:", id, GET(p.hintLabel, "font"));
        ONE(void, actions[i], "setContentTintColor:", id, uiInkColor(.62));
    }
    ONE(void, rulesUI.save, "setAccessibilityLabel:", id, STR("Save Rule"));
    ONE(void, rulesUI.back, "setAccessibilityLabel:", id, STR("Back"));
}
static void openRulesForApp(bool focused, id front) {
    if (quitting || sessionLocked || captureRunning())
        return;
    WindowRule draft = {0};
    char title[128] = {0};
    if (front) {
        const char *bundle = MSG(const char *, GET(front, "bundleIdentifier"), "UTF8String");
        if (!bundle || !*bundle || strlen(bundle) >= sizeof draft.app)
            return;
        if (!focusedRule(&draft, title, sizeof title) || strcmp(draft.app, bundle)) {
            draft = (WindowRule){.layout = "tiling"};
            strlcpy(draft.app, bundle, sizeof draft.app);
            strlcpy(draft.workspace, cfg.names[current], sizeof draft.workspace);
            title[0] = 0;
        }
    } else if (focused && !focusedRule(&draft, title, sizeof title)) {
        MSG(void, CLS("NSSound"), "beep");
        return;
    }
    if (!rulesUI.panel.panel)
        makeRulesWindow();
    OrbitPanel p = rulesUI.panel;
    if (rulesUI.visible) {
        ONE(void, p.panel, "makeKeyAndOrderFront:", id, NULL);
        return;
    }
    switcherClosePanel(false);
    clipClosePanel(false);
    pmClosePanel(false);
    clearKeysFrom(0);
    rulesUI.visible = true;
    rulesUI.replacing = false;
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    double h = SwHeaderH + RulesBody + SwFootH;
    ONE(void, p.panel, "setFrameOrigin:", CGPoint,
        CGPointMake(round(CGRectGetMidX(vis) - SwW * .5), round(CGRectGetMidY(vis) - h * .5 + vis.size.height * .06)));
    refreshOrbitPanel(p);
    if (focused && cfg.ruleCount < 64)
        editRule(cfg.ruleCount, draft, title);
    else
        showRulePage(cfg.ruleCount ? RulesList : RulesPicker);
    if (focused && cfg.ruleCount >= 64)
        ruleHint("Orbit supports up to 64 rules.");
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, p.panel, "makeKeyAndOrderFront:", id, NULL);
    if (rulesUI.page != RulesEditor)
        ONE(BOOL, p.panel, "makeFirstResponder:", id, p.searchField);
    rulesUI.monitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          if (GET(ev, "window") != rulesUI.panel.panel || GET(app, "keyWindow") != rulesUI.panel.panel)
              return ev;
          id editor = GET(rulesUI.panel.panel, "firstResponder");
          if (ONE(BOOL, editor, "respondsToSelector:", SEL, sel_registerName("hasMarkedText")) &&
              MSG(BOOL, editor, "hasMarkedText"))
              return ev;
          unsigned short key = MSG(unsigned short, ev, "keyCode");
          if (MSG(BOOL, ev, "isARepeat") &&
              (key == kVK_Return || key == kVK_ANSI_KeypadEnter || key == kVK_Escape ||
               (key == kVK_Delete && (MSG(unsigned long, ev, "modifierFlags") & (1UL << 20)))))
              return NULL;
          return handleRuleKey(key, MSG(unsigned long, ev, "modifierFlags")) ? NULL : ev;
        });
}
static void openRules(bool focused) { openRulesForApp(focused, NULL); }
static void rulesMenuAction(id self, SEL sel, id sender) {
    (void)self;
    openRulesForApp(sel == sel_registerName("quickRule:"), GET(sender, "representedObject"));
}
static void registerRuleActions(Class cls) {
    const struct {
        const char *sel;
        IMP fn;
        const char *types;
    } actions[] = {
        {"browseRules:", (IMP)ruleCommand, "v@:@"},
        {"comboBoxSelectionDidChange:", (IMP)ruleTextChanged, "v@:@"},
        {"closeRules:", (IMP)ruleCommand, "v@:@"},
        {"ruleBack:", (IMP)ruleCommand, "v@:@"},
        {"replaceRuleApp:", (IMP)ruleCommand, "v@:@"},
        {"discloseRule:", (IMP)ruleCommand, "v@:@"},
        {"titleRule:", (IMP)ruleCommand, "v@:@"},
        {"ruleClick:", (IMP)ruleCommand, "v@:@"},
        {"ruleControl:", (IMP)ruleCommand, "v@:@"},
        {"tableView:rowViewForRow:", (IMP)ruleRowView, "@@:@q"},
        {"revealRules:", (IMP)revealRules, "v@:@"},
        {"showRules:", (IMP)rulesMenuAction, "v@:@"},
        {"quickRule:", (IMP)rulesMenuAction, "v@:@"},
        {"addRule:", (IMP)ruleCommand, "v@:@"},
        {"editRule:", (IMP)ruleCommand, "v@:@"},
        {"duplicateRule:", (IMP)ruleCommand, "v@:@"},
        {"deleteRule:", (IMP)changeRules, "v@:@"},
        {"toggleRule:", (IMP)changeRules, "v@:@"},
        {"moveRule:", (IMP)changeRules, "v@:@"},
        {"saveRule:", (IMP)ruleCommand, "v@:@"},
        {"controlTextDidChange:", (IMP)ruleTextChanged, "v@:@"},
        {"numberOfRowsInTableView:", (IMP)numberOfRules, "q@:@"},
        {"tableView:viewForTableColumn:row:", (IMP)ruleRow, "@@:@@q"},
        {"tableViewSelectionDidChange:", (IMP)ruleSelection, "v@:@"},
        {"tableView:pasteboardWriterForRow:", (IMP)ruleWriter, "@@:@q"},
        {"tableView:validateDrop:proposedRow:proposedDropOperation:", (IMP)validateRuleDrop, "Q@:@@qq"},
        {"tableView:acceptDrop:row:dropOperation:", (IMP)acceptRuleDrop, __OBJC_BOOL_IS_BOOL ? "B@:@@qq" : "c@:@@qq"}};
    for (size_t i = 0; i < sizeof actions / sizeof *actions; i++)
        class_addMethod(cls, sel_registerName(actions[i].sel), actions[i].fn, actions[i].types);
}
