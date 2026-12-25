#pragma once

enum {
    SnapPanelW = 360,
    SnapPanelH = 368,
    SnapHeaderH = 46,
    SnapToggleH = 78,
    SnapFootH = 54,
    SnapDiagramH = SnapPanelH - SnapHeaderH - SnapToggleH - SnapFootH,
    SnapClose = 1,
    SnapMore,
    SnapToggleEnabled,
    SnapToggleAssist,
    SnapSelectPopup,
    SnapToggleHaptics,
    SnapToggleAnimate,
    SnapResetDefaults,
    SnapDistBase = 100,
    SnapModBase = 200,
    SnapZoneBtnBase = 300,
};

static const char *const snapZoneNames[SnapZoneCount] = {
    "Top-left corner", "Top edge",           "Top-right corner", "Left edge",
    "Right edge",      "Bottom-left corner", "Bottom edge",      "Bottom-right corner",
};

static const struct {
    SnapAction action;
    const char *name;
    bool separatorBefore;
} snapActionMenu[] = {
    {SnapActLeftHalf, "Left Half", false},
    {SnapActRightHalf, "Right Half", false},
    {SnapActTopHalf, "Top Half", false},
    {SnapActBottomHalf, "Bottom Half", false},
    {SnapActTopLeft, "Top Left", true},
    {SnapActTopRight, "Top Right", false},
    {SnapActBottomLeft, "Bottom Left", false},
    {SnapActBottomRight, "Bottom Right", false},
    {SnapActLeftThird, "Left Third", true},
    {SnapActCenterThird, "Middle Third", false},
    {SnapActRightThird, "Right Third", false},
    {SnapActLeftTwoThirds, "Left Two Thirds", false},
    {SnapActRightTwoThirds, "Right Two Thirds", false},
    {SnapActMaximize, "Maximize", true},
    {SnapActCenter, "Center", false},
    {SnapActCustom, "Custom Size…", false},
    {SnapActNone, "None", true},
};
enum { SnapActionMenuCount = sizeof snapActionMenu / sizeof *snapActionMenu };

static struct {
    OrbitPanel chrome;
    id target, moreBtn, toggle, assistToggle, diagram, edgeLabel, actionPopup, headerSep, footSep, titleLabel,
        toggleLabel, assistLabel;
    id zoneBtns[SnapZoneCount];
    id monitor, outside;
    SnapZone selected;
    int hovered;
} snapUI = {.selected = SnapLeft, .hovered = -1};

static void refreshSnapAreas(void);

static const char *snapActionName(SnapAction action) {
    for (int i = 0; i < SnapActionMenuCount; i++)
        if (snapActionMenu[i].action == action)
            return snapActionMenu[i].name;
    return "None";
}

static CGRect snapScreenBox(void) { return CGRectMake(46, 22, 268, 146); }

static CGRect snapZonePillRect(SnapZone zone) {
    CGRect box = snapScreenBox();
    double cx[SnapZoneCount] = {CGRectGetMinX(box), CGRectGetMidX(box), CGRectGetMaxX(box), CGRectGetMinX(box),
                                CGRectGetMaxX(box), CGRectGetMinX(box), CGRectGetMidX(box), CGRectGetMaxX(box)};
    double cy[SnapZoneCount] = {CGRectGetMaxY(box), CGRectGetMaxY(box), CGRectGetMaxY(box), CGRectGetMidY(box),
                                CGRectGetMidY(box), CGRectGetMinY(box), CGRectGetMinY(box), CGRectGetMinY(box)};
    return CGRectMake(round(cx[zone] - 19.), round(cy[zone] - 14.), 38., 28.);
}

static bool snapIsDark(id view) {
    id appearance = view ? GET(view, "effectiveAppearance") : NULL;
    id name = appearance ? GET(appearance, "name") : NULL;
    return name && ONE(BOOL, name, "containsString:", id, STR("Dark"));
}

static void drawSnapMiniGlyph(CGRect pill, SnapAction action, CGRect custom, bool selected) {
    CGRect glyph = CGRectMake(round(CGRectGetMidX(pill) - 11.), round(CGRectGetMidY(pill) - 7.5), 22., 15.);
    bool empty = action == SnapActNone;
    id stroke = selected ? GET(CLS("NSColor"), "whiteColor") : uiInkColor(empty ? .36 : .88);
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), glyph, 2.5, 2.5);
    ONE(void, path, "setLineWidth:", double, 1.25);
    if (empty) {
        CGFloat dash[2] = {2.5, 2.};
        ((void (*)(id, SEL, const CGFloat *, long, CGFloat))objc_msgSend)(
            path, sel_registerName("setLineDash:count:phase:"), dash, 2L, 0.);
    }
    MSG(void, stroke, "setStroke");
    MSG(void, path, "stroke");
    if (empty)
        return;
    CGRect ratio = snapActionRatio(action, custom);
    double py = 1. - CGRectGetMaxY(ratio);
    CGRect inner = CGRectInset(glyph, .6, .6);
    CGRect part =
        CGRectMake(inner.origin.x + ratio.origin.x * inner.size.width, inner.origin.y + py * inner.size.height,
                   ratio.size.width * inner.size.width, ratio.size.height * inner.size.height);
    if (action == SnapActMaximize) {
        // Match the top bar motif used for Maximize in the Snap Areas reference.
        id bar = GET(CLS("NSBezierPath"), "bezierPath");
        ONE(void, bar, "setLineWidth:", double, 1.15);
        ONE(void, bar, "moveToPoint:", CGPoint, CGPointMake(glyph.origin.x + 1., CGRectGetMaxY(glyph) - 4.5));
        ONE(void, bar, "lineToPoint:", CGPoint, CGPointMake(CGRectGetMaxX(glyph) - 1., CGRectGetMaxY(glyph) - 4.5));
        MSG(void, stroke, "setStroke");
        MSG(void, bar, "stroke");
        return;
    }
    id fill = selected ? ONE(id, GET(CLS("NSColor"), "whiteColor"), "colorWithAlphaComponent:", double, .24)
                       : uiInkColor(.16);
    id sub = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), part, 1.2, 1.2);
    MSG(void, fill, "setFill");
    MSG(void, sub, "fill");
    ONE(void, sub, "setLineWidth:", double, 1.05);
    MSG(void, stroke, "setStroke");
    MSG(void, sub, "stroke");
}

static void snapDiagramDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    CGRect box = snapScreenBox();
    bool dark = snapIsDark(self);
    bool contrast = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
    id screenPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), box, 10., 10.);
    MSG(void, uiInkColor(dark ? .04 : .03), "setFill");
    MSG(void, screenPath, "fill");

    SnapAction selectedAction = (SnapAction)snapAreas.actions[snapUI.selected];
    if (selectedAction != SnapActNone) {
        CGRect r = snapActionRatio(selectedAction, snapAreas.custom[snapUI.selected]);
        double py = 1. - CGRectGetMaxY(r);
        CGRect preview = CGRectMake(box.origin.x + r.origin.x * box.size.width, box.origin.y + py * box.size.height,
                                    r.size.width * box.size.width, r.size.height * box.size.height);
        MSG(void, CLS("NSGraphicsContext"), "saveGraphicsState");
        MSG(void, screenPath, "addClip");
        MSG(void, orbitPanelBlue(contrast ? .54 : .40), "setFill");
        id rectPath = ONE(id, CLS("NSBezierPath"), "bezierPathWithRect:", CGRect, preview);
        MSG(void, rectPath, "fill");
        MSG(void, CLS("NSGraphicsContext"), "restoreGraphicsState");
    }

    ONE(void, screenPath, "setLineWidth:", double, contrast ? 1.5 : 1.15);
    MSG(void, uiInkColor(contrast ? .58 : .36), "setStroke");
    MSG(void, screenPath, "stroke");

    for (int i = 0; i < SnapZoneCount; i++) {
        CGRect pill = snapZonePillRect((SnapZone)i);
        bool selected = i == (int)snapUI.selected;
        bool hovered = i == snapUI.hovered;
        id pillPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pill, 8., 8.);
        id bg;
        if (selected)
            bg = GET(CLS("NSColor"), "systemBlueColor");
        else if (dark)
            bg = ((id (*)(id, SEL, double, double))objc_msgSend)(
                (id)CLS("NSColor"), sel_registerName("colorWithWhite:alpha:"), hovered ? .28 : .21, .96);
        else
            bg = ((id (*)(id, SEL, double, double))objc_msgSend)(
                (id)CLS("NSColor"), sel_registerName("colorWithWhite:alpha:"), hovered ? .91 : .96, .96);
        MSG(void, bg, "setFill");
        MSG(void, pillPath, "fill");

        id border = selected ? ONE(id, GET(CLS("NSColor"), "whiteColor"), "colorWithAlphaComponent:", double, .42)
                             : uiInkColor(contrast ? .52 : (hovered ? .42 : .28));
        ONE(void, pillPath, "setLineWidth:", double, 1.);
        MSG(void, border, "setStroke");
        MSG(void, pillPath, "stroke");
        drawSnapMiniGlyph(pill, (SnapAction)snapAreas.actions[i], snapAreas.custom[i], selected);
    }
}

static void closeSnapAreas(void) {
    if (!snapUI.chrome.panel)
        return;
    if (snapUI.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, snapUI.monitor);
    if (snapUI.outside)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, snapUI.outside);
    ONE(void, snapUI.chrome.panel, "orderOut:", id, NULL);
    MSG(void, snapUI.chrome.panel, "autorelease");
    MSG(void, snapUI.target, "autorelease");
    SnapZone keep = snapUI.selected;
    memset(&snapUI, 0, sizeof snapUI);
    snapUI.selected = keep;
    snapUI.hovered = -1;
}

static void customSnapSize(SnapZone zone) {
    id alert = GET(GET(CLS("NSAlert"), "new"), "autorelease");
    ONE(void, alert, "setMessageText:", id, STR("Custom Snap Area Size"));
    ONE(void, alert, "setInformativeText:", id,
        STR("Enter percentages of the usable display, measured from the top left."));
    id view =
        GET(ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 296, 52)), "autorelease");
    CGRect r = snapActionRatio(SnapActCustom, snapAreas.custom[zone]);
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
    ONE(void, GET(alert, "window"), "setLevel:", long, MSG(long, snapUI.chrome.panel, "level") + 1);
    if (MSG(long, alert, "runModal") != 1000 || !snapUI.chrome.panel)
        return;
    for (int i = 0; i < 4; i++)
        vals[i] = MSG(double, inputs[i], "doubleValue") / 100.;
    if (vals[0] >= 0 && vals[1] >= 0 && vals[2] >= .05 && vals[3] >= .05 && vals[0] + vals[2] <= 1.00001 &&
        vals[1] + vals[3] <= 1.00001) {
        snapAreas.custom[zone] = CGRectMake(vals[0], vals[1], vals[2], vals[3]);
        snapAreas.actions[zone] = SnapActCustom;
        saveSnapAreasPreferences();
    } else
        MSG(void, CLS("NSSound"), "beep");
}

static id snapMenuOption(id menu, const char *title, long tag, bool checked) {
    id entry = menuEntry(menu, snapUI.target, title, "snapAreaClick:");
    ONE(void, entry, "setTag:", long, tag);
    ONE(void, entry, "setState:", long, checked);
    return entry;
}

static void showSnapMoreMenu(void) {
    id menu = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    snapMenuOption(menu, "Haptic Feedback", SnapToggleHaptics, snapAreas.haptics);
    snapMenuOption(menu, "Animate Preview", SnapToggleAnimate, snapAreas.animate);

    id distSub = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    ONE(void, menuEntry(menu, NULL, "Activation Distance", NULL), "setSubmenu:", id, distSub);
    static const struct {
        int px;
        const char *label;
    } distances[] = {{6, "Tight (6 px)"}, {12, "Standard (12 px)"}, {24, "Wide (24 px)"}};
    for (int i = 0; i < 3; i++)
        snapMenuOption(distSub, distances[i].label, SnapDistBase + distances[i].px,
                       snapAreas.distance == distances[i].px);

    id modSub = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    ONE(void, menuEntry(menu, NULL, "Modifier Key", NULL), "setSubmenu:", id, modSub);
    static const struct {
        unsigned mask;
        const char *label;
    } modifiers[] = {{0, "None"},
                     {shiftKey, "Shift (⇧)"},
                     {optionKey, "Option (⌥)"},
                     {controlKey, "Control (⌃)"},
                     {cmdKey, "Command (⌘)"}};
    for (int i = 0; i < 5; i++)
        snapMenuOption(modSub, modifiers[i].label, SnapModBase + i, snapAreas.modifier == modifiers[i].mask);

    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    snapMenuOption(menu, "Reset to Defaults", SnapResetDefaults, false);

    CGRect btn = rect(snapUI.moreBtn, "frame");
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL,
        CGPointMake(btn.origin.x, btn.origin.y - 4.), snapUI.chrome.fxView);
}

static void rebuildSnapActionPopup(void) {
    id popup = snapUI.actionPopup;
    if (!popup)
        return;
    id menu = GET(popup, "menu");
    MSG(void, menu, "removeAllItems");
    SnapAction current = (SnapAction)snapAreas.actions[snapUI.selected];
    id selectEntry = NULL;
    for (int i = 0; i < SnapActionMenuCount; i++) {
        if (snapActionMenu[i].separatorBefore)
            ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
        char label[64];
        const char *title = snapActionMenu[i].name;
        if (snapActionMenu[i].action == SnapActCustom && current == SnapActCustom) {
            CGRect r = snapActionRatio(SnapActCustom, snapAreas.custom[snapUI.selected]);
            snprintf(label, sizeof label, "Custom (%.0f%% × %.0f%%)", r.size.width * 100., r.size.height * 100.);
            title = label;
        }
        id entry = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
            menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR(title), NULL, STR(""));
        ONE(void, entry, "setTag:", long, snapActionMenu[i].action);
        if (snapActionMenu[i].action == current)
            selectEntry = entry;
    }
    if (selectEntry)
        ONE(void, popup, "selectItem:", id, selectEntry);
}

static void refreshSnapAreas(void) {
    if (!snapUI.chrome.panel)
        return;
    id appearance = GET(snapUI.chrome.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(snapUI.chrome.fxView, "layer"), "setBorderColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(.12), "CGColor"));
      CGColorRef sepCG = MSG(CGColorRef, uiInkColor(.08), "CGColor");
      ONE(void, GET(snapUI.headerSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, GET(snapUI.footSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, snapUI.moreBtn, "setContentTintColor:", id, uiInkColor(.72));
      ONE(void, snapUI.chrome.closeBtn, "setContentTintColor:", id, uiInkColor(.62));
      ONE(void, snapUI.titleLabel, "setTextColor:", id, uiInkColor(.95));
      ONE(void, snapUI.toggleLabel, "setTextColor:", id, uiInkColor(.92));
      ONE(void, snapUI.assistLabel, "setTextColor:", id, uiInkColor(.92));
      ONE(void, snapUI.edgeLabel, "setTextColor:", id, uiInkColor(.92));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();

    ONE(void, snapUI.toggle, "setState:", long, snapAreas.enabled ? 1 : 0);
    ONE(void, snapUI.assistToggle, "setState:", long, snapAreas.assist ? 1 : 0);
    ONE(void, snapUI.diagram, "setAlphaValue:", double, snapAreas.enabled ? 1. : .48);
    ONE(void, snapUI.edgeLabel, "setStringValue:", id, STR(snapZoneNames[snapUI.selected]));
    rebuildSnapActionPopup();

    for (int i = 0; i < SnapZoneCount; i++) {
        char desc[128];
        snprintf(desc, sizeof desc, "%s, %s", snapZoneNames[i], snapActionName((SnapAction)snapAreas.actions[i]));
        ONE(void, snapUI.zoneBtns[i], "setAccessibilityLabel:", id, STR(desc));
        ONE(void, snapUI.zoneBtns[i], "setToolTip:", id, STR(desc));
        ONE(void, snapUI.zoneBtns[i], "setAccessibilitySelected:", BOOL, i == (int)snapUI.selected);
    }
    ONE(void, snapUI.diagram, "setNeedsDisplay:", BOOL, YES);
}

static void setSnapAreasEnabled(bool enabled) {
    snapAreas.enabled = enabled;
    saveSnapAreasPreferences();
    updatePointerMonitor();
    refreshSnapAreas();
}

static void snapAreaClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    long tag = MSG(long, sender, "tag");
    if (tag == SnapClose) {
        closeSnapAreas();
        return;
    }
    if (tag == SnapMore) {
        showSnapMoreMenu();
        return;
    }
    if (tag == SnapToggleEnabled) {
        setSnapAreasEnabled(MSG(long, sender, "state") != 0);
        return;
    }
    if (tag == SnapToggleAssist) {
        snapAreas.assist = MSG(long, sender, "state") != 0;
        if (!snapAreas.assist)
            closeSnapAssist();
        saveSnapAreasPreferences();
        refreshSnapAreas();
        return;
    } else if (tag == SnapSelectPopup) {
        id chosen = GET(sender, "selectedItem");
        if (!chosen)
            return;
        SnapAction action = (SnapAction)MSG(long, chosen, "tag");
        if (action == SnapActCustom) {
            if (snapAreas.actions[snapUI.selected] != SnapActCustom &&
                snapAreas.actions[snapUI.selected] != SnapActNone)
                snapAreas.custom[snapUI.selected] =
                    snapActionRatio((SnapAction)snapAreas.actions[snapUI.selected], snapAreas.custom[snapUI.selected]);
            customSnapSize(snapUI.selected);
        } else if (action >= 0 && action < SnapActCount) {
            snapAreas.actions[snapUI.selected] = (uint8_t)action;
            saveSnapAreasPreferences();
        }
    } else if (tag == SnapToggleHaptics) {
        snapAreas.haptics = !snapAreas.haptics;
        saveSnapAreasPreferences();
    } else if (tag == SnapToggleAnimate) {
        snapAreas.animate = !snapAreas.animate;
        saveSnapAreasPreferences();
    } else if (tag == SnapResetDefaults) {
        snapAreasDefaults(&snapAreas);
        saveSnapAreasPreferences();
        updatePointerMonitor();
    } else if (tag >= SnapZoneBtnBase && tag < SnapZoneBtnBase + SnapZoneCount) {
        snapUI.selected = (SnapZone)(tag - SnapZoneBtnBase);
    } else if (tag >= SnapModBase && tag < SnapModBase + 5) {
        static const unsigned masks[] = {0, shiftKey, optionKey, controlKey, cmdKey};
        snapAreas.modifier = masks[tag - SnapModBase];
        saveSnapAreasPreferences();
    } else if (tag >= SnapDistBase) {
        int px = (int)(tag - SnapDistBase);
        if (px == 6 || px == 12 || px == 24) {
            snapAreas.distance = px;
            saveSnapAreasPreferences();
        }
    }
    refreshSnapAreas();
}

static bool snapAreaKey(unsigned code, unsigned long flags) {
    if (code == kVK_Escape) {
        closeSnapAreas();
        return true;
    }
    if (code == kVK_Tab) {
        bool rev = (flags & (1UL << 17)) != 0;
        snapUI.selected = (SnapZone)((snapUI.selected + (rev ? SnapZoneCount - 1 : 1)) % SnapZoneCount);
        refreshSnapAreas();
        return true;
    }
    static const SnapZone grid[3][3] = {
        {SnapTopLeft, SnapTop, SnapTopRight},
        {SnapLeft, SnapLeft, SnapRight},
        {SnapBottomLeft, SnapBottom, SnapBottomRight},
    };
    int r = snapUI.selected <= SnapTopRight ? 0 : snapUI.selected <= SnapRight ? 1 : 2;
    int c = (snapUI.selected == SnapTopLeft || snapUI.selected == SnapLeft || snapUI.selected == SnapBottomLeft) ? 0
            : (snapUI.selected == SnapTop || snapUI.selected == SnapBottom)                                      ? 1
                                                                                                                 : 2;
    if (code == kVK_LeftArrow || code == kVK_RightArrow || code == kVK_UpArrow || code == kVK_DownArrow) {
        if (code == kVK_LeftArrow && c > 0)
            c = (r == 1 && c == 2) ? 0 : c - 1;
        else if (code == kVK_RightArrow && c < 2)
            c = (r == 1 && c == 0) ? 2 : c + 1;
        else if (code == kVK_UpArrow && r > 0)
            r = (c == 1 && r == 2) ? 0 : r - 1;
        else if (code == kVK_DownArrow && r < 2)
            r = (c == 1 && r == 0) ? 2 : r + 1;
        snapUI.selected = grid[r][c];
        refreshSnapAreas();
        return true;
    }
    if (code == kVK_Space || code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        MSG(void, snapUI.actionPopup, "performClick:");
        return true;
    }
    return false;
}

static void showSnapAreas(void) {
    closeThrowSettings();
    closeLibrary();
    closeSnapAreas();
    Class cls = CLS("OrbitSnapAreasActions");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSObject"), "OrbitSnapAreasActions", 0);
        class_addMethod(cls, sel_registerName("snapAreaClick:"), (IMP)snapAreaClick, "v@:@");
        objc_registerClassPair(cls);
    }
    Class viewCls = CLS("OrbitSnapDiagramView");
    if (!viewCls) {
        viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitSnapDiagramView", 0);
        class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)snapDiagramDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        objc_registerClassPair(viewCls);
    }
    snapUI.target = GET(cls, "new");
    CGRect area = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    double w = SnapPanelW, h = SnapPanelH;
    CGRect box =
        CGRectMake(round(CGRectGetMidX(area) - w / 2.),
                   fmax(area.origin.y + 8., round(CGRectGetMidY(area) - h / 2. + area.size.height * .04)), w, h);
    snapUI.chrome = makeOrbitSurface(CGRectMake(0, 0, w, h));
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(snapUI.chrome.panel, sel_registerName("setFrame:display:"), box,
                                                    NO);
    id fx = snapUI.chrome.fxView;

    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, orbitMarkImage(18., true));
    ONE(void, mark, "setImageScaling:", long, 3);
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(16, h - 32, 18, 18));
    ONE(void, fx, "addSubview:", id, mark);

    snapUI.titleLabel = panelLabel(fx, STR("Snap Areas"), CGRectMake(44, h - 34, 180, 22), uiInkColor(.95), 15);
    ONE(void, snapUI.titleLabel, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        15., .20));

    snapUI.moreBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("ellipsis", "More Options", 13., .25), snapUI.target, sel_registerName("snapAreaClick:"));
    ONE(void, snapUI.moreBtn, "setTag:", long, SnapMore);
    ONE(void, snapUI.moreBtn, "setBordered:", BOOL, NO);
    ONE(void, snapUI.moreBtn, "setFrame:", CGRect, CGRectMake(w - 64, h - 35, 24, 24));
    ONE(void, snapUI.moreBtn, "setToolTip:", id, STR("More Options"));
    ONE(void, fx, "addSubview:", id, snapUI.moreBtn);

    id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("xmark", "Close", 11.5, .25), snapUI.target, sel_registerName("snapAreaClick:"));
    ONE(void, closeBtn, "setTag:", long, SnapClose);
    ONE(void, closeBtn, "setBordered:", BOOL, NO);
    ONE(void, closeBtn, "setFrame:", CGRect, CGRectMake(w - 34, h - 35, 24, 24));
    ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
    ONE(void, fx, "addSubview:", id, closeBtn);
    snapUI.chrome.closeBtn = closeBtn;

    snapUI.headerSep =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(14, h - SnapHeaderH, w - 28, 1));
    ONE(void, snapUI.headerSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, snapUI.headerSep);
    MSG(void, snapUI.headerSep, "release");

    snapUI.toggleLabel = panelLabel(fx, STR("Snap by dragging"), CGRectMake(18, h - 79, 200, 22), uiInkColor(.92), 14);
    Class switchCls = CLS("NSSwitch");
    snapUI.toggle = GET(switchCls ? switchCls : CLS("NSButton"), "new");
    ONE(void, snapUI.toggle, "setFrame:", CGRect, CGRectMake(w - 56, h - 80, 38, 22));
    if (switchCls)
        ONE(void, snapUI.toggle, "setControlSize:", long, 1);
    else
        ONE(void, snapUI.toggle, "setButtonType:", long, 3);
    ONE(void, snapUI.toggle, "setTag:", long, SnapToggleEnabled);
    ONE(void, snapUI.toggle, "setTarget:", id, snapUI.target);
    ONE(void, snapUI.toggle, "setAction:", SEL, sel_registerName("snapAreaClick:"));
    ONE(void, snapUI.toggle, "setAccessibilityLabel:", id, STR("Snap by dragging"));
    ONE(void, fx, "addSubview:", id, snapUI.toggle);
    MSG(void, snapUI.toggle, "release");

    snapUI.assistLabel = panelLabel(fx, STR("Snap Assist"), CGRectMake(18, h - 113, 200, 22), uiInkColor(.92), 14);
    snapUI.assistToggle = GET(switchCls ? switchCls : CLS("NSButton"), "new");
    ONE(void, snapUI.assistToggle, "setFrame:", CGRect, CGRectMake(w - 56, h - 114, 38, 22));
    if (switchCls)
        ONE(void, snapUI.assistToggle, "setControlSize:", long, 1);
    else
        ONE(void, snapUI.assistToggle, "setButtonType:", long, 3);
    ONE(void, snapUI.assistToggle, "setTag:", long, SnapToggleAssist);
    ONE(void, snapUI.assistToggle, "setTarget:", id, snapUI.target);
    ONE(void, snapUI.assistToggle, "setAction:", SEL, sel_registerName("snapAreaClick:"));
    ONE(void, snapUI.assistToggle, "setAccessibilityLabel:", id, STR("Snap Assist"));
    ONE(void, fx, "addSubview:", id, snapUI.assistToggle);
    MSG(void, snapUI.assistToggle, "release");

    snapUI.diagram =
        ONE(id, GET((id)viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, SnapFootH, w, SnapDiagramH));
    ONE(void, fx, "addSubview:", id, snapUI.diagram);
    MSG(void, snapUI.diagram, "release");

    for (int i = 0; i < SnapZoneCount; i++) {
        CGRect pill = snapZonePillRect((SnapZone)i);
        id hit = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
            (id)CLS("NSButton"), sel_registerName("buttonWithTitle:target:action:"), STR(""), snapUI.target,
            sel_registerName("snapAreaClick:"));
        ONE(void, hit, "setTag:", long, SnapZoneBtnBase + i);
        ONE(void, hit, "setFrame:", CGRect, pill);
        ONE(void, hit, "setBordered:", BOOL, NO);
        ONE(void, hit, "setTransparent:", BOOL, YES);
        ONE(void, snapUI.diagram, "addSubview:", id, hit);
        snapUI.zoneBtns[i] = hit;
    }

    snapUI.footSep =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(14, SnapFootH, w - 28, 1));
    ONE(void, snapUI.footSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, snapUI.footSep);
    MSG(void, snapUI.footSep, "release");

    snapUI.edgeLabel = panelLabel(fx, STR(""), CGRectMake(18, 16, 154, 22), uiInkColor(.92), 14);

    snapUI.actionPopup = ((id (*)(id, SEL, CGRect, BOOL))objc_msgSend)(GET(CLS("NSPopUpButton"), "alloc"),
                                                                       sel_registerName("initWithFrame:pullsDown:"),
                                                                       CGRectMake(w - 188, 13, 174, 28), NO);
    ONE(void, snapUI.actionPopup, "setBordered:", BOOL, NO);
    ONE(void, snapUI.actionPopup, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 14.));
    ONE(void, snapUI.actionPopup, "setAlignment:", long, 2);
    ONE(void, snapUI.actionPopup, "setTag:", long, SnapSelectPopup);
    ONE(void, snapUI.actionPopup, "setTarget:", id, snapUI.target);
    ONE(void, snapUI.actionPopup, "setAction:", SEL, sel_registerName("snapAreaClick:"));
    ONE(void, snapUI.actionPopup, "setAccessibilityLabel:", id, STR("Assigned snap action"));
    ONE(void, fx, "addSubview:", id, snapUI.actionPopup);
    MSG(void, snapUI.actionPopup, "release");

    refreshSnapAreas();
    ONE(void, snapUI.chrome.panel, "makeKeyAndOrderFront:", id, NULL);
    snapUI.monitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 10) | (1ULL << 5), ^id(id ev) {
          if (GET(ev, "window") != snapUI.chrome.panel)
              return ev;
          unsigned long type = MSG(unsigned long, ev, "type");
          if (type == 5) { // NSMouseMoved
              CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
                  snapUI.diagram, sel_registerName("convertPoint:fromView:"), MSG(CGPoint, ev, "locationInWindow"),
                  NULL);
              int hit = -1;
              for (int i = 0; i < SnapZoneCount; i++)
                  if (CGRectContainsPoint(snapZonePillRect((SnapZone)i), pt)) {
                      hit = i;
                      break;
                  }
              if (hit != snapUI.hovered) {
                  snapUI.hovered = hit;
                  ONE(void, snapUI.diagram, "setNeedsDisplay:", BOOL, YES);
              }
              return ev;
          }
          return snapAreaKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags")) ? NULL : ev;
        });
    snapUI.outside = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (!GET(app, "modalWindow"))
              closeSnapAreas();
        });
}

static void openSnapAreas(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    if (!snappingEnabled || sessionLocked || quitting)
        return;
    if (snapUI.chrome.panel) {
        closeSnapAreas();
        return;
    }
    showSnapAreas();
}
