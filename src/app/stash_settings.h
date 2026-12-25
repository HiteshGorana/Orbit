#pragma once
static struct {
    OrbitPanel surface;
    id target, monitor, outside, record;
    int section;
} stashUI;
static bool recordingStashKey(void) {
    if (!stashUI.record)
        return false;
    ONE(void, stashUI.record, "setTitle:", id, STR("Unavailable · Retry"));
    return true;
}
static void closeStashSettings(void) {
    if (!stashUI.surface.panel)
        return;
    if (stashUI.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, stashUI.monitor);
    if (stashUI.outside)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, stashUI.outside);
    ONE(void, stashUI.surface.panel, "orderOut:", id, NULL);
    MSG(void, stashUI.surface.panel, "autorelease");
    MSG(void, stashUI.target, "autorelease");
    memset(&stashUI, 0, sizeof stashUI);
}
static const char *const stashFields[] = {"enabled", "modifier", "reveal", "hide", "icons", "animate", "distance"};
static const unsigned stashModifiers[] = {optionKey, controlKey, shiftKey, cmdKey};
static void stashSave(const char *key, id value) {
    id prefs = stashPrefs() ? mutableLayoutCopy(stashPrefs()) : GET(CLS("NSMutableDictionary"), "dictionary");
    put(prefs, key, value);
    put(preferences, "WindowStashV1", prefs);
}
static void drawStashSettings(void);
static void setStashEnabled(bool enabled) {
    if (!enabled && !restoreStashes(false)) {
        managerError("Couldn’t restore all windows", "Try again when the application responds.");
    } else {
        stashSave(stashFields[0], num(enabled));
        updatePointerMonitor();
        bindSavedKeys();
    }
    if (stashUI.surface.panel)
        drawStashSettings();
}
static void stashSetting(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    long tag = MSG(long, sender, "tag");
    if (stashUI.record) {
        id previous = field(stashPrefs(), stashNames[MSG(long, stashUI.record, "tag") - 10]);
        ONE(void, stashUI.record, "setTitle:", id, previous ? shortcutString(previous) : STR("Record…"));
        stashUI.record = NULL;
    }
    if (tag == 9) {
        closeStashSettings();
        return;
    }
    if (tag >= 10) {
        stashUI.record = sender;
        ONE(void, sender, "setTitle:", id, STR("Press shortcut…"));
        return;
    }
    if (tag >= 7)
        stashUI.section = stashUI.section == tag ? 0 : (int)tag;
    else {
        long value = tag == 1                           ? stashModifiers[MSG(long, sender, "indexOfSelectedItem")]
                     : tag == 0 || tag == 4 || tag == 5 ? MSG(long, sender, "state")
                                                        : MSG(long, sender, "integerValue");
        if (tag == 0) {
            setStashEnabled(value != 0);
            return;
        }
        stashSave(stashFields[tag], num(value));
        if (tag == 1 || tag == 6)
            updatePointerMonitor();
        if (tag == 4)
            layoutStashTabs();
    }
    drawStashSettings();
    id next = ONE(id, stashUI.surface.fxView, "viewWithTag:", long, tag);
    if (tag != 0 && next)
        ONE(BOOL, stashUI.surface.panel, "makeFirstResponder:", id, next);
}
static id stashControl(const char *className, CGRect box, long tag, const char *label) {
    id control = ONE(id, GET(CLS(className), "alloc"), "initWithFrame:", CGRect, box);
    ONE(void, control, "setTag:", long, tag);
    ONE(void, control, "setTarget:", id, stashUI.target);
    ONE(void, control, "setAction:", SEL, sel_registerName("stashSetting:"));
    ONE(void, control, "setAccessibilityLabel:", id, STR(label));
    ONE(void, stashUI.surface.fxView, "addSubview:", id, control);
    MSG(void, control, "release");
    return control;
}
static void drawStashSettings(void) {
    int section = stashUI.section;
    enum { BaseHeight = 46 + 6 * 32 + 8, KeyRow = 28 };
    double h = BaseHeight + (section == 7 ? StashCommands * KeyRow + 6 : section == 8 ? 64 : 0);
    id panel = stashUI.surface.panel, fx = stashUI.surface.fxView;
    CGRect area = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    CGRect frame = rect(panel, "frame");
    double top = frame.size.height > 1 ? CGRectGetMaxY(frame) : CGRectGetMidY(area) + BaseHeight / 2;
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(
        panel, sel_registerName("setFrame:display:"),
        CGRectMake(round(CGRectGetMidX(area) - 180), fmax(area.origin.y + 8, top - h), 360, h), NO);
    while (countOf(GET(fx, "subviews")))
        MSG(void, GET(GET(fx, "subviews"), "lastObject"), "removeFromSuperview");
    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, orbitMarkImage(18., true));
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(16, h - 32, 18, 18));
    ONE(void, fx, "addSubview:", id, mark);
    id title = panelLabel(fx, STR("Window Stash"), CGRectMake(44, h - 34, 180, 22), uiInkColor(.95), 15);
    ONE(void, title, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        15., .20));
    id close = stashControl("NSButton", CGRectMake(323, h - 34, 22, 22), 9, "Close");
    ONE(void, close, "setBordered:", BOOL, NO);
    ONE(void, close, "setTitle:", id, STR(""));
    ONE(void, close, "setImage:", id, clipSymbol("xmark", "Close", 11.5, .25));
    const char *labels[] = {"Enable Window Stash", "Stash gesture",  "Reveal on hover",
                            "Auto-hide delay",     "Show app icons", "Animations",
                            "Edge sensitivity",    "Shortcuts",      "Advanced"};
    double y = h - 46;
    int order[] = {0, 1, 2, 3, 4, 7, 8, 5, 6};
    for (int j = 0; j < 9; j++) {
        int tag = order[j];
        if (j >= 7 && section != 8)
            break;
        if (tag != 0) {
            double inset = tag == 1 || tag == 7 ? 16 : tag >= 5 ? 36 : 18;
            uiDivider(fx, CGRectMake(inset, y, 344 - inset, 1));
            y -= 32;
        }
        const char *label = labels[tag];
        if (tag >= 7) {
            id button = stashControl("NSButton", CGRectMake(18, y + 3, 326, 26), tag, label);
            ONE(void, button, "setBordered:", BOOL, NO);
            ONE(void, button, "setAlignment:", long, 0);
            char text[48];
            snprintf(text, sizeof text, "%s   %s", section == tag ? "⌄" : "›", label);
            ONE(void, button, "setTitle:", id, STR(text));
            ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13.));
            ONE(void, button, "setContentTintColor:", id, uiInkColor(.92));
            ONE(void, button, "setAccessibilityExpanded:", BOOL, section == tag);
            if (section == 7 && tag == 7) {
                for (int i = 0; i < StashCommands; i++) {
                    y -= KeyRow;
                    panelLabel(fx, STR(stashNames[i]), CGRectMake(36, y + 2, 178, 20), uiInkColor(.92), 12);
                    id key = field(stashPrefs(), stashNames[i]);
                    id record = stashControl("NSButton", CGRectMake(214, y + 2, 130, 24), 10 + i, stashNames[i]);
                    ONE(void, record, "setBordered:", BOOL, NO);
                    ONE(void, record, "setAlignment:", long, 2);
                    ONE(void, record, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
                    ONE(void, record, "setContentTintColor:", id, GET(CLS("NSColor"), "controlAccentColor"));
                    ONE(void, record, "setTitle:", id, key ? shortcutString(key) : STR("Record…"));
                    ONE(void, record, "setToolTip:", id, STR("Press Delete while recording to clear"));
                }
                y -= 6;
            }
            continue;
        }
        if (tag != 0)
            panelLabel(fx, STR(label), CGRectMake(tag >= 5 ? 36 : 18, y + 6, 182, 20), uiInkColor(.92), 13);
        long value = stashOption(stashFields[tag], tag == 0               ? 0
                                                   : tag == 1             ? optionKey
                                                   : tag == 6             ? 12
                                                   : tag == 2 || tag == 3 ? 3
                                                                          : 1);
        if (tag == 1) {
            id popup = stashControl("NSPopUpButton", CGRectMake(246, y + 4, 98, 26), tag, label);
            const char *options[] = {"⌥ Drag", "⌃ Drag", "⇧ Drag", "⌘ Drag"};
            ONE(void, popup, "setBordered:", BOOL, NO);
            ONE(void, popup, "setAlignment:", long, 2);
            for (int k = 0; k < 4; k++) {
                ONE(void, popup, "addItemWithTitle:", id, STR(options[k]));
                if (value == stashModifiers[k])
                    ONE(void, popup, "selectItemAtIndex:", long, k);
            }
        } else if (tag == 2 || tag == 3 || tag == 6) {
            char text[32];
            if (tag == 6)
                snprintf(text, sizeof text, "%ld pt", value);
            else
                snprintf(text, sizeof text, "%.1f s", value / 10.);
            id number = panelLabel(fx, STR(text), CGRectMake(237, y + 6, 74, 20), uiInkColor(.92), 13);
            ONE(void, number, "setAlignment:", long, 2);
            id step = stashControl("NSStepper", CGRectMake(323, y + 4, 20, 24), tag, label);
            ONE(void, step, "setMinValue:", double, tag == 6 ? 2. : 1.);
            ONE(void, step, "setMaxValue:", double, tag == 6 ? 48. : 30.);
            ONE(void, step, "setIntegerValue:", long, value);
        } else {
            id toggle = stashControl(
                "NSSwitch", tag == 0 ? CGRectMake(270, h - 34, 44, 22) : CGRectMake(300, y + 5, 44, 22), tag, label);
            ONE(void, toggle, "setControlSize:", long, 1);
            ONE(void, toggle, "setState:", long, value);
        }
    }
    refreshOrbitPanel(stashUI.surface);
    MSG(void, panel, "recalculateKeyViewLoop");
}
static bool stashRecordKey(unsigned code, unsigned long flags) {
    if (!stashUI.record) {
        if (code != kVK_Escape)
            return false;
        closeStashSettings();
        return true;
    }
    long index = MSG(long, stashUI.record, "tag") - 10;
    unsigned mods = (flags >> 17 & 1 ? shiftKey : 0) | (flags >> 18 & 1 ? controlKey : 0) |
                    (flags >> 19 & 1 ? optionKey : 0) | (flags >> 20 & 1 ? cmdKey : 0);
    if (code == kVK_Delete)
        stashSave(stashNames[index], NULL);
    else if (code != kVK_Escape) {
        bool conflict = false;
        for (int k = 0; k < StashCommands; k++) {
            id key = field(stashPrefs(), stashNames[k]);
            if (k != index && integerField(key, "key") == code && integerField(key, "mods") == mods)
                conflict = true;
        }
        if (conflict || !(mods & (optionKey | cmdKey | controlKey)) || !bindingKeyName(code) ||
            !savedKeyAvailable(code, mods, -1)) {
            ONE(void, stashUI.record, "setTitle:", id, STR("Unavailable · Retry"));
            return true;
        }
        id key = GET(CLS("NSMutableDictionary"), "dictionary");
        put(key, "key", num(code));
        put(key, "mods", num(mods));
        stashSave(stashNames[index], key);
    }
    stashUI.record = NULL;
    bindSavedKeys();
    drawStashSettings();
    ONE(BOOL, stashUI.surface.panel, "makeFirstResponder:", id,
        ONE(id, stashUI.surface.fxView, "viewWithTag:", long, 10 + index));
    return true;
}
static void openStashSettings(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!snappingEnabled || sessionLocked || quitting)
        return;
    if (stashUI.surface.panel) {
        closeStashSettings();
        return;
    }
    closeLibrary();
    closeThrowSettings();
    closeSnapAreas();
    Class cls = CLS("OrbitStashActions");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSObject"), "OrbitStashActions", 0);
        class_addMethod(cls, sel_registerName("stashSetting:"), (IMP)stashSetting, "v@:@");
        objc_registerClassPair(cls);
    }
    stashUI.target = GET(cls, "new");
    stashUI.surface = makeOrbitSurface(CGRectMake(0, 0, 360, 1));
    drawStashSettings();
    ONE(void, stashUI.surface.panel, "makeKeyAndOrderFront:", id, NULL);
    stashUI.monitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 10, ^id(id ev) {
          return GET(ev, "window") == stashUI.surface.panel &&
                         stashRecordKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags"))
                     ? NULL
                     : ev;
        });
    stashUI.outside = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), 10UL, ^(id ev) {
          (void)ev;
          closeStashSettings();
        });
}
