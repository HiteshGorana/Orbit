#pragma once

enum {
    ThrowEnabled,
    ThrowHold,
    ThrowInput,
    ThrowSensitivity,
    ThrowLong,
    ThrowPreview,
    ThrowMove,
    ThrowResize,
    ThrowDirections,
    ThrowSecondary = ThrowDirections + 8,
    ThrowEnd = ThrowSecondary + 8
};
static const unsigned throwMods[] = {0,
                                     controlKey | optionKey,
                                     controlKey | shiftKey,
                                     optionKey | shiftKey,
                                     cmdKey | optionKey,
                                     cmdKey | controlKey,
                                     cmdKey | shiftKey,
                                     controlKey | optionKey | shiftKey,
                                     cmdKey | controlKey | optionKey};
static const char *const throwKeys[] = {
    "enabled",  "hold",           "input",   "sensitivity",   "long",    "preview",    "move",  "resize",
    "right",    "bottomRight",    "down",    "bottomLeft",    "left",    "topLeft",    "up",    "topRight",
    "farRight", "farBottomRight", "farDown", "farBottomLeft", "farLeft", "farTopLeft", "farUp", "farTopRight"};
static const int throwDefaults[] = {0,
                                    1,
                                    0,
                                    1,
                                    0,
                                    0,
                                    0,
                                    0,
                                    ManualRight,
                                    ManualBottomRight,
                                    ManualRestore,
                                    ManualBottomLeft,
                                    ManualLeft,
                                    ManualTopLeft,
                                    ManualMaximize,
                                    ManualTopRight,
                                    ManualRightThird,
                                    ManualGrow,
                                    ManualBottom,
                                    ManualShrink,
                                    ManualLeftThird,
                                    ManualMiddleThird,
                                    ManualTop,
                                    ManualCenter};
static const char *const throwActionNames[] = {
    "Left half",   "Right half",   "Top half",     "Bottom half", "Top left", "Top right",
    "Bottom left", "Bottom right", "Maximize",     "Center",      "Restore",  "Grow",
    "Shrink",      "Left third",   "Middle third", "Right third", NULL};
static int throwOptions[ThrowEnd];
static void loadThrowOptions(void) {
    id prefs = ONE(id, preferences, "dictionaryForKey:", id, STR("WindowThrowV1"));
    for (int i = 0; i < ThrowEnd; i++) {
        id value = field(prefs, throwKeys[i]);
        long n = ONE(BOOL, value, "isKindOfClass:", Class, CLS("NSNumber")) ? MSG(long, value, "integerValue") : -1;
        int max = i >= ThrowDirections                                   ? ManualRightThird
                  : i == ThrowSensitivity                                ? 2
                  : i == ThrowInput                                      ? 4
                  : i == ThrowHold || i == ThrowMove || i == ThrowResize ? 8
                                                                         : 1;
        throwOptions[i] = value && n >= (i == ThrowHold) && n <= max ? (int)n : throwDefaults[i];
    }
}
static struct {
    OrbitPanel surface;
    id monitor, outside, target, tabs, rows;
    int section;
} throwUI;
static void closeThrowSettings(void) {
    if (!throwUI.surface.panel)
        return;
    if (throwUI.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, throwUI.monitor);
    if (throwUI.outside)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, throwUI.outside);
    ONE(void, throwUI.surface.panel, "orderOut:", id, NULL);
    MSG(void, throwUI.surface.panel, "autorelease");
    memset(&throwUI, 0, sizeof throwUI);
}
static id throwControl(id parent, const char *type, CGRect frame, int tag, const char *label) {
    id view = ONE(id, GET(CLS(type), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, view, "setTag:", long, tag + 1);
    ONE(void, view, "setAccessibilityLabel:", id, STR(label));
    ONE(void, view, "setTarget:", id, throwUI.target);
    ONE(void, view, "setAction:", SEL, sel_registerName("changeThrow:"));
    ONE(void, parent, "addSubview:", id, view);
    MSG(void, view, "release");
    return view;
}
static void throwSwitch(id parent, int tag, const char *name, double x, double y) {
    id toggle = throwControl(parent, "NSSwitch", CGRectMake(x, y, 38, 22), tag, name);
    ONE(void, toggle, "setControlSize:", long, 1);
    ONE(void, toggle, "setState:", long, throwOptions[tag]);
}

// Keep the selected segment and keyboard focus intact when the rows change.
static void makeThrowHeader(id fx, double h) {
    id header = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, h - 80, 360, 80));
    ONE(void, header, "setAutoresizingMask:", unsigned long, 8);
    ONE(void, fx, "addSubview:", id, header);
    MSG(void, header, "release");
    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, orbitMarkImage(18, true));
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(16, 48, 18, 18));
    ONE(void, header, "addSubview:", id, mark);
    id title = panelLabel(header, STR("Window Throw"), CGRectMake(44, 46, 202, 22), uiInkColor(.95), 15);
    ONE(void, title, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        15., .20));
    throwSwitch(header, ThrowEnabled, "Enable Window Throw", 273, 46);
    id close = throwControl(header, "NSButton", CGRectMake(324, 45, 24, 24), ThrowEnd, "Close");
    ONE(void, close, "setBordered:", BOOL, NO);
    ONE(void, close, "setTitle:", id, STR(""));
    ONE(void, close, "setImage:", id, clipSymbol("xmark", "Close", 11.5, .25));
    ONE(void, close, "setToolTip:", id, STR("Close (Esc)"));
    const char *tabs[] = {"General", "Directions", "Long Throw", "Advanced"};
    id tab = throwUI.tabs =
        throwControl(header, "NSSegmentedControl", CGRectMake(16, 6, 328, 28), ThrowEnd + 1, "Window Throw settings");
    ONE(void, tab, "setControlSize:", long, 1);
    ONE(void, tab, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
    ONE(void, tab, "setSegmentCount:", long, 4);
    for (int i = 0; i < 4; i++)
        ((void (*)(id, SEL, id, long))objc_msgSend)(tab, sel_registerName("setLabel:forSegment:"), STR(tabs[i]),
                                                    (long)i);
}

static void drawThrowSettings(void) {
    static const char *const mods[] = {"Off", "⌃⌥", "⌃⇧", "⌥⇧", "⌘⌥", "⌘⌃", "⌘⇧", "⌃⌥⇧", "⌘⌃⌥", NULL};
    static const char *const inputs[] = {"Pointer", "Middle button", "Button 4", "Button 5", "Two-finger scroll", NULL};
    static const char *const distances[] = {"6 pt", "12 pt", "24 pt", NULL};
    static const char *const labels[] = {"Window Throw",
                                         "Hold modifiers",
                                         "Input method",
                                         "Activation distance",
                                         "Enable Long Throw",
                                         "Preview only",
                                         "Drag to move",
                                         "Drag to resize",
                                         "Right",
                                         "Down right",
                                         "Down",
                                         "Down left",
                                         "Left",
                                         "Up left",
                                         "Up",
                                         "Up right"};
    static const char *const arrows[] = {"arrow.right", "arrow.down.right", "arrow.down", "arrow.down.left",
                                         "arrow.left",  "arrow.up.left",    "arrow.up",   "arrow.up.right"};
    // Display opposite pairs together without changing the stored clockwise indices.
    static const int order[] = {4, 0, 6, 2, 5, 7, 3, 1};
    int section = throwUI.section;
    int rows[] = {3, 8, 9, 3};
    int h = 92 + rows[section] * 32;
    id fx = throwUI.surface.fxView, panel = throwUI.surface.panel;
    CGRect area = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    CGRect old = rect(panel, "frame");
    double top = throwUI.tabs ? CGRectGetMaxY(old)
                              : fmin(CGRectGetMaxY(area) - 8, fmax(CGRectGetMidY(area) + 110, area.origin.y + 388));
    double x = throwUI.tabs ? old.origin.x : round(CGRectGetMidX(area) - 180);
    if (throwUI.rows)
        MSG(void, throwUI.rows, "removeFromSuperview");
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(panel, sel_registerName("setFrame:display:"),
                                                    CGRectMake(x, fmax(area.origin.y + 8, top - h), 360, h), NO);
    if (!throwUI.tabs)
        makeThrowHeader(fx, h);
    ONE(void, throwUI.tabs, "setSelectedSegment:", long, section);
    id body = throwUI.rows =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 360, h - 80));
    ONE(void, fx, "addSubview:", id, body);
    MSG(void, body, "release");
    for (int j = 0; j < rows[section]; j++) {
        int i;
        switch (section) {
        case 0:
            i = ThrowHold + j;
            break;
        case 1:
            i = ThrowDirections + order[j];
            break;
        case 2:
            i = j ? ThrowSecondary + order[j - 1] : ThrowLong;
            break;
        default:
            i = ThrowPreview + j;
            break;
        }
        const char *label = labels[i >= ThrowSecondary ? i - 8 : i];
        int y = h - 116 - j * 32;
        bool direction = i >= ThrowDirections;
        if (j)
            uiDivider(body, CGRectMake(18, y + 32, 324, 1));
        if (direction) {
            int index = (i - ThrowDirections) % 8;
            id icon =
                ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, clipSymbol(arrows[index], label, 12., .15));
            ONE(void, icon, "setFrame:", CGRect, CGRectMake(18, y + 8, 16, 16));
            ONE(void, icon, "setContentTintColor:", id, uiInkColor(.65));
            ONE(void, icon, "setAccessibilityElement:", BOOL, NO);
            ONE(void, body, "addSubview:", id, icon);
        }
        panelLabel(body, STR(label), CGRectMake(direction ? 42 : 18, y + 5, direction ? 134 : 158, 20), uiInkColor(.92),
                   13);
        if (i == ThrowLong || i == ThrowPreview) {
            if (i == ThrowLong) {
                char distance[24];
                snprintf(distance, sizeof distance, "%d pt", 30 << throwOptions[ThrowSensitivity]);
                id hint = panelLabel(body, STR(distance), CGRectMake(226, y + 5, 64, 20), uiInkColor(.65), 13);
                ONE(void, hint, "setAlignment:", long, 2);
            }
            throwSwitch(body, i, label, 302, y + 5);
            continue;
        }
        const char *const *choices = i >= ThrowDirections    ? throwActionNames
                                     : i == ThrowInput       ? inputs
                                     : i == ThrowSensitivity ? distances
                                                             : mods;
        id popup = throwControl(body, "NSPopUpButton", CGRectMake(176, y + 4, 172, 26), i, label);
        ONE(void, popup, "setBordered:", BOOL, NO);
        ONE(void, popup, "setAlignment:", long, 2);
        int offset = i == ThrowHold;
        for (int k = offset; choices[k]; k++)
            ONE(void, popup, "addItemWithTitle:", id, STR(choices[k]));
        ONE(void, popup, "selectItemAtIndex:", long, throwOptions[i] - offset);
    }
}
static void saveThrowOption(int i, long value) {
    id saved = ONE(id, preferences, "dictionaryForKey:", id, STR("WindowThrowV1"));
    id prefs = saved ? mutableLayoutCopy(saved) : GET(CLS("NSMutableDictionary"), "dictionary");
    put(prefs, throwKeys[i], num(value));
    put(preferences, "WindowThrowV1", prefs);
}
static void changeThrow(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    int i = (int)MSG(long, sender, "tag") - 1;
    if (i == ThrowEnd) {
        closeThrowSettings();
        return;
    }
    if (i == ThrowEnd + 1) {
        throwUI.section = (int)MSG(long, sender, "selectedSegment");
        drawThrowSettings();
        MSG(void, throwUI.surface.panel, "recalculateKeyViewLoop");
        return;
    }
    long value = i == ThrowEnabled || i == ThrowLong || i == ThrowPreview
                     ? MSG(long, sender, "state")
                     : MSG(long, sender, "indexOfSelectedItem") + (i == ThrowHold);
    if (value && (i == ThrowMove || i == ThrowResize) &&
        (value == throwOptions[i == ThrowMove ? ThrowResize : ThrowMove] ||
         (stashEnabled() && (throwMods[value] & stashOption("modifier", optionKey))) ||
         (snapAreas.enabled && snapAreas.modifier && (throwMods[value] & snapAreas.modifier) == snapAreas.modifier))) {
        ONE(void, sender, "selectItemAtIndex:", long, throwOptions[i]);
        managerError("Gesture already in use", "Choose a different modifier combination for dragging.");
        return;
    }
    saveThrowOption(i, value);
    updatePointerMonitor();
}
static void openThrowSettings(id self, SEL cmd, id sender) {
    (void)cmd;
    (void)sender;
    if (!snappingEnabled || sessionLocked || quitting)
        return;
    if (throwUI.surface.panel) {
        closeThrowSettings();
        return;
    }
    closeLibrary();
    closeSnapAreas();
    closeStashSettings();
    loadThrowOptions();
    throwUI.target = self;
    throwUI.surface = makeOrbitSurface(CGRectMake(0, 0, 360, 1));
    drawThrowSettings();
    ONE(void, throwUI.surface.panel, "makeKeyAndOrderFront:", id, NULL);
    throwUI.monitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 10,
        ^id(id event) {
          if (GET(event, "window") == throwUI.surface.panel && MSG(unsigned short, event, "keyCode") == kVK_Escape) {
              closeThrowSettings();
              return NULL;
          }
          return event;
        });
    throwUI.outside = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), 10UL, ^(id event) {
          (void)event;
          closeThrowSettings();
        });
}
