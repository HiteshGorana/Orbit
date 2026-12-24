#pragma once

enum RulePage { RulesList, RulesPicker, RulesEditor, RulesTest };
enum { RulesW = 640, RulesHeaderH = 42, RulesRowH = 40, RulesVisibleRows = 6, RulesFootH = 34, RulesEditorBody = 216 };
static id ruleShortcut;
static struct {
    OrbitPanel panel;
    enum RulePage page;
    id scroll, save, back, replace, table, list, editor, message, reveal, monitor, plusBtn, moreBtn, headerTitle;
    id icon, name, bundle, workspace, title, titleMode, advanced, disclosure, anyWs, chips[9], layout[3], plus, any, conflict;
    id apps, matches, directory, browse, ruledPaths, frontPath, testRows;
    unsigned long running;
    bool visible, replacing, installed, custom;
    int lastSelection, visibleRules[64], rows, editing, deleting, layoutIndex, testCount, testRuleIdx;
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
static double rulesBodyHeight(void) {
    if (rulesUI.page == RulesEditor)
        return RulesEditorBody;
    int count = rulesUI.page == RulesTest ? rulesUI.testCount : rulesUI.rows;
    int visible = count < 1 ? 1 : count < RulesVisibleRows ? count : RulesVisibleRows;
    double listH = visible * RulesRowH + 8.;
    if (rulesUI.page == RulesPicker) {
        bool showMsg = rulesUI.directory != NULL || rulesUI.rows == 0;
        return (showMsg ? 26. : 0.) + listH + (rulesUI.directory ? 0. : 38.);
    }
    if (rulesUI.page == RulesTest)
        return 76. + (rulesUI.testCount ? listH : 32.);
    return rulesUI.rows ? listH : 76.;
}
static void layoutRulesPanel(void) {
    OrbitPanel p = rulesUI.panel;
    if (!p.panel || !p.fxView)
        return;
    double bodyH = rulesBodyHeight();
    double h = RulesHeaderH + bodyH + RulesFootH;
    CGRect cur = rect(p.panel, "frame");
    double top = CGRectGetMaxY(cur);
    double y = top - h;
    CGRect vis = clipVisibleFrameFor(CGPointMake(CGRectGetMidX(cur), top));
    if (!CGRectIsEmpty(vis)) {
        if (y < CGRectGetMinY(vis) + 8)
            y = CGRectGetMinY(vis) + 8;
        if (y + h > CGRectGetMaxY(vis) - 8)
            y = CGRectGetMaxY(vis) - h - 8;
    }
    CGRect f = CGRectMake(cur.origin.x, round(y), RulesW, h);
    if (!CGRectEqualToRect(cur, f))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(p.panel, sel_registerName("setFrame:display:"), f,
                                                        rulesUI.visible);
    ONE(void, p.fxView, "setFrame:", CGRect, CGRectMake(0, 0, RulesW, h));
    ONE(void, p.searchIcon, "setFrame:", CGRect, CGRectMake(14, h - RulesHeaderH + 12, 18, 18));
    ONE(void, p.headerPipe, "setFrame:", CGRect, CGRectMake(40, h - RulesHeaderH + 13, 1, 16));
    ONE(void, p.searchField, "setFrame:", CGRect, CGRectMake(48, h - RulesHeaderH + 10, RulesW - 110, 22));
    ONE(void, rulesUI.plusBtn, "setFrame:", CGRect, CGRectMake(RulesW - 58, h - RulesHeaderH + 10, 22, 22));
    ONE(void, p.closeBtn, "setFrame:", CGRect, CGRectMake(RulesW - 32, h - RulesHeaderH + 10, 22, 22));
    ONE(void, p.headerSep, "setFrame:", CGRect, CGRectMake(0, h - RulesHeaderH, RulesW, 1));
    ONE(void, rulesUI.back, "setFrame:", CGRect, CGRectMake(46, h - RulesHeaderH + 10, 22, 22));
    ONE(void, rulesUI.headerTitle, "setFrame:", CGRect, CGRectMake(70, h - RulesHeaderH + 10, RulesW - 108, 22));
    ONE(void, p.listView, "setFrame:", CGRect, CGRectMake(0, RulesFootH, RulesW, bodyH));
    ONE(void, p.footSep, "setFrame:", CGRect, CGRectMake(0, RulesFootH, RulesW, 1));
    ONE(void, rulesUI.list, "setFrame:", CGRect, CGRectMake(0, 0, RulesW, bodyH));
    ONE(void, rulesUI.editor, "setFrame:", CGRect, CGRectMake(0, 0, RulesW, bodyH));
    bool hasMsg = (rulesUI.page == RulesPicker && (rulesUI.directory != NULL || rulesUI.rows == 0)) ||
                  rulesUI.page == RulesTest;
    ONE(void, rulesUI.message, "setHidden:", BOOL, !hasMsg);
    if (hasMsg) {
        double msgH = rulesUI.page == RulesTest ? bodyH - 18. : 18.;
        ONE(void, rulesUI.message, "setFrame:", CGRect, CGRectMake(20, bodyH - msgH - 8., RulesW - 40, msgH));
    }
    ONE(void, rulesUI.reveal, "setHidden:", BOOL, YES);
    double browseH = (rulesUI.page == RulesPicker && !rulesUI.directory) ? 38. : 0.;
    if (browseH)
        ONE(void, rulesUI.browse, "setFrame:", CGRect, CGRectMake(16, 4, RulesW - 32, 30));
    double msgPad = rulesUI.page == RulesTest ? 76. : hasMsg ? 26. : 0.;
    ONE(void, rulesUI.scroll, "setHidden:", BOOL, rulesUI.page == RulesTest && !rulesUI.testCount);
    ONE(void, rulesUI.scroll, "setFrame:", CGRect,
        CGRectMake(0, browseH, RulesW, fmax(40., bodyH - msgPad - browseH)));
    ONE(void, rulesUI.moreBtn, "setFrame:", CGRect, CGRectMake(RulesW - 42, 5, 30, 24));
    ONE(void, rulesUI.moreBtn, "setHidden:", BOOL, rulesUI.page != RulesList || !rulesUI.rows);
    bool editor = rulesUI.page == RulesEditor;
    ONE(void, rulesUI.save, "setHidden:", BOOL, !editor);
    if (editor)
        ONE(void, rulesUI.save, "setFrame:", CGRect, CGRectMake(RulesW - 118, 5, 102, 24));
    ONE(void, p.hintLabel, "setFrame:", CGRect, CGRectMake(16, 9, RulesW - (editor ? 140 : 60), 16));
    ONE(void, p.hintLabel, "setAlignment:", long, editor || rulesUI.page == RulesList ? 0 : 1);
}
static void ruleHint(const char *text) {
    ONE(void, rulesUI.panel.hintLabel, "setStringValue:", id, STR(text ? text : ""));
    ONE(void, rulesUI.panel.hintLabel, "setToolTip:", id, STR(text ? text : ""));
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
        rulesUI.lastSelection = (int)selected;
        return;
    }
    if (rulesUI.page == RulesTest) {
        ruleHint("Esc Back");
        return;
    }
    rulesUI.deleting = -1;
    if (rulesUI.page == RulesList)
        ruleHint("↵ Edit     ⌘N New Rule");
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
    bool hasQ = MSG(unsigned long, query, "length") != 0;
    rulesUI.rows = 0;
    int row = -1;
    for (int i = 0; i < cfg.ruleCount; i++) {
        WindowRule *r = &cfg.rules[i];
        if (hasQ && !ONE(BOOL, ruleAppName(STR(r->app)), "localizedCaseInsensitiveContainsString:", id, query) &&
            !ONE(BOOL, STR(r->app), "localizedCaseInsensitiveContainsString:", id, query) &&
            !ONE(BOOL, STR(r->workspace), "localizedCaseInsensitiveContainsString:", id, query) &&
            !ONE(BOOL, STR(r->title), "localizedCaseInsensitiveContainsString:", id, query))
            continue;
        if (select == i)
            row = rulesUI.rows;
        rulesUI.visibleRules[rulesUI.rows++] = i;
    }
    MSG(void, rulesUI.table, "reloadData");
    layoutRulesPanel();
    selectRuleRow(row < 0 ? 0 : row);
    ruleSelection(NULL, NULL, NULL);
}
static bool commitRules(WindowRule *next, int count, int select) {
    const char *error = saveWindowRules(rulesPath(), &cfg, next, count);
    refreshRules(select);
    if (error)
        ruleHint(error);
    return !error;
}
static void revealRules(id self, SEL sel, id sender) {
    (void)self;
    (void)sel;
    (void)sender;
    if (access(rulesPath(), F_OK))
        return;
    id url = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(rulesPath()));
    ONE(void, rulesWorkspace(), "activateFileViewerSelectingURLs:", id,
        ONE(id, CLS("NSArray"), "arrayWithObject:", id, url));
}
static void runTestRule(int index) {
    if (index < 0 || index >= cfg.ruleCount)
        return;
    rulesUI.testRuleIdx = index;
    MSG(void, rulesUI.testRows, "removeAllObjects");
    const WindowRule *r = &cfg.rules[index];
    CFArrayRef list =
        CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (list) {
        CFIndex n = CFArrayGetCount(list);
        for (CFIndex i = 0; i < n; i++) {
            CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
            CFNumberRef pidNum = CFDictionaryGetValue(info, kCGWindowOwnerPID);
            if (!pidNum)
                continue;
            pid_t pid = 0;
            CFNumberGetValue(pidNum, kCFNumberIntType, &pid);
            id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
            const char *bid = running ? MSG(const char *, GET(running, "bundleIdentifier"), "UTF8String") : NULL;
            if (!bid || strcmp(bid, r->app))
                continue;
            CFStringRef winTitle = CFDictionaryGetValue(info, kCGWindowName);
            const char *tstr = "";
            char tbuf[256] = "";
            if (winTitle && CFStringGetCString(winTitle, tbuf, sizeof tbuf, kCFStringEncodingUTF8))
                tstr = tbuf;
            if (*r->title && !strcasestr(tstr, r->title))
                continue;
            CGRect bounds = CGRectZero;
            CFDictionaryRef bdict = CFDictionaryGetValue(info, kCGWindowBounds);
            if (bdict)
                CGRectMakeWithDictionaryRepresentation(bdict, &bounds);
            char summary[320];
            snprintf(summary, sizeof summary, "%s — %.0f × %.0f", *tstr ? tstr : "(Untitled window)",
                     bounds.size.width, bounds.size.height);
            ONE(void, rulesUI.testRows, "addObject:", id, STR(summary));
        }
        CFRelease(list);
    }
    rulesUI.testCount = (int)MSG(unsigned long, rulesUI.testRows, "count");
    showRulePage(RulesTest);
}
static void changeRules(id self, SEL sel, id sender) {
    (void)self;
    if (rulesUI.page != RulesList)
        return;
    int i = sender && ONE(BOOL, sender, "respondsToSelector:", SEL, sel_registerName("tag"))
                ? (int)MSG(long, sender, "tag")
                : selectedRule();
    if (i < 0 || i >= cfg.ruleCount)
        i = selectedRule();
    if (i < 0 || i >= cfg.ruleCount)
        return;
    int count = cfg.ruleCount;
    WindowRule next[64];
    memcpy(next, cfg.rules, sizeof next);
    if (sel == sel_registerName("toggleRule:") || sel == sel_registerName("toggleSelectedRule:"))
        next[i].disabled = !next[i].disabled;
    else if (sel == sel_registerName("deleteRule:")) {
        if (rulesUI.deleting != i) {
            rulesUI.deleting = i;
            ruleHint("Delete this rule?     ↵ Confirm     Esc Cancel");
            return;
        }
        memmove(next + i, next + i + 1, (count - i - 1) * sizeof *next);
        count--;
        if (i == count)
            i--;
    } else
        return;
    commitRules(next, count, i);
}
static void addRuleMenuItem(id menu, const char *title, const char *action, long tag) {
    id mi = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"),
                                                         STR(title), sel_registerName(action), STR(""));
    ONE(void, mi, "setTarget:", id, rulesTarget());
    ONE(void, mi, "setTag:", long, tag);
}
static void showRuleContextMenu(int index, CGPoint viewPt, id anchor) {
    if (index < 0 || index >= cfg.ruleCount)
        return;
    id menu = GET(CLS("NSMenu"), "new");
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    addRuleMenuItem(menu, "Edit  ↵", "editRule:", index);
    addRuleMenuItem(menu, "Duplicate  ⌘D", "duplicateRule:", index);
    addRuleMenuItem(menu, cfg.rules[index].disabled ? "Enable  ⌘B" : "Disable  ⌘B", "toggleRule:", index);
    addRuleMenuItem(menu, "Test Rule", "testRule:", index);
    addRuleMenuItem(menu, "Reveal in Finder", "revealRules:", index);
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    addRuleMenuItem(menu, "Delete  ⌘⌫", "deleteRule:", index);
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, viewPt, anchor);
    MSG(void, menu, "release");
}
static long numberOfRules(id self, SEL sel, id table) {
    (void)self;
    (void)sel;
    (void)table;
    if (rulesUI.page == RulesTest)
        return rulesUI.testCount;
    return rulesUI.rows;
}
static BOOL ruleRowEmphasized(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}
static void ruleHighlight(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    orbitPanelFill(CGRectInset(rect(self, "bounds"), 8, 2), orbitPanelBlue(.18), 6.5);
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
    if (rulesUI.page == RulesEditor)
        return NULL;
    if (rulesUI.page == RulesTest) {
        if (row < 0 || row >= rulesUI.testCount)
            return NULL;
        id v = ONE(id, GET(CLS("NSTableCellView"), "alloc"), "initWithFrame:", CGRect,
                   CGRectMake(0, 0, RulesW, RulesRowH));
        const WindowRule *r = &cfg.rules[rulesUI.testRuleIdx];
        id icon = ruleView("NSImageView", v, CGRectMake(18, 9, 22, 22));
        ONE(void, icon, "setImageScaling:", long, 3);
        ONE(void, icon, "setImage:", id, ruleIcon(STR(r->app)));
        id text = ONE(id, rulesUI.testRows, "objectAtIndex:", unsigned long, row);
        id lbl = panelLabel(v, text, CGRectMake(50, 10, RulesW - 72, 20), uiInkColor(.90), 12.5);
        ONE(void, lbl, "setLineBreakMode:", long, 4);
        return MSG(id, v, "autorelease");
    }
    if (row < 0 || row >= rulesUI.rows)
        return NULL;
    id v = ONE(id, GET(CLS("NSTableCellView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, RulesW, RulesRowH));
    id icon = ruleView("NSImageView", v, CGRectMake(18, 9, 22, 22));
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
        panelLabel(v, name, CGRectMake(50, 10, exists ? 440 : 540, 20), uiInkColor(.92), 13.);
        if (exists)
            panelLabel(v, STR("Has rule"), CGRectMake(RulesW - 92, 11, 70, 18), uiInkColor(.48), 11.);
    } else {
        int index = rulesUI.visibleRules[row];
        WindowRule *r = &cfg.rules[index];
        bool off = r->disabled;
        id bundle = STR(r->app);
        ONE(void, icon, "setImage:", id, ruleIcon(bundle));
        ONE(void, icon, "setAlphaValue:", double, off ? .45 : 1.);
        id primary = uiInkColor(off ? .48 : .92);
        id secondary = uiInkColor(off ? .38 : .64);
        id name = ruleAppName(bundle);
        id nl = panelLabel(v, name, CGRectMake(50, 10, 260, 20), primary, 13.);
        ONE(void, nl, "setLineBreakMode:", long, 4);
        if (*r->title) {
            MSG(void, nl, "sizeToFit");
            double nw = fmin(200., ceil(rect(nl, "frame").size.width));
            ONE(void, nl, "setFrame:", CGRect, CGRectMake(50, 10, nw, 20));
            char tbuf[140];
            snprintf(tbuf, sizeof tbuf, "“%s”", r->title);
            id tl = panelLabel(v, STR(tbuf), CGRectMake(58 + nw, 11, fmax(0., 318 - (58 + nw)), 17),
                               uiInkColor(off ? .34 : .50), 11.5);
            ONE(void, tl, "setLineBreakMode:", long, 4);
        }
        char wsLabel[48];
        if (*r->workspace)
            snprintf(wsLabel, sizeof wsLabel, "Workspace %s", r->workspace);
        else
            strlcpy(wsLabel, "Any Workspace", sizeof wsLabel);
        panelLabel(v, STR(wsLabel), CGRectMake(340, 10, 132, 20), secondary, 12.5);
        panelLabel(v, STR(!*r->layout ? "Default" : *r->layout == 'f' ? "Floating" : "Tiling"),
                   CGRectMake(486, 10, 82, 20), secondary, 12.5);
        if (off)
            panelLabel(v, STR("Off"), CGRectMake(RulesW - 48, 11, 28, 17), uiInkColor(.48), 11.);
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
static void showRulePage(enum RulePage page) {
    OrbitPanel p = rulesUI.panel;
    ONE(BOOL, p.panel, "makeFirstResponder:", id, NULL);
    rulesUI.rows = 0;
    if (page != RulesTest)
        MSG(void, rulesUI.table, "reloadData");
    rulesUI.lastSelection = -1;
    rulesUI.page = page;
    rulesUI.deleting = -1;
    bool editor = page == RulesEditor, picker = page == RulesPicker, testing = page == RulesTest;
    bool hasSearch = page == RulesList || picker;
    ONE(void, rulesUI.editor, "setHidden:", BOOL, !editor);
    ONE(void, rulesUI.list, "setHidden:", BOOL, editor);
    ONE(void, rulesUI.browse, "setHidden:", BOOL, !picker);
    ONE(void, p.searchField, "setHidden:", BOOL, !hasSearch);
    ONE(void, rulesUI.plusBtn, "setHidden:", BOOL, page != RulesList);
    ONE(void, rulesUI.back, "setHidden:", BOOL, !(editor || testing));
    ONE(void, rulesUI.headerTitle, "setHidden:", BOOL, !(editor || testing));
    MSG(void, rulesUI.ruledPaths, "removeAllObjects");
    if (editor) {
        ONE(void, rulesUI.headerTitle, "setStringValue:", id,
            STR(rulesUI.editing < rulesUI.originalCount ? "Edit Rule" : "New Rule"));
        ONE(void, rulesUI.back, "setToolTip:", id, STR("Back (Esc)"));
    } else if (testing) {
        char buf[160];
        const WindowRule *r = &cfg.rules[rulesUI.testRuleIdx];
        const char *appName = MSG(const char *, ruleAppName(STR(r->app)), "UTF8String");
        snprintf(buf, sizeof buf, "Test Rule · %s", appName);
        ONE(void, rulesUI.headerTitle, "setStringValue:", id, STR(buf));
        char cond[160], ws[64], countLine[64], msg[384];
        if (*r->title)
            snprintf(cond, sizeof cond, "Title contains “%s”", r->title);
        else
            strlcpy(cond, "Any title", sizeof cond);
        if (*r->workspace)
            snprintf(ws, sizeof ws, "Workspace %s", r->workspace);
        else
            strlcpy(ws, "Any Workspace", sizeof ws);
        if (rulesUI.testCount)
            snprintf(countLine, sizeof countLine, "%d matching %s open", rulesUI.testCount,
                     rulesUI.testCount == 1 ? "window" : "windows");
        else
            strlcpy(countLine, "No matching windows open", sizeof countLine);
        const char *beh = !*r->layout ? "Default" : *r->layout == 'f' ? "Floating" : "Tiling";
        snprintf(msg, sizeof msg, "Condition\t%s\nWorkspace\t%s\nBehavior\t%s\n\n%s", cond, ws, beh, countLine);
        id para = MSG(id, CLS("NSMutableParagraphStyle"), "new");
        id stops = GET(CLS("NSMutableArray"), "array");
        id tab = ((id (*)(id, SEL, unsigned long, double, id))objc_msgSend)(
            GET(CLS("NSTextTab"), "alloc"), sel_registerName("initWithTextAlignment:location:options:"), 0UL, 96.,
            MSG(id, CLS("NSDictionary"), "dictionary"));
        ONE(void, stops, "addObject:", id, tab);
        MSG(void, tab, "release");
        ONE(void, para, "setTabStops:", id, stops);
        ONE(void, para, "setLineSpacing:", double, 3.);
        id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName, NSParagraphStyleAttributeName};
        id vals[] = {ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.5), uiInkColor(.86), para};
        id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
        id astr = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSMutableAttributedString"), "alloc"),
                                                         sel_registerName("initWithString:attributes:"), STR(msg),
                                                         attrs);
        const char *labels[] = {"Condition", "Workspace", "Behavior"};
        for (int i = 0; i < 3; i++) {
            PmRange found = ((PmRange (*)(id, SEL, id))objc_msgSend)(STR(msg), sel_registerName("rangeOfString:"),
                                                                    STR(labels[i]));
            if (found.length)
                ((void (*)(id, SEL, id, id, PmRange))objc_msgSend)(astr, sel_registerName("addAttribute:value:range:"),
                                                                   NSForegroundColorAttributeName, uiInkColor(.52),
                                                                   found);
        }
        PmRange tail = ((PmRange (*)(id, SEL, id))objc_msgSend)(STR(msg), sel_registerName("rangeOfString:"),
                                                                STR(countLine));
        if (tail.length)
            ((void (*)(id, SEL, id, id, PmRange))objc_msgSend)(astr, sel_registerName("addAttribute:value:range:"),
                                                               NSForegroundColorAttributeName, uiInkColor(.58), tail);
        ONE(void, rulesUI.message, "setAttributedStringValue:", id, astr);
        MSG(void, astr, "release");
        MSG(void, para, "release");
        MSG(void, rulesUI.table, "reloadData");
    } else {
        ONE(void, p.searchField, "setEditable:", BOOL, YES);
        ONE(void, p.searchField, "setSelectable:", BOOL, YES);
        ONE(void, p.searchField, "setStringValue:", id, STR(""));
        ONE(void, p.searchField, "setPlaceholderString:", id,
            STR(picker ? "Search applications…" : "Search rules…"));
        ONE(void, p.searchField, "setAccessibilityLabel:", id, GET(p.searchField, "placeholderString"));
        ONE(void, rulesUI.table, "setAccessibilityLabel:", id,
            STR(picker ? "Applications" : "Application rules in priority order"));
    }
    if (!picker) {
        MSG(void, rulesUI.apps, "removeAllObjects");
        MSG(void, rulesUI.matches, "removeAllObjects");
        MSG(void, rulesUI.directory, "release");
        rulesUI.directory = NULL;
        rulesUI.replacing = false;
    }
    if (editor) {
        layoutRulesPanel();
        updateRuleSave();
        return;
    }
    if (testing) {
        layoutRulesPanel();
        ruleHint("Esc Back");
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
        refreshRules(-1);
    }
    layoutRulesPanel();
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
    MSG(void, rulesUI.testRows, "removeAllObjects");
    MSG(void, rulesUI.directory, "release");
    rulesUI.directory = NULL;
    MSG(void, rulesUI.frontPath, "release");
    rulesUI.frontPath = NULL;
    rulesUI.rows = 0;
    rulesUI.testCount = 0;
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
    else if (rulesUI.page == RulesTest)
        showRulePage(RulesList);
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
    if (sel == sel_registerName("ruleMoreMenu:")) {
        int i = selectedRule();
        if (i >= 0)
            showRuleContextMenu(i, CGPointMake(0, 24), sender);
        return;
    }
    if (sel == sel_registerName("testRule:")) {
        int i = sender && ONE(BOOL, sender, "respondsToSelector:", SEL, sel_registerName("tag"))
                    ? (int)MSG(long, sender, "tag")
                    : selectedRule();
        runTestRule(i);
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
        if (tag == 0) {
            ONE(void, rulesUI.workspace, "setStringValue:", id, STR(""));
            rulesUI.custom = false;
            ruleChips();
        } else if (tag <= 9)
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
        int i = sender && ONE(BOOL, sender, "respondsToSelector:", SEL, sel_registerName("tag"))
                    ? (int)MSG(long, sender, "tag")
                    : selectedRule();
        if (i >= 0 && i < cfg.ruleCount)
            editRule(sel == sel_registerName("duplicateRule:") ? cfg.ruleCount : i, cfg.rules[i], "");
    }
}
static id ruleTableMenuForEvent(id self, SEL cmd, id event) {
    (void)cmd;
    if (rulesUI.page != RulesList)
        return NULL;
    CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
        self, sel_registerName("convertPoint:fromView:"), MSG(CGPoint, event, "locationInWindow"), NULL);
    long row = ONE(long, self, "rowAtPoint:", CGPoint, pt);
    if (row < 0 || row >= rulesUI.rows)
        return NULL;
    selectRuleRow(row);
    showRuleContextMenu(rulesUI.visibleRules[row], pt, self);
    return NULL;
}
static bool handleRuleKey(unsigned short code, unsigned long mods) {
    bool cmd = mods & (1UL << 20), shift = mods & (1UL << 17);
    bool enter = code == kVK_Return || code == kVK_ANSI_KeypadEnter;
    if (code == kVK_Escape) {
        ruleBack();
        return true;
    }
    if (rulesUI.page == RulesTest)
        return false;
    if (rulesUI.deleting >= 0 && enter) {
        changeRules(NULL, sel_registerName("deleteRule:"), NULL);
        return true;
    }
    if (rulesUI.page == RulesEditor) {
        if (enter || (cmd && code == kVK_ANSI_S)) {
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
        long row = MSG(long, rulesUI.table, "selectedRow");
        if (rulesUI.page == RulesPicker && !rulesUI.directory && row < 0) {
            if (up)
                selectRuleRow(rulesUI.rows - 1);
        } else if (rulesUI.page == RulesPicker && !rulesUI.directory && !up && row + 1 == rulesUI.rows)
            ONE(void, rulesUI.table, "deselectAll:", id, NULL);
        else
            selectRuleRow(row + (up ? -1 : 1));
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
    Class row = objc_allocateClassPair(CLS("NSTableRowView"), "OrbitRuleRow", 0);
    class_addMethod(row, sel_registerName("drawSelectionInRect:"), (IMP)ruleHighlight,
                    "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(row, sel_registerName("isEmphasized"), (IMP)ruleRowEmphasized, "c@:");
    objc_registerClassPair(row);
    Class tbl = objc_allocateClassPair(CLS("NSTableView"), "OrbitRuleTable", 0);
    class_addMethod(tbl, sel_registerName("menuForEvent:"), (IMP)ruleTableMenuForEvent, "@@:@");
    objc_registerClassPair(tbl);
    OrbitPanel p = rulesUI.panel =
        makeOrbitPanel(CLS("NSView"), rulesTarget(), sel_registerName("closeRules:"), "Search rules…", "");
    styleOrbitSearch(p);
    rulesUI.apps = GET(CLS("NSMutableOrderedSet"), "new");
    rulesUI.ruledPaths = GET(CLS("NSMutableSet"), "new");
    rulesUI.matches = GET(CLS("NSMutableArray"), "new");
    rulesUI.testRows = GET(CLS("NSMutableArray"), "new");
    ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(
        GET(CLS("NSNotificationCenter"), "defaultCenter"), sel_registerName("addObserver:selector:name:object:"),
        rulesTarget(), sel_registerName("closeRules:"), NSWindowDidResignKeyNotification, p.panel);
    ONE(void, p.panel, "setTitle:", id, STR("Application Rules"));
    rulesUI.plusBtn = ruleSymbol(p.fxView, CGRectZero, "plus", "New Rule (⌘N)", "addRule:");
    rulesUI.back = ruleSymbol(p.fxView, CGRectZero, "chevron.left", "Back (Esc)", "ruleBack:");
    rulesUI.headerTitle = panelLabel(p.fxView, STR(""), CGRectZero, uiInkColor(.92), 13.5);
    ONE(void, rulesUI.headerTitle, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, .15));
    rulesUI.moreBtn = ruleSymbol(p.fxView, CGRectZero, "ellipsis", "More actions", "ruleMoreMenu:");
    CGRect body = CGRectMake(0, 0, RulesW, RulesEditorBody);
    id v = rulesUI.list = ruleView("NSView", p.listView, body);
    rulesUI.editor = ruleView("NSView", p.listView, body);
    makeRuleEditor();
    rulesUI.message = panelLabel(v, STR(""), CGRectMake(20, 0, RulesW - 40, 88), uiInkColor(.66), 12.);
    ONE(void, rulesUI.message, "setMaximumNumberOfLines:", long, 6);
    rulesUI.reveal = ruleSymbol(v, CGRectZero, "folder", "Show in Finder", "revealRules:");
    rulesUI.browse = ruleButton(v, CGRectMake(16, 4, RulesW - 32, 30), "    Browse…", "browseRules:");
    ONE(void, rulesUI.browse, "setAlignment:", long, 0);
    ONE(void, rulesUI.browse, "setImage:", id, clipSymbol("folder", "Browse", 15., 0.));
    ONE(void, rulesUI.browse, "setImagePosition:", long, 2);
    ONE(void, rulesUI.browse, "setImageHugsTitle:", BOOL, YES);
    id scroll = rulesUI.scroll = ruleView("NSScrollView", v, CGRectMake(0, 0, RulesW, 160));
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
        ONE(id, GET(tbl, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, RulesW, 160));
    ONE(void, table, "setFocusRingType:", long, 1);
    ONE(void, table, "setIntercellSpacing:", CGSize, CGSizeZero);
    ruleAction(table, "ruleClick:");
    ONE(void, table, "setStyle:", long, 1);
    ONE(void, table, "setHeaderView:", id, NULL);
    ONE(void, table, "setRowHeight:", double, RulesRowH);
    ONE(void, table, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, table, "setAllowsColumnReordering:", BOOL, NO);
    id column = ONE(id, GET(CLS("NSTableColumn"), "alloc"), "initWithIdentifier:", id, STR("rule"));
    ONE(void, column, "setWidth:", double, RulesW);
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
    rulesUI.save = ruleButton(p.fxView, CGRectZero, "Save Rule ⌘S", "saveRule:");
    ONE(void, rulesUI.save, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        12., .15));
    ONE(void, rulesUI.save, "setContentTintColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, rulesUI.save, "setAccessibilityLabel:", id, STR("Save Rule"));
    layoutRulesPanel();
}
static void openRulesForApp(bool focused, id front) {
    if (managementDisabled || quitting || sessionLocked || captureRunning())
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
    id active = front ? front : GET(rulesWorkspace(), "frontmostApplication");
    id activePath = active && MSG(pid_t, active, "processIdentifier") != getpid()
                        ? GET(GET(active, "bundleURL"), "path")
                        : NULL;
    MSG(void, activePath, "retain");
    MSG(void, rulesUI.frontPath, "release");
    rulesUI.frontPath = activePath;
    switcherClosePanel(false);
    clipClosePanel(false);
    pmClosePanel(false);
    clearKeysFrom(0);
    rulesUI.visible = true;
    rulesUI.replacing = false;
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    double h = RulesHeaderH + RulesEditorBody + RulesFootH;
    ONE(void, p.panel, "setFrameOrigin:", CGPoint,
        CGPointMake(round(CGRectGetMidX(vis) - RulesW * .5), round(CGRectGetMidY(vis) - h * .5 + vis.size.height * .06)));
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
        {"ruleMoreMenu:", (IMP)ruleCommand, "v@:@"},
        {"testRule:", (IMP)ruleCommand, "v@:@"},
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
        {"toggleSelectedRule:", (IMP)changeRules, "v@:@"},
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
