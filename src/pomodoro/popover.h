#pragma once

static void finishTimerEditing(void) {
    id window = GET(pomo.settingsView, "window");
    if (window && ONE(BOOL, GET(window, "firstResponder"), "isKindOfClass:", Class, CLS("NSTextView")))
        ONE(BOOL, window, "makeFirstResponder:", id, NULL);
}
static void releaseTimerToolbar(void) {
    ++pomo.transition;
    if (pomo.outsideMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pomo.outsideMonitor);
    pomo.outsideMonitor = NULL;
    if (pomo.keyMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pomo.keyMonitor);
    pomo.keyMonitor = NULL;
    id panel = pomo.popover;
    for (int i = 0; i < 4; i++)
        pomo.capsules[i] = pomo.units[i] = NULL;
    pomo.popover = pomo.fxView = pomo.bar = pomo.barDiv = pomo.topSep = pomo.midSep = NULL;
    pomo.time = pomo.modePicker = pomo.modeChevron = pomo.play = pomo.reset = pomo.settingsBtn = pomo.settingsView =
        NULL;
    pomo.expanded = false;
    if (panel) {
        ONE(void, panel, "orderOut:", id, NULL);
        MSG(void, panel, "autorelease");
    }
    if (pomo.settings[TimerVisible] && (managementDisabled || indicatorTitle[0]))
        showTimerValue();
}
static void dismissTimerPopover(void) {
    if (!pomo.popover)
        return;
    finishTimerEditing();
    releaseTimerToolbar();
}
static void timerWillClose(id self, SEL action, id note) {
    (void)self;
    (void)action;
    if (GET(note, "object") == pomo.popover)
        finishTimerEditing();
}
static void timerClosed(id self, SEL action, id note) {
    (void)self;
    (void)action;
    if (GET(note, "object") == pomo.popover)
        releaseTimerToolbar();
}
static void setTimerPanelHeight(double height, double radius) {
    if (!pomo.popover)
        return;
    CGRect frame = rect(pomo.popover, "frame");
    double top = pomo.topY > 0 ? pomo.topY : CGRectGetMaxY(frame);
    frame.origin.y = round(top - height);
    frame.size.width = TimerWidth;
    frame.size.height = round(height);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(pomo.popover, sel_registerName("setFrame:display:"), frame, YES);
    ONE(void, pomo.fxView, "setFrame:", CGRect, CGRectMake(0, 0, TimerWidth, frame.size.height));
    ONE(void, GET(pomo.fxView, "layer"), "setCornerRadius:", double, radius);
}
static void expandTimer(id target, bool expand) {
    if (!expand)
        finishTimerEditing();
    id host = GET(pomo.bar, "superview");
    if (expand && !pomo.settingsView) {
        // Anchor settings cleanly beneath the top bar while keeping bar pinned at top.
        CGRect bounds = CGRectMake(0, 0, TimerWidth, SettingsHeight);
        pomo.settingsView = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, bounds);
        ONE(void, pomo.settingsView, "setAutoresizingMask:", unsigned long, 4); // Flexible top margin
        ONE(void, host, "addSubview:", id, pomo.settingsView);
        MSG(void, pomo.settingsView, "release");
        buildTimerSettings(pomo.settingsView, target);
    }
    pomo.expanded = expand;
    refreshTimerAppearance();
    unsigned transition = ++pomo.transition;
    double from = rect(pomo.popover, "frame").size.height;
    double to = TimerHeight + (expand ? SettingsHeight : 0);
    double fromR = expand ? TimerRadius : TimerExpandedRadius;
    double toR = expand ? TimerExpandedRadius : TimerRadius;
    if (expand)
        ONE(void, pomo.settingsView, "setHidden:", BOOL, NO);
    bool animate = from != to && timerShown() && uiMotionEnabled();
    if (!animate) {
        setTimerPanelHeight(to, toR);
        ONE(void, pomo.settingsView, "setHidden:", BOOL, !expand);
        return;
    }
    for (int step = 1; step <= 9; step++) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, step * 150LL * NSEC_PER_MSEC / 9), dispatch_get_main_queue(), ^{
          if (transition != pomo.transition)
              return;
          double t = step / 9.;
          double eased = t * t * (3 - 2 * t);
          setTimerPanelHeight(from + (to - from) * eased, fromR + (toR - fromR) * eased);
          if (step == 9 && !expand)
              ONE(void, pomo.settingsView, "setHidden:", BOOL, YES);
        });
    }
}
static void closePomodoro(void) {
    if (pomo.clickMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pomo.clickMonitor);
    pomo.clickMonitor = NULL;
    pausePomodoro();
    dismissTimerPopover();
    countdown[0] = 0;
}
