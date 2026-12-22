#pragma once

static id timerControl(id view, id target, const char *type, int tag, CGRect frame) {
    id control = ONE(id, GET(CLS(type), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, control, "setTag:", long, tag);
    ONE(void, control, "setTarget:", id, target);
    ONE(void, control, "setAction:", SEL, sel_registerName("pomodoro:"));
    ONE(void, view, "addSubview:", id, control);
    MSG(void, control, "release");
    return control;
}
static id timerFontWeighted(double size, double weight) {
    return ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedDigitSystemFontOfSize:weight:"), size, weight);
}
static id timerFont(double size) { return timerFontWeighted(size, .23); }
static int timerMaximum(int key) { return key < BreakInterval ? 90 : key == BreakInterval ? 10 : 1; }
// Inactive menu bar panels desaturate native switches. Tint the track beneath the thumb.
static void updateTimerSwitch(id toggle, int key) { ONE(void, toggle, "setState:", long, pomo.settings[key]); }
enum { TimerField = 100, TimerMinus = 110, TimerPlus = 120 };
static id timerSetting(int base, int key) { return ONE(id, pomo.settingsView, "viewWithTag:", long, base + key); }
static void layoutTimerValue(int key) {
    id field = timerSetting(TimerField, key);
    id unit = pomo.units[key];
    if (!field || !unit)
        return;
    char buf[16];
    snprintf(buf, sizeof buf, "%d", pomo.settings[key]);
    id numFont = timerFontWeighted(12., .15);
    id unitFont = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"), 12., .10);
    id numAttrs = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObject:forKey:"), numFont, NSFontAttributeName);
    id unitAttrs = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObject:forKey:"), unitFont, NSFontAttributeName);
    const char *unitText = key == BreakInterval ? (pomo.settings[key] == 1 ? "session" : "sessions") : "min";
    double numW = ceil(ONE(CGSize, STR(buf), "sizeWithAttributes:", id, numAttrs).width);
    double unitW = ceil(ONE(CGSize, STR(unitText), "sizeWithAttributes:", id, unitAttrs).width);
    double gap = 3.;
    double total = numW + gap + unitW;
    double capsuleW = 126.;
    double fieldW = numW + 4.;
    double startX = round((capsuleW - total) * 0.5) - 2.;
    if (startX < 22.)
        startX = 22.;
    ONE(void, field, "setFrame:", CGRect, CGRectMake(startX, 3, fieldW, 16));
    ONE(void, unit, "setFrame:", CGRect, CGRectMake(startX + fieldW + gap - 2., 3, unitW + 4., 16));
}
static void refreshTimerNumber(int key) {
    int n = pomo.settings[key];
    ONE(void, timerSetting(TimerField, key), "setIntegerValue:", long, n);
    ONE(void, timerSetting(TimerMinus, key), "setEnabled:", BOOL, n > 1);
    ONE(void, timerSetting(TimerPlus, key), "setEnabled:", BOOL, n < timerMaximum(key));
    if (pomo.units[key])
        ONE(void, pomo.units[key], "setStringValue:", id,
            STR(key == BreakInterval ? (n == 1 ? "session" : "sessions") : "min"));
    layoutTimerValue(key);
}
static void buildTimerStepper(id view, id target, int key, double y) {
    double capsuleW = 126.;
    id capsule = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                     CGRectMake(TimerWidth - 18 - capsuleW, y, capsuleW, 22));
    ONE(void, capsule, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(capsule, "layer"), "setCornerRadius:", double, 11.);
    ONE(void, view, "addSubview:", id, capsule);
    MSG(void, capsule, "release");
    pomo.capsules[key] = capsule;
    for (int side = 0; side < 2; side++) {
        id button = timerControl(capsule, target, "NSButton", (side ? TimerPlus : TimerMinus) + key,
                                 CGRectMake(side ? capsuleW - 24 : 0, 0, 24, 22));
        ONE(void, button, "setBordered:", BOOL, NO);
        ONE(void, button, "setImagePosition:", long, 1);
        char description[64];
        snprintf(description, sizeof description, "%s %s", side ? "Increase" : "Decrease", timerNames[key]);
        timerSymbol(button, side ? "plus" : "minus", description, 10., .1);
        ONE(void, button, "setContinuous:", BOOL, YES);
        ((void (*)(id, SEL, float, float))objc_msgSend)(button, sel_registerName("setPeriodicDelay:interval:"), .4f,
                                                        .12f);
    }
    id field = timerControl(capsule, target, "NSTextField", TimerField + key, CGRectMake(26, 3, 28, 16));
    ONE(void, field, "setEditable:", BOOL, YES);
    ONE(void, field, "setBordered:", BOOL, NO);
    ONE(void, field, "setDrawsBackground:", BOOL, NO);
    ONE(void, field, "setAlignment:", long, 2); // Right align digits next to unit
    ONE(void, field, "setFont:", id, timerFontWeighted(12., .15));
    ONE(void, field, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, field, "setAccessibilityLabel:", id, STR(timerNames[key]));
    ONE(void, GET(field, "cell"), "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, GET(field, "cell"), "setSendsActionOnEndEditing:", BOOL, YES);
    id unit = panelLabel(capsule, STR(key == BreakInterval ? "sessions" : "min"), CGRectMake(56, 3, 36, 16),
                         uiInkColor(0.88), 12);
    ONE(void, unit, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        12., .10));
    pomo.units[key] = unit;
    refreshTimerNumber(key);
}
static void buildTimerSettings(id view, id target) {
    id topSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                    CGRectMake(16, SettingsHeight - 1, TimerWidth - 32, 1));
    ONE(void, topSep, "setWantsLayer:", BOOL, YES);
    ONE(void, view, "addSubview:", id, topSep);
    MSG(void, topSep, "release");
    pomo.topSep = topSep;

    double stepperYs[] = {152, 124, 96, 68};
    double toggleYs[] = {32, 8};
    for (int i = 0; i <= TimerSound; i++) {
        double y = i < AutoBreak ? stepperYs[i] : toggleYs[i - AutoBreak];
        panelLabel(view, STR(timerNames[i]), CGRectMake(18, y + (i >= AutoBreak ? 1 : 2), 145, 18), uiInkColor(0.90),
                   13);
        if (i >= AutoBreak) {
            id toggle = timerControl(view, target, "NSSwitch", i, CGRectMake(TimerWidth - 52, y, 34, 20));
            ONE(void, toggle, "setControlSize:", long, 2); // NSControlSizeMini
            MSG(void, toggle, "sizeToFit");
            CGSize size = rect(toggle, "frame").size;
            double tx = TimerWidth - 18 - size.width;
            double ty = round(y + 10 - size.height / 2);
            ONE(void, toggle, "setFrame:", CGRect, CGRectMake(tx, ty, size.width, size.height));
            updateTimerSwitch(toggle, i);
            ONE(void, toggle, "setAccessibilityLabel:", id, STR(timerNames[i]));
            continue;
        }
        buildTimerStepper(view, target, i, y);
    }
    id midSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(16, 58, TimerWidth - 32, 1));
    ONE(void, midSep, "setWantsLayer:", BOOL, YES);
    ONE(void, view, "addSubview:", id, midSep);
    MSG(void, midSep, "release");
    pomo.midSep = midSep;
}
static void timerAppearanceChanged(id self, SEL cmd) {
    (void)cmd;
    struct {
        id receiver;
        Class super_class;
    } sup = {self, class_getSuperclass(object_getClass(self))};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("viewDidChangeEffectiveAppearance"));
    refreshTimerAppearance();
}
static void buildTimerToolbar(id target) {
    (void)target;
    CGRect frame = CGRectMake(0, 0, TimerWidth, TimerHeight);
    OrbitPanel surface = makeOrbitSurface(frame);
    pomo.popover = surface.panel;
    pomo.fxView = surface.fxView;
    ONE(void, GET(pomo.fxView, "layer"), "setCornerRadius:", double, TimerRadius);

    Class hostCls = CLS("OrbitPomodoroHostView");
    if (!hostCls) {
        hostCls = objc_allocateClassPair(CLS("NSView"), "OrbitPomodoroHostView", 0);
        class_addMethod(hostCls, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)timerAppearanceChanged,
                        "v@:");
        objc_registerClassPair(hostCls);
    }
    id host = ONE(id, GET((id)hostCls, "alloc"), "initWithFrame:", CGRect, rect(pomo.fxView, "bounds"));
    ONE(void, host, "setAutoresizingMask:", unsigned long, 18); // Flex width & height
    ONE(void, pomo.fxView, "addSubview:", id, host);
    MSG(void, host, "release");

    id bar = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, rect(host, "bounds"));
    ONE(void, bar, "setAutoresizingMask:", unsigned long, 8); // Flexible bottom margin
    ONE(void, host, "addSubview:", id, bar);
    MSG(void, bar, "release");
    pomo.bar = bar;

    pomo.time = panelLabel(bar, STR(""), CGRectMake(18, 10, 56, 24), uiInkColor(0.94), 17.);
    ONE(void, pomo.time, "setFont:", id, timerFontWeighted(17., .23));

    pomo.modePicker = timerControl(bar, target, "NSPopUpButton", TimerMode, CGRectMake(78, 9, 106, 26));
    ONE(void, pomo.modePicker, "setPullsDown:", BOOL, YES);
    ONE(void, pomo.modePicker, "addItemWithTitle:", id, STR(""));
    ONE(void, pomo.modePicker, "setBordered:", BOOL, NO);
    ONE(void, GET(pomo.modePicker, "cell"), "setArrowPosition:", long, 0); // Hide native far-right arrow
    ONE(void, pomo.modePicker, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13.));
    ONE(void, pomo.modePicker, "setAccessibilityLabel:", id, STR("Timer mode"));
    for (int i = 0; i <= LongBreak; i++)
        ONE(void, pomo.modePicker, "addItemWithTitle:", id, STR(timerNames[i]));

    id chevImg = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"),
        STR("chevron.down"), NULL);
    id chevCfg = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), 9.5, .2);
    chevImg = ONE(id, chevImg, "imageWithSymbolConfiguration:", id, chevCfg);
    id chev = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, chevImg);
    ONE(void, bar, "addSubview:", id, chev);
    pomo.modeChevron = chev;

    id barDiv = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(190, 13, 1, 18));
    ONE(void, barDiv, "setWantsLayer:", BOOL, YES);
    ONE(void, bar, "addSubview:", id, barDiv);
    MSG(void, barDiv, "release");
    pomo.barDiv = barDiv;

    const double xs[3] = {200, 234, 266};
    for (int tag = TimerPlay; tag <= TimerSettings; tag++) {
        id button = timerControl(bar, target, "NSButton", tag, CGRectMake(xs[tag - TimerPlay], 8, 28, 28));
        ONE(void, button, "setBordered:", BOOL, NO);
        ONE(void, button, "setWantsLayer:", BOOL, YES);
        ONE(void, GET(button, "layer"), "setCornerRadius:", double, 14.);
        ONE(void, GET(button, "layer"), "setMasksToBounds:", BOOL, YES);
        ONE(void, button, "setImagePosition:", long, 1);
        if (tag == TimerPlay) {
            pomo.play = button;
            timerSymbol(button, "play.fill", "Play", 12., .23);
        } else if (tag == TimerReset) {
            pomo.reset = button;
            timerSymbol(button, "arrow.counterclockwise", "Reset", 13.5, -.4);
        } else {
            pomo.settingsBtn = button;
            timerSymbol(button, "gearshape", "Settings", 14., -.4);
        }
    }
    refreshTimerAppearance();
}
