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
static id timerFont(double size) {
    return ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedDigitSystemFontOfSize:weight:"), size, .23);
}
static int timerMaximum(int key) { return key < BreakInterval ? 90 : key == BreakInterval ? 10 : 1; }
// Inactive menu bar popovers desaturate native switches. Tint the track beneath the thumb.
static void updateTimerSwitch(id toggle, int key) {
    id track = pomo.tracks[key - AutoBreak];
    ONE(void, track, "setFillColor:", id,
        GET(CLS("NSColor"), pomo.settings[key] ? "systemBlueColor" : "systemGrayColor"));
    ONE(void, toggle, "setState:", long, pomo.settings[key]);
}
enum { TimerField = 100, TimerMinus = 110, TimerPlus = 120 };
static id timerSetting(int base, int key) { return ONE(id, pomo.settingsView, "viewWithTag:", long, base + key); }
static void refreshTimerNumber(int key) {
    int n = pomo.settings[key];
    ONE(void, timerSetting(TimerField, key), "setIntegerValue:", long, n);
    ONE(void, timerSetting(TimerMinus, key), "setEnabled:", BOOL, n > 1);
    ONE(void, timerSetting(TimerPlus, key), "setEnabled:", BOOL, n < timerMaximum(key));
}
static void buildTimerStepper(id view, id target, int key, double y) {
    double center = TimerWidth - 51;
    for (int side = 0; side < 2; side++) {
        id button = timerControl(view, target, "NSButton", (side ? TimerPlus : TimerMinus) + key,
                                 CGRectMake(center - 38 + 52 * side, y, 24, 24));
        ONE(void, button, "setBezelStyle:", long, 13); // Recessed
        ONE(void, button, "setShowsBorderOnlyWhileMouseInside:", BOOL, YES);
        ONE(void, button, "setImagePosition:", long, 1);
        char description[64];
        snprintf(description, sizeof description, "%s %s", side ? "Increase" : "Decrease", timerNames[key]);
        timerSymbol(button, side ? "plus" : "minus", description);
        ONE(void, button, "setContinuous:", BOOL, YES);
        ((void (*)(id, SEL, float, float))objc_msgSend)(button, sel_registerName("setPeriodicDelay:interval:"), .4f,
                                                        .12f);
    }
    id field = timerControl(view, target, "NSTextField", TimerField + key, CGRectMake(center - 14, y + 2, 28, 20));
    ONE(void, field, "setEditable:", BOOL, YES);
    ONE(void, field, "setBordered:", BOOL, NO);
    ONE(void, field, "setDrawsBackground:", BOOL, NO);
    ONE(void, field, "setAlignment:", long, 1);
    ONE(void, field, "setFont:", id, timerFont(13));
    ONE(void, field, "setTextColor:", id, timerAccent(false));
    ONE(void, field, "setAccessibilityLabel:", id, STR(timerNames[key]));
    ONE(void, GET(field, "cell"), "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, GET(field, "cell"), "setSendsActionOnEndEditing:", BOOL, YES);
    refreshTimerNumber(key);
}
static void buildTimerSettings(id view, id target) {
    for (int i = 0; i <= TimerSound; i++) {
        double y = 143 - 25 * i - (i >= AutoBreak ? 8 : 0);
        id label = panelLabel(view, STR(timerNames[i]), CGRectMake(14, y + (i >= AutoBreak ? -1 : 3), 145, 19),
                              GET(CLS("NSColor"), "labelColor"), 13);
        if (i < BreakInterval) {
            double width = ceil(MSG(CGSize, GET(label, "cell"), "cellSize").width);
            ONE(void, label, "setFrameSize:", CGSize, CGSizeMake(width, 19));
            panelLabel(view, STR("(min)"), CGRectMake(14 + width, y + 4, 40, 17),
                       GET(CLS("NSColor"), "secondaryLabelColor"), 11);
        }
        if (i >= AutoBreak) {
            id track = ONE(id, GET(CLS("NSBox"), "alloc"), "initWithFrame:", CGRect,
                           CGRectMake(TimerWidth - 54, y + 1, 36, 16));
            ONE(void, track, "setBoxType:", long, 4);
            ONE(void, track, "setBorderWidth:", double, 0);
            ONE(void, track, "setCornerRadius:", double, 8);
            pomo.tracks[i - AutoBreak] = track;
            ONE(void, view, "addSubview:", id, track);
            MSG(void, track, "release");
            id toggle = timerControl(view, target, "NSSwitch", i, CGRectMake(TimerWidth - 48, y, 34, 24));
            ONE(void, toggle, "setControlSize:", long, 2); // NSControlSizeMini
            MSG(void, toggle, "sizeToFit");
            CGSize size = rect(toggle, "frame").size;
            ONE(void, toggle, "setFrameOrigin:", CGPoint,
                CGPointMake(TimerWidth - 9 - size.width, round(y + 9 - size.height / 2)));
            updateTimerSwitch(toggle, i);
            ONE(void, toggle, "setAccessibilityLabel:", id, STR(timerNames[i]));
            continue;
        }
        buildTimerStepper(view, target, i, y);
    }
    uiDivider(view, CGRectMake(14, 61, TimerWidth - 28, 1));
}
static void buildTimerToolbar(id target) {
    pomo.popover = GET(CLS("NSPopover"), "new");
    ONE(void, pomo.popover, "setDelegate:", id, target);
    ONE(void, pomo.popover, "setBehavior:", long, 1); // Transient
    ONE(void, pomo.popover, "setAnimates:", BOOL, NO);
    ONE(void, pomo.popover, "setAppearance:", id, GET(app, "effectiveAppearance"));
    id controller = GET(CLS("NSViewController"), "new");
    id view = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, TimerWidth, TimerHeight));
    ONE(void, controller, "setView:", id, view);
    ONE(void, pomo.popover, "setContentViewController:", id, controller);
    MSG(void, controller, "release");
    MSG(void, view, "release");
    id bar = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, rect(view, "bounds"));
    ONE(void, bar, "setAutoresizingMask:", unsigned long, 8); // Flexible bottom margin
    ONE(void, view, "addSubview:", id, bar);
    MSG(void, bar, "release");
    id icon = ONE(id, GET(CLS("NSImageView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(7, 10, 20, 20));
    timerSymbol(icon, "stopwatch", "Pomodoro");
    ONE(void, bar, "addSubview:", id, icon);
    MSG(void, icon, "release");
    pomo.time = panelLabel(bar, STR(""), CGRectMake(28, 7, 51, 22), timerColor(), 16);
    ONE(void, pomo.time, "setFont:", id, timerFont(16));
    pomo.modePicker = timerControl(bar, target, "NSPopUpButton", TimerMode, CGRectMake(79, 7, 98, 26));
    ONE(void, pomo.modePicker, "setPullsDown:", BOOL, YES);
    ONE(void, pomo.modePicker, "addItemWithTitle:", id, STR(""));
    ONE(void, pomo.modePicker, "setBordered:", BOOL, NO);
    ONE(void, pomo.modePicker, "setAccessibilityLabel:", id, STR("Timer mode"));
    for (int i = 0; i <= LongBreak; i++)
        ONE(void, pomo.modePicker, "addItemWithTitle:", id, STR(timerNames[i]));
    uiDivider(bar, CGRectMake(178, 10, 1, 20));
    for (int tag = TimerPlay; tag <= TimerSettings; tag++) {
        id button = timerControl(bar, target, "NSButton", tag, CGRectMake(182 + 27 * (tag - TimerPlay), 7, 26, 26));
        ONE(void, button, "setBezelStyle:", long, 13); // Recessed
        ONE(void, button, "setShowsBorderOnlyWhileMouseInside:", BOOL, YES);
        ONE(void, button, "setImagePosition:", long, 1);
        if (tag == TimerPlay)
            pomo.play = button;
        else if (tag == TimerReset)
            timerSymbol(button, "arrow.counterclockwise", "Reset");
        else
            timerSymbol(button, "gearshape", "Settings");
    }
}
