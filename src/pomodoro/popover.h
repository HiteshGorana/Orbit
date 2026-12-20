#pragma once

static void dismissTimerPopover(void) { MSG(void, pomo.popover, "close"); }

static void finishTimerEditing(void) {
    id window = GET(pomo.settingsView, "window");
    if (window && ONE(BOOL, GET(window, "firstResponder"), "isKindOfClass:", Class, CLS("NSTextView")))
        ONE(BOOL, window, "makeFirstResponder:", id, NULL);
}
static void timerWillClose(id self, SEL action, id note) {
    (void)self;
    (void)action;
    if (GET(note, "object") == pomo.popover)
        finishTimerEditing();
}
static void expandTimer(id target, bool expand) {
    if (!expand)
        finishTimerEditing();
    id view = GET(GET(pomo.popover, "contentViewController"), "view");
    if (expand && !pomo.settingsView) {
        // Anchor both rows to the top as the native popover reveals its content.
        CGRect bounds = CGRectMake(0, -SettingsHeight, TimerWidth, SettingsHeight);
        pomo.settingsView = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, bounds);
        ONE(void, pomo.settingsView, "setAutoresizingMask:", unsigned long, 8);
        ONE(void, view, "addSubview:", id, pomo.settingsView);
        MSG(void, pomo.settingsView, "release");
        buildTimerSettings(pomo.settingsView, target);
    }
    id gear = ONE(id, GET(pomo.play, "superview"), "viewWithTag:", long, TimerSettings);
    ONE(void, gear, "setContentTintColor:", id, expand ? timerAccent(false) : GET(CLS("NSColor"), "labelColor"));
    pomo.expanded = expand;
    unsigned transition = ++pomo.transition;
    double from = rect(view, "frame").size.height;
    double to = TimerHeight + (expand ? SettingsHeight : 0);
    if (expand)
        ONE(void, pomo.settingsView, "setHidden:", BOOL, NO);
    bool animate = from != to && MSG(BOOL, pomo.popover, "isShown") && uiMotionEnabled();
    // Resize only during the transition. A new click or dismissal cancels stale frames.
    if (!animate) {
        ONE(void, pomo.popover, "setContentSize:", CGSize, CGSizeMake(TimerWidth, to));
        ONE(void, pomo.settingsView, "setHidden:", BOOL, !expand);
        return;
    }
    for (int step = 1; step <= 9; step++) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, step * 150LL * NSEC_PER_MSEC / 9), dispatch_get_main_queue(), ^{
          if (transition != pomo.transition)
              return;
          double t = step / 9.;
          double height = round(from + (to - from) * t * t * (3 - 2 * t));
          ONE(void, pomo.popover, "setContentSize:", CGSize, CGSizeMake(TimerWidth, height));
          if (step == 9 && !expand)
              ONE(void, pomo.settingsView, "setHidden:", BOOL, YES);
        });
    }
}
static void releaseTimerToolbar(void) {
    ++pomo.transition;
    if (pomo.outsideMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pomo.outsideMonitor);
    pomo.outsideMonitor = NULL;
    ONE(void, pomo.popover, "setDelegate:", id, NULL);
    MSG(void, pomo.popover, "autorelease");
    pomo.tracks[0] = pomo.tracks[1] = NULL;
    pomo.popover = pomo.time = pomo.modePicker = pomo.play = pomo.settingsView = NULL;
}
static void timerClosed(id self, SEL action, id note) {
    (void)self;
    (void)action;
    if (GET(note, "object") == pomo.popover)
        releaseTimerToolbar();
}
static void closePomodoro(void) {
    if (pomo.clickMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pomo.clickMonitor);
    pomo.clickMonitor = NULL;
    pausePomodoro();
    MSG(void, pomo.popover, "close");
    if (pomo.popover)
        releaseTimerToolbar();
    countdown[0] = 0;
}
