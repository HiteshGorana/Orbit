#pragma once

enum {
    SavedClose = 1,
    SavedNew,
    SavedMore,
    SavedSave,
    SavedRecord,
    SavedApply,
    SavedPreview,
    SavedEdit,
    SavedDuplicate,
    SavedDelete,
    SavedUndo,
    SavedRefresh,
    SavedCustom,
    SavedClearKey,
    SavedCreate,
    SavedBlank,
    SavedAdd,
    SavedRemove,
    SavedAnother,
    SavedTitle,
    SavedImport,
    SavedExport,
    SavedExpand,
    SavedTrigger,
    SavedOption = 50,
    SavedPosition = 100,
    SavedDisplay = 200,
    SavedInclude = 1000
};
static struct {
    OrbitPanel chrome;
    id target, scroll, monitor, outside, draft, indices, primary, secondary, extra;
    long selected, editing;
    bool recording, preview, expanded;
    double top;
} library;
static void showLibrary(id draft, long editing);
static void libraryAction(long tag);
static void refreshLibrary(void);
static bool recordingLayoutKey(void) {
    if (!library.recording)
        return false;
    ONE(void, library.secondary, "setTitle:", id, STR("Unavailable · Retry"));
    return true;
}
static void closeLibrary(void) {
    if (!library.chrome.panel)
        return;
    if (library.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, library.monitor);
    if (library.outside)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, library.outside);
    ONE(void, library.chrome.searchField, "setDelegate:", id, NULL);
    ONE(void, library.chrome.panel, "orderOut:", id, NULL);
    MSG(void, library.chrome.panel, "autorelease");
    MSG(void, library.target, "autorelease");
    MSG(void, library.draft, "release");
    MSG(void, library.indices, "release");
    memset(&library, 0, sizeof library);
}
static void forgetLayoutSession(void) {
    ++applyGeneration;
    closeLibrary();
    MSG(void, undoRows, "release");
    undoRows = NULL;
    MSG(void, hiddenByLayout, "release");
    hiddenByLayout = NULL;
    MSG(void, launchingBundles, "release");
    launchingBundles = NULL;
}
static long libraryIndex(void) {
    id index = at(library.indices, library.selected);
    return index ? MSG(long, index, "longValue") : -1;
}
static id librarySelection(void) {
    return library.draft ? at(field(library.draft, "windows"), library.selected) : at(layoutLibrary(), libraryIndex());
}
static void storeLibrary(id layouts) {
    ++applyGeneration;
    put(preferences, "SavedLayoutsV1", layouts);
    bindSavedKeys();
}
static id shortcutString(id layout) {
    unsigned mods = (unsigned)integerField(layout, "mods");
    const char *key = bindingKeyName((unsigned)integerField(layout, "key"));
    if (!mods || !key)
        return STR("");
    char text[96];
    snprintf(text, sizeof text, "%s%s%s%s%s", mods & controlKey ? "⌃" : "", mods & optionKey ? "⌥" : "",
             mods & shiftKey ? "⇧" : "", mods & cmdKey ? "⌘" : "", key);
    return GET(STR(text), "uppercaseString");
}
static const struct {
    ManualAction action;
    const char *name;
} layoutPositions[] = {{ManualLeft, "Left Half"},         {ManualRight, "Right Half"},
                       {ManualTop, "Top Half"},           {ManualBottom, "Bottom Half"},
                       {ManualTopLeft, "Top Left"},       {ManualTopRight, "Top Right"},
                       {ManualBottomLeft, "Bottom Left"}, {ManualBottomRight, "Bottom Right"},
                       {ManualLeftThird, "Left Third"},   {ManualMiddleThird, "Middle Third"},
                       {ManualRightThird, "Right Third"}, {ManualMaximize, "Maximize"},
                       {ManualCenter, "Center"}};
enum { PositionCount = sizeof layoutPositions / sizeof *layoutPositions };
static CGRect positionRatio(int i) {
    CGRect area = CGRectMake(0, 0, 1200, 1200);
    return relativeFrame(manualTarget(layoutPositions[i].action, CGRectMake(0, 0, 800, 800), area), area);
}
static id positionName(id row) {
    if (integerField(row, "excluded"))
        return STR("Excluded");
    CGRect r = layoutRect(row);
    for (int i = 0; i < PositionCount; i++) {
        CGRect p = positionRatio(i);
        if (fabs(p.origin.x - r.origin.x) < .02 && fabs(p.origin.y - r.origin.y) < .02 &&
            fabs(p.size.width - r.size.width) < .03 && fabs(p.size.height - r.size.height) < .03)
            return STR(layoutPositions[i].name);
    }
    if (fabs(r.size.height - .5) < .04 && r.size.width < .8 && (r.origin.x < .03 || CGRectGetMaxX(r) > .97)) {
        bool left = r.origin.x < .03;
        if (r.origin.y < .03)
            return STR(left ? "Top Left" : "Top Right");
        if (CGRectGetMaxY(r) > .97)
            return STR(left ? "Bottom Left" : "Bottom Right");
    }
    char name[64];
    if (r.size.height > .95 && (r.origin.x < .03 || CGRectGetMaxX(r) > .97))
        snprintf(name, sizeof name, "%s %.0f%%", r.origin.x < .03 ? "Left" : "Right", r.size.width * 100);
    else
        snprintf(name, sizeof name, "%.0f%% × %.0f%%", r.size.width * 100, r.size.height * 100);
    return STR(name);
}
static id diagram(id rows, CGSize size, bool preview) {
    id img = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), size, NO, ^BOOL(CGRect bounds) {
          id displays = GET(CLS("NSMutableOrderedSet"), "orderedSet");
          for (long i = 0; i < countOf(rows); i++) {
              id row = at(rows, i);
              if (!integerField(row, "excluded"))
                  ONE(void, displays, "addObject:", id, field(row, "display"));
          }
          double width = bounds.size.width / fmax(1, countOf(displays));
          for (long i = 0; i < countOf(rows); i++) {
              id row = at(rows, i);
              if (integerField(row, "excluded"))
                  continue;
              CGRect r = layoutRect(row);
              long screen = ONE(long, displays, "indexOfObject:", id, field(row, "display"));
              CGRect box = CGRectMake(screen * width + 1, 1, width - 2, bounds.size.height - 2);
              r.origin.y = 1 - CGRectGetMaxY(r);
              CGRect outline = restoredFrame(r, box);
              id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                  (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), outline, 1.5,
                  1.5);
              MSG(void, uiInkColor(.88), "setStroke");
              ONE(void, path, "setLineWidth:", double, 1.);
              MSG(void, path, "stroke");
              if (preview && outline.size.width > 30 && outline.size.height > 18) {
                  id attrs = clipAttrsRetained(12, 0, uiInkColor(.9), false);
                  clipDrawText(MSG(const char *, field(row, "name"), "UTF8String"), CGRectInset(outline, 6, 5), attrs,
                               false);
                  MSG(void, attrs, "release");
              }
          }
          return YES;
        });
    // Non-ARC blocks do not retain ObjC objects; tie rows to the image lifetime.
    objc_setAssociatedObject(img, &library, rows, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return img;
}
static id libraryButton(id parent, const char *title, long tag, CGRect box) {
    id button = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithTitle:target:action:"), STR(title), library.target,
        sel_registerName("libraryClick:"));
    ONE(void, button, "setTag:", long, tag);
    ONE(void, button, "setFrame:", CGRect, box);
    ONE(void, button, "setBordered:", BOOL, tag == SavedSave);
    ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
    ONE(void, parent, "addSubview:", id, button);
    return button;
}
static void librarySymbol(id button, const char *symbol, const char *label) {
    ONE(void, button, "setImage:", id, clipSymbol(symbol, label, 12, .25));
    ONE(void, button, "setImagePosition:", long, 1);
    ONE(void, button, "setToolTip:", id, STR(label));
    ONE(void, button, "setAccessibilityLabel:", id, STR(label));
}
static void libraryImage(id parent, id image, CGRect box) {
    id view = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, image);
    ONE(void, view, "setImageScaling:", long, 3);
    ONE(void, view, "setFrame:", CGRect, box);
    ONE(void, parent, "addSubview:", id, view);
}
static const char *triggerNames[LayoutTriggerCount] = {"Manual",          "Display connected", "Display disconnected",
                                                       "Wake from sleep", "Application opens", "Orbit launches"};
static const struct {
    const char *key, *label;
} layoutOptions[] = {{"launch", "Launch missing applications"},
                     {"restore", "Restore minimized windows"},
                     {"raise", "Bring matching windows to front"},
                     {"hide", "Hide unrelated applications"},
                     {"all", "Apply to all matching windows"},
                     {"titles", "Match specific window titles"},
                     {"currentScreen", "Remember displays and scale to fit"}};
enum { OptionCount = sizeof layoutOptions / sizeof *layoutOptions };
static bool layoutSearch(id layout, id query) {
    if (!MSG(long, query, "length") ||
        ONE(BOOL, field(layout, "name"), "localizedCaseInsensitiveContainsString:", id, query))
        return true;
    id rows = field(layout, "windows");
    for (long i = 0; i < countOf(rows); i++)
        if (!integerField(at(rows, i), "excluded") &&
            ONE(BOOL, field(at(rows, i), "name"), "localizedCaseInsensitiveContainsString:", id, query))
            return true;
    return false;
}
static void editorControls(id view, double width, double base) {
    id draft = library.draft;
    id add = libraryButton(view, "＋  Add App", SavedAdd, CGRectMake(12, base - 30, 92, 28));
    ONE(void, add, "setContentTintColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    uiDivider(view, CGRectMake(16, base - 35, width - 32, 1));
    panelLabel(view, STR("Shortcut"), CGRectMake(18, base - 65, 105, 20), uiInkColor(.95), 13);
    library.secondary = libraryButton(view, "", SavedRecord, CGRectMake(width - 183, base - 67, 166, 26));
    ONE(void, library.secondary, "setBordered:", BOOL, YES);
    panelLabel(view, STR("Apply when"), CGRectMake(18, base - 97, 110, 20), uiInkColor(.95), 13);
    id popup = ((id (*)(id, SEL, CGRect, BOOL))objc_msgSend)(GET(CLS("NSPopUpButton"), "alloc"),
                                                             sel_registerName("initWithFrame:pullsDown:"),
                                                             CGRectMake(width - 186, base - 99, 172, 26), NO);
    for (int i = 0; i < LayoutTriggerCount; i++)
        ONE(void, popup, "addItemWithTitle:", id, STR(triggerNames[i]));
    ONE(void, popup, "selectItemAtIndex:", long, integerField(draft, "trigger"));
    ONE(void, popup, "setTarget:", id, library.target);
    ONE(void, popup, "setAction:", SEL, sel_registerName("libraryClick:"));
    ONE(void, popup, "setTag:", long, SavedTrigger);
    ONE(void, popup, "setAccessibilityLabel:", id, STR("Apply when"));
    ONE(void, view, "addSubview:", id, popup);
    MSG(void, popup, "release");
    uiDivider(view, CGRectMake(16, base - 106, width - 32, 1));
    id more = libraryButton(view, library.expanded ? "⌄   More Options" : "›   More Options", SavedExpand,
                            CGRectMake(18, base - 138, 152, 28));
    ONE(void, more, "setAlignment:", long, 0);
    if (!library.expanded)
        return;
    for (int i = 0; i < OptionCount; i++) {
        double y = base - 166 - 29 * i;
        const char *key = layoutOptions[i].key;
        bool on = i == 2 ? layoutRaises(draft) : integerField(draft, key);
        panelLabel(view, STR(layoutOptions[i].label), CGRectMake(18, y, 265, 20), uiInkColor(.95), 13);
        id toggle = GET(CLS("NSSwitch"), "new");
        ONE(void, toggle, "setControlSize:", long, 1);
        ONE(void, toggle, "setFrame:", CGRect, CGRectMake(width - 56, y, 38, 22));
        ONE(void, toggle, "setState:", long, i == OptionCount - 1 ? !on : on);
        ONE(void, toggle, "setTag:", long, SavedOption + i);
        ONE(void, toggle, "setTarget:", id, library.target);
        ONE(void, toggle, "setAction:", SEL, sel_registerName("libraryClick:"));
        ONE(void, toggle, "setAccessibilityLabel:", id, STR(layoutOptions[i].label));
        ONE(void, view, "addSubview:", id, toggle);
        MSG(void, toggle, "release");
    }
}
static void refreshLibrary(void) {
    OrbitPanel p = library.chrome;
    bool edit = library.draft != NULL;
    id rows = edit ? field(library.draft, "windows") : layoutLibrary();
    id query = GET(p.searchField, "stringValue");
    MSG(void, library.indices, "removeAllObjects");
    for (long i = 0; i < countOf(rows); i++)
        if (edit || layoutSearch(at(rows, i), query))
            ONE(void, library.indices, "addObject:", id, num(i));
    long count = countOf(library.indices);
    if (library.selected >= count)
        library.selected = count - 1;
    if (library.selected < 0)
        library.selected = 0;
    if (!count)
        library.preview = false;
    double width = 350, rowH = edit ? 32 : 40;
    double full = library.preview ? 202 : fmax(count, 1) * rowH + 8;
    double base = edit ? 142 + (library.expanded ? OptionCount * 29 : 0) : 0;
    full += base;
    double listH = fmin(full, 8 * rowH + 8 + base), foot = edit ? 42 : 34, h = SwHeaderH + listH + foot;
    CGRect area = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    listH = fmin(listH, area.size.height - SwHeaderH - foot - 16);
    h = SwHeaderH + listH + foot;
    if (!library.top)
        library.top = fmin(CGRectGetMaxY(area) - 8, round(CGRectGetMidY(area) + area.size.height * .06 + h / 2));
    CGRect box = CGRectMake(round(CGRectGetMidX(area) - width / 2), fmax(area.origin.y + 8, library.top - h), width, h);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(p.panel, sel_registerName("setFrame:display:"), box, NO);
    layoutOrbitWidth(p, h - SwHeaderH - SwFootH, width);
    ONE(void, p.footSep, "setFrame:", CGRect, CGRectMake(12, foot, width - 24, 1));
    ONE(void, p.headerSep, "setFrame:", CGRect, CGRectMake(12, h - SwHeaderH, width - 24, 1));
    ONE(void, p.searchField, "setFrame:", CGRect, CGRectMake(48, h - 32, width - (edit ? 86 : 116), 22));
    ONE(void, library.scroll, "setFrame:", CGRect, CGRectMake(0, foot, width, listH));
    ONE(void, p.listView, "setFrame:", CGRect, CGRectMake(0, 0, width, full));
    ONE(void, p.listView, "setSubviews:", id, GET(CLS("NSArray"), "array"));
    if (edit) {
        editorControls(p.listView, width, base);
        ONE(void, library.primary, "setEnabled:", BOOL, MSG(long, query, "length") && count && !library.recording);
        id label = library.recording                     ? STR("Press shortcut…")
                   : integerField(library.draft, "mods") ? shortcutString(library.draft)
                                                         : STR("Record Shortcut");
        ONE(void, library.secondary, "setTitle:", id, label);
    } else {
        ONE(void, library.extra, "setFrame:", CGRect, CGRectMake(width - 62, h - 32, 22, 22));
        ONE(void, library.primary, "setEnabled:", BOOL, count > 0);
        ONE(void, library.secondary, "setEnabled:", BOOL, count > 0);
        ONE(void, library.secondary, "setTitle:", id, library.preview ? STR("Space  Back") : STR("Space  Preview"));
    }
    if (!count)
        panelLabel(p.listView,
                   STR(edit                         ? "No available windows"
                       : MSG(long, query, "length") ? "No matching layouts"
                                                    : "No saved layouts"),
                   CGRectMake(16, base + 11, width - 32, 20), uiInkColor(.65), 13);
    if (library.preview) {
        libraryImage(p.listView, diagram(field(librarySelection(), "windows"), CGSizeMake(width - 32, 182), true),
                     CGRectMake(16, 10, width - 32, 182));
    } else
        for (long i = 0; i < count; i++) {
            long idx = MSG(long, at(library.indices, i), "longValue");
            id row = at(rows, idx);
            double y = full - 4 - (i + 1) * rowH;
            bool selected = i == library.selected;
            CGRect frame = CGRectMake(8, y + 2, width - 16, rowH - 4);
            id bg = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, frame);
            ONE(void, p.listView, "addSubview:", id, bg);
            MSG(void, bg, "release");
            if (selected && !edit) {
                ONE(void, bg, "setWantsLayer:", BOOL, YES);
                ONE(void, GET(bg, "layer"), "setCornerRadius:", double, 7.);
                ONE(void, GET(bg, "layer"), "setBackgroundColor:", CGColorRef,
                    MSG(CGColorRef, orbitPanelBlue(.26), "CGColor"));
            }
            id name = field(row, "name");
            if (edit) {
                id url = layoutAppURL(field(row, "bundle"));
                id icon =
                    url ? ONE(id, GET(CLS("NSWorkspace"), "sharedWorkspace"), "iconForFile:", id, GET(url, "path"))
                        : NULL;
                if (icon)
                    libraryImage(bg, icon, CGRectMake(11, 3, 22, 22));
            } else
                libraryImage(bg, diagram(field(row, "windows"), CGSizeMake(48, 26), false), CGRectMake(10, 5, 48, 26));
            double x = edit ? 52 : 78;
            panelLabel(bg, name, CGRectMake(x, (rowH - 24) / 2, width - x - (edit ? 140 : 110), 20), uiInkColor(.95),
                       14);
            id label = panelLabel(bg, edit ? positionName(row) : shortcutString(row),
                                  CGRectMake(width - (edit ? 151 : 118), (rowH - 24) / 2, edit ? 121 : 88, 20),
                                  uiInkColor(edit ? .7 : .88), 13);
            ONE(void, label, "setAlignment:", long, 2);
            if (edit)
                panelLabel(bg, STR("›"), CGRectMake(width - 30, 5, 12, 20), uiInkColor(.7), 14);
            id hit = libraryButton(p.listView, "", -i - 1, frame);
            ONE(void, hit, "setTransparent:", BOOL, YES);
            ONE(void, hit, "setAccessibilityLabel:", id,
                ONE(id, name, "stringByAppendingString:", id,
                    ONE(id, STR(" "), "stringByAppendingString:", id, GET(label, "stringValue"))));
            ONE(void, hit, "setAccessibilitySelected:", BOOL, selected);
            if (field(row, "title"))
                ONE(void, hit, "setToolTip:", id, field(row, "title"));
        }
    if (!edit || !library.expanded)
        ONE(BOOL, p.listView, "scrollRectToVisible:", CGRect,
            CGRectMake(0, library.preview ? 0 : full - 4 - (library.selected + 1) * rowH, width, rowH));
    else
        ONE(BOOL, p.listView, "scrollRectToVisible:", CGRect, CGRectMake(0, 0, width, base));
    refreshOrbitPanel(p);
}
static id libraryOption(id menu, const char *name, long tag, bool checked) {
    id entry = menuEntry(menu, library.target, name, "libraryClick:");
    ONE(void, entry, "setTag:", long, tag);
    ONE(void, entry, "setState:", long, checked);
    return entry;
}
static id librarySubmenu(id menu, const char *title) {
    id sub = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    ONE(void, menuEntry(menu, NULL, title, NULL), "setSubmenu:", id, sub);
    return sub;
}
static id libraryMenu(long action) {
    id menu = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    id row = librarySelection();
    if (action == SavedCreate) {
        libraryOption(menu, "Capture Current Desktop", SavedNew, false);
        libraryOption(menu, "Create Custom Layout…", SavedBlank, false);
    } else if (action == SavedPosition) {
        for (int i = 0; i < PositionCount; i++) {
            id item = libraryOption(menu, layoutPositions[i].name, SavedPosition + i,
                                    ONE(BOOL, positionName(row), "isEqual:", id, STR(layoutPositions[i].name)));
            id sample = mutableLayoutCopy(row);
            put(sample, "excluded", NULL);
            setLayoutRect(sample, positionRatio(i));
            ONE(void, item, "setImage:", id,
                diagram(ONE(id, CLS("NSArray"), "arrayWithObject:", id, sample), CGSizeMake(30, 18), false));
        }
        libraryOption(menu, "Custom Dimensions and Position…", SavedCustom, false);
        id displays = librarySubmenu(menu, "Target Display"), list = GET(CLS("NSScreen"), "screens");
        for (int j = 0; j < countOf(list) && j < SPACES; j++)
            libraryOption(displays, MSG(const char *, GET(at(list, j), "localizedName"), "UTF8String"),
                          SavedDisplay + j, ONE(BOOL, field(row, "display"), "isEqual:", id, screenIdentifier(j)));
        libraryOption(menu, "Window Title…", SavedTitle, false);
        libraryOption(menu, "Include Window", SavedInclude + library.selected, !integerField(row, "excluded"));
        libraryOption(menu, "Add Another Window", SavedAnother, false);
        libraryOption(menu, "Remove Window", SavedRemove, false);
    } else if (library.draft) {
        libraryOption(menu, "Remove Shortcut", SavedClearKey, false);
    } else {
        if (row) {
            libraryOption(menu, "Rename…", SavedEdit, false);
            libraryOption(menu, "Duplicate", SavedDuplicate, false);
            libraryOption(menu, "Export…", SavedExport, false);
            libraryOption(menu, "Delete", SavedDelete, false);
        }
        libraryOption(menu, "Import…", SavedImport, false);
        ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
        ONE(void, libraryOption(menu, "Undo Last Layout", SavedUndo, false), "setEnabled:", BOOL, undoRows != NULL);
    }
    return menu;
}
static void libraryPopup(long action) {
    id menu = libraryMenu(action);
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(menu,
                                                       sel_registerName("popUpMenuPositioningItem:atLocation:inView:"),
                                                       NULL, MSG(CGPoint, CLS("NSEvent"), "mouseLocation"), NULL);
}
static void customPosition(id row) {
    id alert = GET(GET(CLS("NSAlert"), "new"), "autorelease");
    ONE(void, alert, "setMessageText:", id, STR("Custom Dimensions and Position"));
    ONE(void, alert, "setInformativeText:", id,
        STR("Enter percentages of the usable display, measured from the top left."));
    id view =
        GET(ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 296, 52)), "autorelease");
    CGRect r = layoutRect(row);
    double vals[] = {r.origin.x, r.origin.y, r.size.width, r.size.height};
    const char *names[] = {"X", "Y", "Width", "Height"};
    id inputs[4];
    for (int i = 0; i < 4; i++) {
        panelLabel(view, STR(names[i]), CGRectMake(i * 74, 29, 68, 18), uiInkColor(.8), 12);
        inputs[i] = ONE(id, CLS("NSTextField"), "textFieldWithString:", id, STR(""));
        ONE(void, inputs[i], "setDoubleValue:", double, round(vals[i] * 10000) / 100);
        ONE(void, inputs[i], "setFrame:", CGRect, CGRectMake(i * 74, 2, 68, 24));
        ONE(void, view, "addSubview:", id, inputs[i]);
    }
    ONE(void, alert, "setAccessoryView:", id, view);
    ONE(void, alert, "addButtonWithTitle:", id, STR("Done"));
    ONE(void, alert, "addButtonWithTitle:", id, STR("Cancel"));
    ONE(void, GET(alert, "window"), "setLevel:", long, MSG(long, library.chrome.panel, "level") + 1);
    if (MSG(long, alert, "runModal") != 1000 || !library.draft)
        return;
    for (int i = 0; i < 4; i++)
        vals[i] = MSG(double, inputs[i], "doubleValue") / 100;
    if (vals[0] >= 0 && vals[1] >= 0 && vals[2] > 0 && vals[3] > 0 && vals[0] + vals[2] <= 1.00001 &&
        vals[1] + vals[3] <= 1.00001)
        setLayoutRect(row, CGRectMake(vals[0], vals[1], vals[2], vals[3]));
    else
        MSG(void, CLS("NSSound"), "beep");
}
static id chooseLayoutFile(bool save, bool application) {
    id panel = save ? GET(CLS("NSSavePanel"), "savePanel") : GET(CLS("NSOpenPanel"), "openPanel");
    ONE(void, panel, "setAllowedFileTypes:", id,
        ONE(id, CLS("NSArray"), "arrayWithObject:", id, STR(application ? "app" : "plist")));
    if (application)
        ONE(void, panel, "setDirectoryURL:", id, ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR("/Applications")));
    if (save)
        ONE(void, panel, "setNameFieldStringValue:", id, STR("Layout.plist"));
    ONE(void, panel, "setLevel:", long, MSG(long, library.chrome.panel, "level") + 1);
    return MSG(long, panel, "runModal") == 1 && library.chrome.panel ? GET(panel, "URL") : NULL;
}
static bool layoutString(id value) {
    return ONE(BOOL, value, "isKindOfClass:", Class, CLS("NSString")) && MSG(long, value, "length") > 0;
}
// Accept only known property-list fields. Never import event subscriptions or hotkeys.
static id importLayout(id source) {
    if (!ONE(BOOL, source, "isKindOfClass:", Class, CLS("NSDictionary")) || !layoutString(field(source, "name")))
        return NULL;
    id windows = field(source, "windows");
    if (!ONE(BOOL, windows, "isKindOfClass:", Class, CLS("NSArray")) || !countOf(windows) || countOf(windows) > WINDOWS)
        return NULL;
    id draft = GET(CLS("NSMutableDictionary"), "dictionary"), rows = GET(CLS("NSMutableArray"), "array");
    put(draft, "name", field(source, "name"));
    put(draft, "windows", rows);
    for (int i = 0; i < OptionCount; i++) {
        const char *key = layoutOptions[i].key;
        if (ONE(BOOL, field(source, key), "isKindOfClass:", Class, CLS("NSNumber")))
            put(draft, key, num(integerField(source, key) != 0));
    }
    for (long i = 0; i < countOf(windows); i++) {
        id win = at(windows, i);
        if (!ONE(BOOL, win, "isKindOfClass:", Class, CLS("NSDictionary")) || !layoutString(field(win, "bundle")) ||
            !layoutString(field(win, "name")) ||
            !ONE(BOOL, field(win, "rect"), "isKindOfClass:", Class, CLS("NSDictionary")))
            return NULL;
        CGRect r = layoutRect(win);
        if (!isfinite(r.origin.x) || !isfinite(r.origin.y) || !isfinite(r.size.width) || !isfinite(r.size.height) ||
            r.size.width <= 0 || r.size.height <= 0)
            return NULL;
        id row = GET(CLS("NSMutableDictionary"), "dictionary");
        put(row, "name", field(win, "name"));
        put(row, "bundle", field(win, "bundle"));
        put(row, "display", layoutString(field(win, "display")) ? field(win, "display") : screenIdentifier(0));
        if (layoutString(field(win, "title")))
            put(row, "title", field(win, "title"));
        if (ONE(BOOL, field(win, "excluded"), "isKindOfClass:", Class, CLS("NSNumber")))
            put(row, "excluded", num(integerField(win, "excluded") != 0));
        setLayoutRect(row, r);
        ONE(void, rows, "addObject:", id, row);
    }
    return draft;
}
static void addLayoutApp(id bundle, id name) {
    if (!bundle || !name || !library.draft)
        return;
    id rows = field(library.draft, "windows"), row = GET(CLS("NSMutableDictionary"), "dictionary");
    put(row, "bundle", bundle);
    put(row, "name", name);
    put(row, "display", screenIdentifier(0));
    setLayoutRect(row, positionRatio(0));
    library.selected = countOf(rows);
    ONE(void, rows, "addObject:", id, row);
}
static void editLayoutTitle(id row) {
    id alert = GET(GET(CLS("NSAlert"), "new"), "autorelease");
    ONE(void, alert, "setMessageText:", id, STR("Match window title"));
    ONE(void, alert, "setInformativeText:", id, STR("Enter an exact title or leave blank to match any window."));
    id input =
        ONE(id, CLS("NSTextField"), "textFieldWithString:", id, field(row, "title") ? field(row, "title") : STR(""));
    ONE(void, input, "setFrame:", CGRect, CGRectMake(0, 0, 300, 24));
    ONE(void, alert, "setAccessoryView:", id, input);
    ONE(void, alert, "addButtonWithTitle:", id, STR("Done"));
    ONE(void, alert, "addButtonWithTitle:", id, STR("Cancel"));
    ONE(void, GET(alert, "window"), "setLevel:", long, MSG(long, library.chrome.panel, "level") + 1);
    if (MSG(long, alert, "runModal") == 1000 && library.draft) {
        put(row, "title", GET(input, "stringValue"));
        if (MSG(long, field(row, "title"), "length"))
            put(library.draft, "titles", num(1));
    }
}
static void libraryAction(long tag) {
    if (!layoutsActive())
        return;
    id draft = library.draft, row = librarySelection();
    if (tag == SavedClose) {
        closeLibrary();
        return;
    }
    if (tag == SavedCreate || tag == SavedMore) {
        libraryPopup(tag);
        return;
    } else if (tag == SavedBlank) {
        draft = GET(CLS("NSMutableDictionary"), "dictionary");
        put(draft, "windows", GET(CLS("NSMutableArray"), "array"));
        showLibrary(draft, -1);
        return;
    } else if (tag == SavedImport || tag == SavedExport) {
        id url = chooseLayoutFile(tag == SavedExport, false);
        if (!url)
            return;
        if (tag == SavedImport) {
            id imported = importLayout(ONE(id, CLS("NSDictionary"), "dictionaryWithContentsOfURL:", id, url));
            if (imported)
                showLibrary(imported, -1);
            else
                MSG(void, CLS("NSSound"), "beep");
        } else if (!((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(row, sel_registerName("writeToURL:atomically:"), url,
                                                                YES))
            MSG(void, CLS("NSSound"), "beep");
        return;
    } else if (tag == SavedAdd) {
        id url = chooseLayoutFile(false, true);
        if (!url)
            return;
        id bundle = ONE(id, CLS("NSBundle"), "bundleWithURL:", id, url);
        addLayoutApp(GET(bundle, "bundleIdentifier"),
                     GET(GET(url, "lastPathComponent"), "stringByDeletingPathExtension"));
    } else if (tag == SavedExpand) {
        library.expanded = !library.expanded;
    } else if (tag >= SavedOption && tag < SavedOption + OptionCount) {
        const char *key = layoutOptions[tag - SavedOption].key;
        put(draft, key, num(!(tag == SavedOption + 2 ? layoutRaises(draft) : integerField(draft, key))));
        return;
    } else if (tag == SavedNew || tag == SavedRefresh) {
        if (!AXIsProcessTrusted()) {
            snappingPermissionError();
            return;
        }
        CGRect areas[SPACES];
        int total = screens(areas);
        id rows = captureLayoutRows(NULL, NULL, areas, total);
        if (tag == SavedRefresh) {
            if (!countOf(rows)) {
                MSG(void, CLS("NSSound"), "beep");
                return;
            }
            id old = field(draft, "windows");
            for (long i = 0; i < countOf(rows); i++) {
                id win = at(rows, i);
                for (long j = 0; j < countOf(old); j++) {
                    id prior = at(old, j);
                    if (integerField(win, "pid") == integerField(prior, "pid") &&
                        integerField(win, "window") == integerField(prior, "window")) {
                        put(win, "excluded", field(prior, "excluded"));
                        if (integerField(draft, "titles") && field(prior, "title"))
                            put(win, "title", field(prior, "title"));
                        break;
                    }
                }
            }
        }
        if (!draft) {
            draft = GET(CLS("NSMutableDictionary"), "dictionary");
            put(draft, "raise", num(1));
        }
        put(draft, "windows", rows);
        if (tag == SavedNew) {
            showLibrary(draft, -1);
            return;
        }
    } else if (tag == SavedUndo && undoRows) {
        closeLibrary();
        ++applyGeneration;
        restoreLayoutRows(NULL, undoRows, false, true);
        return;
    } else if (tag == SavedRecord)
        library.recording = !library.recording;
    else if (tag == SavedClearKey) {
        library.recording = false;
        put(draft, "mods", NULL);
        put(draft, "key", NULL);
    } else if (tag >= SavedInclude) {
        id win = at(field(draft, "windows"), tag - SavedInclude);
        put(win, "excluded", num(!integerField(win, "excluded")));
    } else if (!row)
        return;
    else if (tag == SavedRemove)
        ONE(void, field(draft, "windows"), "removeObjectAtIndex:", long, library.selected);
    else if (tag == SavedAnother)
        addLayoutApp(field(row, "bundle"), field(row, "name"));
    else if (tag == SavedTitle)
        editLayoutTitle(row);
    else if (tag == SavedCustom)
        customPosition(row);
    else if (tag >= SavedDisplay)
        put(row, "display", screenIdentifier((int)(tag - SavedDisplay)));
    else if (tag >= SavedPosition)
        setLayoutRect(row, positionRatio((int)(tag - SavedPosition)));
    else if (tag == SavedApply) {
        closeLibrary();
        applySaved(row);
        return;
    } else if (tag == SavedPreview)
        library.preview = !library.preview;
    else if (tag == SavedEdit) {
        id copy = mutableLayoutCopy(row), windows = GET(CLS("NSMutableArray"), "array");
        id rows = field(row, "windows");
        for (long i = 0; i < countOf(rows); i++)
            ONE(void, windows, "addObject:", id, mutableLayoutCopy(at(rows, i)));
        put(copy, "windows", windows);
        showLibrary(copy, libraryIndex());
        ONE(void, library.chrome.searchField, "selectText:", id, NULL);
        return;
    } else if (tag == SavedDuplicate || tag == SavedDelete || tag == SavedSave) {
        id list = mutableLayoutCopy(layoutLibrary());
        if (tag == SavedSave) {
            id name = ONE(id, GET(library.chrome.searchField, "stringValue"), "stringByTrimmingCharactersInSet:", id,
                          GET(CLS("NSCharacterSet"), "whitespaceAndNewlineCharacterSet"));
            bool included = false;
            id rows = field(draft, "windows");
            for (long i = 0; i < countOf(rows); i++)
                included |= !integerField(at(rows, i), "excluded");
            if (!MSG(long, name, "length") || !included || library.recording) {
                MSG(void, CLS("NSSound"), "beep");
                return;
            }
            put(draft, "name", name);
            if (library.editing >= 0)
                ((void (*)(id, SEL, long, id))objc_msgSend)(list, sel_registerName("replaceObjectAtIndex:withObject:"),
                                                            library.editing, draft);
            else
                ONE(void, list, "addObject:", id, draft);
            storeLibrary(list);
            closeLibrary();
            return;
        }
        if (tag == SavedDelete)
            ONE(void, list, "removeObjectAtIndex:", long, libraryIndex());
        else {
            id copy = mutableLayoutCopy(row);
            put(copy, "name", ONE(id, field(row, "name"), "stringByAppendingString:", id, STR(" Copy")));
            put(copy, "trigger", NULL);
            put(copy, "mods", NULL);
            put(copy, "key", NULL);
            ONE(void, list, "addObject:", id, copy);
            library.selected = countOf(library.indices);
        }
        storeLibrary(list);
        library.preview = false;
    }
    refreshLibrary();
}
// Keep the document and its diagrams alive as the selection moves.
static void selectSavedRow(long next) {
    if (next < 0 || next >= countOf(library.indices) || next == library.selected)
        return;
    long old = library.selected;
    library.selected = next;
    if (library.preview) {
        refreshLibrary();
        return;
    }
    id view = library.chrome.listView;
    id children = GET(view, "subviews");
    for (int i = 0; i < 2; i++) {
        long index = i ? next : old;
        id background = at(children, 2 * index), button = at(children, 2 * index + 1);
        ONE(void, button, "setAccessibilitySelected:", BOOL, i != 0);
        ONE(void, background, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(background, "layer"), "setCornerRadius:", double, 7.);
        ONE(void, GET(background, "layer"), "setBackgroundColor:", CGColorRef,
            i ? MSG(CGColorRef, orbitPanelBlue(.26), "CGColor") : NULL);
        if (i)
            ONE(BOOL, view, "scrollRectToVisible:", CGRect, rect(button, "frame"));
    }
}
static void libraryClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    long tag = MSG(long, sender, "tag");
    if (tag < 0) {
        if (library.draft) {
            library.selected = -tag - 1;
            libraryPopup(SavedPosition);
        } else {
            selectSavedRow(-tag - 1);
            id event = GET(app, "currentEvent");
            if (MSG(long, event, "type") == kCGEventLeftMouseUp && MSG(long, event, "clickCount") == 2)
                libraryAction(SavedApply);
        }
        return;
    }
    if (tag == SavedTrigger) {
        put(library.draft, "trigger", num(MSG(long, sender, "indexOfSelectedItem")));
        return;
    }
    libraryAction(tag);
}
static bool libraryKey(unsigned code, unsigned long flags) {
    bool command = flags & (1UL << 20);
    if (library.recording) {
        if (code != kVK_Escape) {
            unsigned mods = (command ? cmdKey : 0) | (flags & (1UL << 19) ? optionKey : 0) |
                            (flags & (1UL << 18) ? controlKey : 0) | (flags & (1UL << 17) ? shiftKey : 0);
            if (!(mods & (cmdKey | controlKey | optionKey)) || !bindingKeyName(code) ||
                !savedKeyAvailable(code, mods, library.editing)) {
                ONE(void, library.secondary, "setTitle:", id, STR("Unavailable · Retry"));
                return true;
            }
            put(library.draft, "key", num(code));
            put(library.draft, "mods", num(mods));
        }
        library.recording = false;
        refreshLibrary();
        return true;
    }
    if (code == kVK_Escape) {
        libraryAction(library.preview ? SavedPreview : SavedClose);
        return true;
    }
    if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        libraryAction(library.draft ? SavedSave : SavedApply);
        return true;
    }
    if (library.draft)
        return false;
    if (command && code == kVK_ANSI_N)
        libraryAction(SavedNew);
    else if (command && code == kVK_ANSI_E)
        libraryAction(SavedEdit);
    else if (command && code == kVK_ANSI_D)
        libraryAction(SavedDuplicate);
    else if (command && code == kVK_Delete)
        libraryAction(SavedDelete);
    else if (command && code == kVK_ANSI_Z)
        libraryAction(SavedUndo);
    else if (code == kVK_Space && !command)
        libraryAction(SavedPreview);
    else if (code == kVK_UpArrow || code == kVK_DownArrow) {
        selectSavedRow(library.selected + (code == kVK_UpArrow ? -1 : 1));
    } else
        return false;
    return true;
}
static void libraryChanged(id self, SEL cmd, id notification) {
    (void)self;
    (void)cmd;
    (void)notification;
    if (!library.draft) {
        library.selected = 0;
        library.preview = false;
        refreshLibrary();
    } else
        ONE(void, library.primary, "setEnabled:", BOOL,
            !library.recording && countOf(library.indices) &&
                MSG(long, GET(library.chrome.searchField, "stringValue"), "length"));
}
static void showLibrary(id draft, long editing) {
    closeThrowSettings();
    closeSnapAreas();
    closeLibrary();
    Class cls = CLS("OrbitSavedActions");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSObject"), "OrbitSavedActions", 0);
        class_addMethod(cls, sel_registerName("libraryClick:"), (IMP)libraryClick, "v@:@");
        class_addMethod(cls, sel_registerName("controlTextDidChange:"), (IMP)libraryChanged, "v@:@");
        objc_registerClassPair(cls);
    }
    library.target = GET(cls, "new");
    library.draft = GET(draft, "retain");
    library.indices = GET(CLS("NSMutableArray"), "new");
    library.editing = editing;
    OrbitPanel p = makeOrbitPanel(CLS("NSView"), library.target, sel_registerName("libraryClick:"),
                                  draft ? "Layout name" : "Search layouts…", "");
    library.chrome = p;
    styleOrbitSearch(p);
    ONE(void, p.closeBtn, "setTag:", long, SavedClose);
    if (draft) {

        if (field(draft, "name"))
            ONE(void, p.searchField, "setStringValue:", id, field(draft, "name"));
        library.primary = libraryButton(p.fxView, "Save", SavedSave, CGRectMake(266, 6, 74, 30));
        ONE(void, library.primary, "setKeyEquivalent:", id, STR("\r"));
        id update = libraryButton(p.fxView, "Update from Desktop", SavedRefresh, CGRectMake(12, 6, 168, 30));
        ONE(void, update, "setBordered:", BOOL, YES);
        librarySymbol(libraryButton(p.fxView, "", SavedMore, CGRectMake(190, 9, 26, 24)), "ellipsis",
                      "Shortcut options");
    } else {
        library.extra = libraryButton(p.fxView, "", SavedCreate, CGRectZero);
        librarySymbol(library.extra, "plus", "Create Layout");
        library.primary = libraryButton(p.fxView, "↵  Apply", SavedApply, CGRectMake(12, 5, 64, 24));
        library.secondary = libraryButton(p.fxView, "Space  Preview", SavedPreview, CGRectMake(80, 5, 102, 24));
        libraryButton(p.fxView, "⌘E   Edit", SavedEdit, CGRectMake(196, 5, 80, 24));
        librarySymbol(libraryButton(p.fxView, "", SavedMore, CGRectMake(314, 5, 24, 24)), "ellipsis", "More");
    }
    library.scroll = GET(CLS("NSScrollView"), "new");
    ONE(void, library.scroll, "setDrawsBackground:", BOOL, NO);
    ONE(void, library.scroll, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, library.scroll, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, library.scroll, "setScrollerStyle:", long, 1);
    ONE(void, library.scroll, "setDocumentView:", id, p.listView);
    ONE(void, p.fxView, "addSubview:", id, library.scroll);
    MSG(void, library.scroll, "release");
    refreshLibrary();
    ONE(void, p.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, p.panel, "makeFirstResponder:", id, p.searchField);
    library.monitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          if (GET(ev, "window") != library.chrome.panel ||
              MSG(BOOL, GET(library.chrome.searchField, "currentEditor"), "hasMarkedText"))
              return ev;
          return libraryKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags")) ? NULL : ev;
        });
    library.outside = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (!GET(app, "modalWindow"))
              closeLibrary();
        });
}
static void openLayouts(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    if (!layoutsActive())
        return;
    if (MSG(long, sender, "tag")) {
        closeLibrary();
        libraryAction(SavedNew);
    } else
        showLibrary(NULL, -1);
}
