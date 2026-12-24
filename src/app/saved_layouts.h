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
    SavedLaunch,
    SavedRaise,
    SavedRefresh,
    SavedCustom,
    SavedClearKey,
    SavedPosition = 100,
    SavedDisplay = 200,
    SavedInclude = 1000
};
static struct {
    OrbitPanel chrome;
    id target, scroll, monitor, outside, draft, indices, primary, secondary, extra;
    long selected, editing;
    bool recording, preview;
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
}
static long libraryIndex(void) {
    id index = at(library.indices, library.selected);
    return index ? MSG(long, index, "longValue") : -1;
}
static id librarySelection(void) {
    return library.draft ? at(field(library.draft, "windows"), library.selected) : at(layoutLibrary(), libraryIndex());
}
static void storeLibrary(id layouts) {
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
} layoutPositions[] = {
    {ManualLeft, "Left Half"},           {ManualRight, "Right Half"},         {ManualTop, "Top Half"},
    {ManualBottom, "Bottom Half"},       {ManualTopLeft, "Top Left"},         {ManualTopRight, "Top Right"},
    {ManualBottomLeft, "Bottom Left"},   {ManualBottomRight, "Bottom Right"}, {ManualLeftThird, "Left Third"},
    {ManualMiddleThird, "Middle Third"}, {ManualRightThird, "Right Third"},   {ManualMaximize, "Maximize"}};
enum { PositionCount = sizeof layoutPositions / sizeof *layoutPositions };
static CGRect positionRatio(int i) {
    CGRect area = CGRectMake(0, 0, 1200, 1200);
    return relativeFrame(manualTarget(layoutPositions[i].action, area, area), area);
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
static void refreshLibrary(void) {
    OrbitPanel p = library.chrome;
    bool edit = library.draft != NULL;
    id rows = edit ? field(library.draft, "windows") : layoutLibrary();
    id query = GET(p.searchField, "stringValue");
    MSG(void, library.indices, "removeAllObjects");
    for (long i = 0; i < countOf(rows); i++)
        if (edit || !MSG(long, query, "length") ||
            ONE(BOOL, field(at(rows, i), "name"), "localizedCaseInsensitiveContainsString:", id, query))
            ONE(void, library.indices, "addObject:", id, num(i));
    long count = countOf(library.indices);
    if (library.selected >= count)
        library.selected = count - 1;
    if (library.selected < 0)
        library.selected = 0;
    if (!count)
        library.preview = false;
    double width = edit ? 324 : 350, rowH = edit ? 32 : 40;
    double full = library.preview ? 202 : fmax(count, 1) * rowH + 8;
    double listH = fmin(full, 8 * rowH + 8), foot = edit ? 42 : 34, h = SwHeaderH + listH + foot;
    CGRect area = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    if (!library.top)
        library.top = round(CGRectGetMidY(area) + area.size.height * .06 + h / 2);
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
                   CGRectMake(16, 11, width - 32, 20), uiInkColor(.65), 13);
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
            id hit = libraryButton(p.listView, "", -i - 1, frame);
            ONE(void, hit, "setTransparent:", BOOL, YES);
            ONE(void, hit, "setAccessibilityLabel:", id,
                ONE(id, name, "stringByAppendingString:", id,
                    ONE(id, STR(" "), "stringByAppendingString:", id, GET(label, "stringValue"))));
            ONE(void, hit, "setAccessibilitySelected:", BOOL, selected);
            if (field(row, "title"))
                ONE(void, hit, "setToolTip:", id, field(row, "title"));
        }
    ONE(BOOL, p.listView, "scrollRectToVisible:", CGRect,
        CGRectMake(0, library.preview ? 0 : full - 4 - (library.selected + 1) * rowH, width, rowH));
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
static void libraryPopup(bool positions) {
    id menu = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    id row = librarySelection();
    if (positions) {
        for (int i = 0; i < PositionCount; i++)
            libraryOption(menu, layoutPositions[i].name, SavedPosition + i,
                          ONE(BOOL, positionName(row), "isEqual:", id, STR(layoutPositions[i].name)));
        libraryOption(menu, "Custom Dimensions and Position…", SavedCustom, false);
    } else if (library.draft) {
        libraryOption(menu, "Launch Missing Applications", SavedLaunch, integerField(library.draft, "launch"));
        libraryOption(menu, "Bring Windows to Front", SavedRaise, layoutRaises(library.draft));
        id include = librarySubmenu(menu, "Include Windows");
        id rows = field(library.draft, "windows");
        for (long i = 0; i < countOf(rows); i++) {
            id win = at(rows, i);
            id name = field(win, "name");
            if (MSG(long, field(win, "title"), "length"))
                name = ONE(id, name, "stringByAppendingString:", id,
                           ONE(id, STR(" — "), "stringByAppendingString:", id, field(win, "title")));
            libraryOption(include, MSG(const char *, name, "UTF8String"), SavedInclude + i,
                          !integerField(win, "excluded"));
        }
        if (row) {
            id positionsMenu = librarySubmenu(menu, "Position Window");
            id screensList = GET(CLS("NSScreen"), "screens");
            for (long i = 0; i < countOf(rows); i++) {
                id win = at(rows, i);
                char title[256];
                snprintf(title, sizeof title, "%ld. %s", i + 1, MSG(const char *, field(win, "name"), "UTF8String"));
                id sub = librarySubmenu(positionsMenu, title);
                id displays = librarySubmenu(sub, "Target Display");
                for (int j = 0; j < countOf(screensList) && j < SPACES; j++) {
                    id entry = libraryOption(
                        displays, MSG(const char *, GET(at(screensList, j), "localizedName"), "UTF8String"),
                        SavedDisplay + j, ONE(BOOL, field(win, "display"), "isEqual:", id, screenIdentifier(j)));
                    ONE(void, entry, "setRepresentedObject:", id, num(i));
                }
                id custom = libraryOption(sub, "Custom Dimensions and Position…", SavedCustom, false);
                ONE(void, custom, "setRepresentedObject:", id, num(i));
            }
        }
        if (integerField(library.draft, "mods"))
            libraryOption(menu, "Remove Shortcut", SavedClearKey, false);
        libraryOption(menu, "Update from Current Arrangement", SavedRefresh, false);
    } else {
        if (row) {
            libraryOption(menu, "Edit…", SavedEdit, false);
            libraryOption(menu, "Duplicate", SavedDuplicate, false);
            libraryOption(menu, "Delete", SavedDelete, false);
        }
        ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
        ONE(void, libraryOption(menu, "Undo Last Layout", SavedUndo, false), "setEnabled:", BOOL, undoRows != NULL);
    }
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
static void libraryAction(long tag) {
    id draft = library.draft, row = librarySelection();
    if (tag == SavedClose) {
        closeLibrary();
        return;
    }
    if (tag == SavedNew || tag == SavedRefresh) {
        if (!AXIsProcessTrusted()) {
            snappingPermissionError();
            return;
        }
        CGRect areas[SPACES];
        int total = screens(areas);
        id rows = captureLayoutRows(NULL, NULL, areas, total, false);
        if (!draft) {
            draft = GET(CLS("NSMutableDictionary"), "dictionary");
            put(draft, "raise", num(1));
        }
        put(draft, "windows", rows);
        if (tag == SavedNew) {
            showLibrary(draft, -1);
            return;
        }
    } else if (tag == SavedMore) {
        libraryPopup(false);
        return;
    } else if (tag == SavedUndo && undoRows) {
        closeLibrary();
        ++applyGeneration;
        restoreLayoutRows(undoRows, false, true);
        return;
    } else if (tag == SavedRecord)
        library.recording = !library.recording;
    else if (tag == SavedClearKey) {
        put(draft, "mods", NULL);
        put(draft, "key", NULL);
    } else if (tag == SavedLaunch || tag == SavedRaise) {
        const char *key = tag == SavedLaunch ? "launch" : "raise";
        bool current = tag == SavedRaise ? layoutRaises(draft) : integerField(draft, key);
        put(draft, key, num(!current));
    } else if (tag >= SavedInclude) {
        id win = at(field(draft, "windows"), tag - SavedInclude);
        put(win, "excluded", num(!integerField(win, "excluded")));
    } else if (!row)
        return;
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
            libraryPopup(true);
        } else {
            selectSavedRow(-tag - 1);
            id event = GET(app, "currentEvent");
            if (MSG(long, event, "type") == kCGEventLeftMouseUp && MSG(long, event, "clickCount") == 2)
                libraryAction(SavedApply);
        }
        return;
    }
    if ((tag == SavedCustom || tag >= SavedDisplay) && GET(sender, "representedObject"))
        library.selected = MSG(long, GET(sender, "representedObject"), "longValue");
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
    ONE(void, p.closeBtn, "setTag:", long, draft ? SavedMore : SavedClose);
    if (draft) {
        librarySymbol(p.closeBtn, "ellipsis", "More");
        if (field(draft, "name"))
            ONE(void, p.searchField, "setStringValue:", id, field(draft, "name"));
        library.primary = libraryButton(p.fxView, "Save", SavedSave, CGRectMake(240, 6, 74, 30));
        ONE(void, library.primary, "setKeyEquivalent:", id, STR("\r"));
        library.secondary = libraryButton(p.fxView, "Record Shortcut", SavedRecord, CGRectMake(16, 9, 168, 24));
        ONE(void, library.secondary, "setAlignment:", long, 0);
        ONE(void, library.secondary, "setContentTintColor:", id, uiInkColor(.65));
    } else {
        library.extra = libraryButton(p.fxView, "", SavedNew, CGRectZero);
        librarySymbol(library.extra, "plus", "Save Current Layout (⌘N)");
        library.primary = libraryButton(p.fxView, "↵  Apply", SavedApply, CGRectMake(12, 5, 64, 24));
        library.secondary = libraryButton(p.fxView, "Space  Preview", SavedPreview, CGRectMake(80, 5, 102, 24));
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
    if (!snappingEnabled || sessionLocked || quitting)
        return;
    if (MSG(long, sender, "tag")) {
        closeLibrary();
        libraryAction(SavedNew);
    } else
        showLibrary(NULL, -1);
}
