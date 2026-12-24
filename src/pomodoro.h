#pragma once
#include <time.h>

enum {
    FocusTime,
    ShortBreak,
    LongBreak,
    BreakInterval,
    AutoBreak,
    TimerSound,
    TimerVisible,
    TimerMode,
    TimerPlay,
    TimerReset,
    TimerSettings
};
static const char *const timerKeys[] = {"PomodoroFocus",     "PomodoroShort", "PomodoroLong",   "PomodoroInterval",
                                        "PomodoroAutoBreak", "PomodoroSound", "PomodoroVisible"};
static const char *const timerNames[] = {"Focus", "Short break", "Long break", "Long break after", "Auto-start breaks",
                                         "Sound"};
static const int timerDefaults[] = {25, 5, 15, 4, 0, 1, 0};
static struct {
    int settings[7], mode, completed;
    uint64_t remaining, deadline;
    dispatch_source_t source;
    id capsules[4], units[4];
    id popover, fxView, bar, barDiv, topSep, midSep, time, modePicker, modeChevron, play, reset, settingsBtn,
        settingsView;
    id clickMonitor, outsideMonitor, keyMonitor;
    unsigned generation, repeats, transition;
    double topY;
    bool expanded;
    long repeatTag;
} pomo;

static uint64_t timerNow(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC); }
static bool timerShown(void) { return pomo.popover && MSG(BOOL, pomo.popover, "isVisible"); }
static bool timerIsIdle(void) {
    return !pomo.source && pomo.remaining >= (uint64_t)pomo.settings[pomo.mode] * 60ULL * NSEC_PER_SEC;
}
static bool timerShouldShowCountdown(void) { return pomo.settings[TimerVisible] && (!timerIsIdle() || timerShown()); }
static void pausePomodoro(void) {
    if (pomo.source) {
        dispatch_source_cancel(pomo.source);
        dispatch_release(pomo.source);
        pomo.source = NULL;
    }
    pomo.deadline = 0;
}
static void resetPomodoro(int mode) {
    pausePomodoro();
    pomo.mode = mode;
    pomo.remaining = pomo.settings[mode] * 60ULL * NSEC_PER_SEC;
}
extern id const NSFontAttributeName, NSForegroundColorAttributeName;
enum { TimerWidth = 310, TimerHeight = 44, SettingsHeight = 186, TimerRadius = 22, TimerExpandedRadius = 16 };
static id timerAccent(bool green) {
    static id accents[2];
    if (!accents[green]) {
        accents[green] = ((id (*)(id, SEL, id, id (^)(id)))objc_msgSend)(
            (id)CLS("NSColor"), sel_registerName("colorWithName:dynamicProvider:"), NULL, ^id(id appearance) {
              __block id color;
              ((void (*)(id, SEL, void (^)(void)))objc_msgSend)(
                  appearance, sel_registerName("performAsCurrentDrawingAppearance:"), ^{
                    color = GET(CLS("NSColor"), green ? "systemGreenColor" : "systemBlueColor");
                  });
              return color;
            });
        MSG(void, accents[green], "retain");
    }
    return accents[green];
}
static id timerColor(void) { return GET(CLS("NSColor"), "labelColor"); }
static void timerSymbol(id button, const char *name, const char *description, double size, double weight) {
    id image = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR(name),
        STR(description));
    id config = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), size, weight);
    image = ONE(id, image, "imageWithSymbolConfiguration:", id, config);
    ONE(void, button, "setImage:", id, image);
    ONE(void, button, "setContentTintColor:", id, uiInkColor(0.90));
    ONE(void, button, "setAccessibilityLabel:", id, STR(description));
    ONE(void, button, "setToolTip:", id, STR(description));
}
static void refreshTimerAppearance(void) {
    if (!pomo.popover || !pomo.fxView)
        return;
    id appearance = GET(pomo.popover, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(pomo.fxView, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.12), "CGColor"));
      if (pomo.barDiv)
          ONE(void, GET(pomo.barDiv, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.16), "CGColor"));
      if (pomo.topSep)
          ONE(void, GET(pomo.topSep, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      if (pomo.midSep)
          ONE(void, GET(pomo.midSep, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      if (pomo.time)
          ONE(void, pomo.time, "setTextColor:", id, uiInkColor(0.94));
      if (pomo.play) {
          ONE(void, GET(pomo.play, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.16), "CGColor"));
          ONE(void, pomo.play, "setContentTintColor:", id, uiInkColor(0.94));
      }
      if (pomo.reset)
          ONE(void, pomo.reset, "setContentTintColor:", id, uiInkColor(0.84));
      if (pomo.settingsBtn) {
          ONE(void, GET(pomo.settingsBtn, "layer"), "setBackgroundColor:", CGColorRef,
              pomo.expanded ? MSG(CGColorRef, uiInkColor(0.16), "CGColor")
                            : MSG(CGColorRef, GET(CLS("NSColor"), "clearColor"), "CGColor"));
          ONE(void, pomo.settingsBtn, "setContentTintColor:", id, uiInkColor(pomo.expanded ? 0.96 : 0.84));
      }
      if (pomo.modePicker)
          ONE(void, pomo.modePicker, "setContentTintColor:", id, uiInkColor(0.88));
      if (pomo.modeChevron)
          ONE(void, pomo.modeChevron, "setContentTintColor:", id, uiInkColor(0.70));
      for (int i = 0; i < 4; i++) {
          if (pomo.capsules[i])
              ONE(void, GET(pomo.capsules[i], "layer"), "setBackgroundColor:", CGColorRef,
                  MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
          if (pomo.units[i])
              ONE(void, pomo.units[i], "setTextColor:", id, uiInkColor(0.88));
      }
      if (pomo.settingsView) {
          for (int i = 0; i < 4; i++) {
              id field = ONE(id, pomo.settingsView, "viewWithTag:", long, 100 + i);
              id minus = ONE(id, pomo.settingsView, "viewWithTag:", long, 110 + i);
              id plus = ONE(id, pomo.settingsView, "viewWithTag:", long, 120 + i);
              if (field)
                  ONE(void, field, "setTextColor:", id, uiInkColor(0.92));
              if (minus)
                  ONE(void, minus, "setContentTintColor:", id, uiInkColor(0.80));
              if (plus)
                  ONE(void, plus, "setContentTintColor:", id, uiInkColor(0.80));
          }
      }
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
}
static void layoutTimerModeChevron(void) {
    if (!pomo.modePicker || !pomo.modeChevron)
        return;
    id font = ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13.);
    id attrs = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObject:forKey:"), font, NSFontAttributeName);
    double textW = ceil(ONE(CGSize, STR(timerNames[pomo.mode]), "sizeWithAttributes:", id, attrs).width);
    CGRect pf = rect(pomo.modePicker, "frame");
    double cx = pf.origin.x + fmin(pf.size.width - 14., textW + 14.);
    ONE(void, pomo.modeChevron, "setFrame:", CGRect, CGRectMake(cx, pf.origin.y + 8., 11., 10.));
}
static void timerControls(void) {
    if (!pomo.popover)
        return;
    // A pull-down displays its hidden first item above the three mode choices.
    id picker = pomo.modePicker;
    ONE(void, ONE(id, picker, "itemAtIndex:", long, 0), "setTitle:", id, STR(timerNames[pomo.mode]));
    MSG(void, picker, "synchronizeTitleAndSelectedItem");
    layoutTimerModeChevron();
    timerSymbol(pomo.play, pomo.source ? "pause.fill" : "play.fill", pomo.source ? "Pause" : "Play", 12., .23);
    refreshTimerAppearance();
}
static void showTimerValue(void) {
    int seconds = (int)((pomo.remaining + NSEC_PER_SEC - 1) / NSEC_PER_SEC);
    char value[sizeof countdown];
    snprintf(value, sizeof value, "%02d:%02d", seconds / 60, seconds % 60);
    if (timerShouldShowCountdown())
        strlcpy(countdown, value, sizeof countdown);
    else
        countdown[0] = 0;
    if (pomo.settings[TimerVisible] && (managementDisabled || indicatorTitle[0]))
        setTimerTitle(GET(item, "button"));
    if (pomo.time)
        ONE(void, pomo.time, "setStringValue:", id, STR(value));
}
static void tickPomodoro(uint64_t now) {
    if (!pomo.source)
        return;
    if (now >= pomo.deadline) {
        if (pomo.settings[TimerSound])
            MSG(BOOL, ONE(id, CLS("NSSound"), "soundNamed:", id, STR("Glass")), "play");
        if (pomo.mode == FocusTime) {
            bool longer = ++pomo.completed >= pomo.settings[BreakInterval];
            if (longer)
                pomo.completed = 0;
            pomo.mode = longer ? LongBreak : ShortBreak;
            pomo.remaining = pomo.settings[pomo.mode] * 60ULL * NSEC_PER_SEC;
            if (!pomo.settings[AutoBreak])
                pausePomodoro();
            else {
                pomo.deadline += pomo.remaining;
                if (now >= pomo.deadline)
                    resetPomodoro(FocusTime);
            }
        } else {
            resetPomodoro(FocusTime);
        }
        timerControls();
    }
    if (pomo.source) {
        pomo.remaining = pomo.deadline - now;
        // Wake once at the next displayed second, even after a fractional pause.
        uint64_t delay = (pomo.remaining - 1) % NSEC_PER_SEC + 1;
        dispatch_source_set_timer(pomo.source, dispatch_time(DISPATCH_TIME_NOW, delay), DISPATCH_TIME_FOREVER,
                                  20 * NSEC_PER_MSEC);
    }
    showTimerValue();
}
static void playPomodoro(void) {
    uint64_t now = timerNow();
    if (pomo.source) {
        tickPomodoro(now);
        pausePomodoro();
        showTimerValue();
    } else {
        pomo.source = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
        if (!pomo.source)
            return;
        dispatch_source_set_event_handler(pomo.source, ^{
          tickPomodoro(timerNow());
        });
        pomo.deadline = now + pomo.remaining;
        dispatch_resume(pomo.source);
        tickPomodoro(now);
    }
    timerControls();
}

#include "pomodoro/views.h"
#include "pomodoro/popover.h"
#include "pomodoro/menu_bar.h"
static void openPomodoro(id self, SEL action, id sender) {
    (void)action;
    (void)sender;
    openTimer(self, GET(item, "button"));
}
static void displayPomodoro(id entry) {
    ONE(void, entry, "setState:", long, pomo.settings[TimerVisible]);
    indicatorTitle[0] = 0;
    if (pomo.settings[TimerVisible]) {
        id target = GET(entry, "target");
        if (!pomo.clickMonitor)
            pomo.clickMonitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
                (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), timerMouseDowns,
                ^id(id event) {
                  return timerLocalClick(target, event);
                });
        showTimerValue();
    } else {
        closePomodoro();
    }
    indicator(cfg.names[current]);
}
static void loadPomodoro(id entry) {
    for (int i = 0; i <= TimerVisible; i++) {
        id saved = ONE(id, preferences, "objectForKey:", id, STR(timerKeys[i]));
        long value = ONE(BOOL, saved, "isKindOfClass:", Class, CLS("NSNumber")) ? MSG(long, saved, "integerValue") : -1;
        pomo.settings[i] = value >= (i < AutoBreak) && value <= timerMaximum(i) ? (int)value : timerDefaults[i];
    }
    resetPomodoro(FocusTime);
    if (pomo.settings[TimerVisible])
        displayPomodoro(entry);
}
static void pomodoroAction(id self, SEL action, id sender) {
    (void)action;
    long tag = MSG(long, sender, "tag");
    if (tag >= TimerMode && tag <= TimerReset)
        finishTimerEditing();
    int value = 0;
    if (tag >= TimerField && tag <= TimerPlus + BreakInterval) {
        int key = (int)(tag % 10);
        if (key > BreakInterval || !pomo.settingsView)
            return;
        if (tag < TimerMinus) {
            const char *text = MSG(const char *, GET(sender, "stringValue"), "UTF8String");
            if (text && *text && strlen(text) <= 2 &&
                strspn(text, "0123456789") == MSG(unsigned long, GET(sender, "stringValue"), "length"))
                value = atoi(text);
            if (value < 1 || value > timerMaximum(key))
                value = pomo.settings[key];
        } else {
            finishTimerEditing();
            if (pomo.repeatTag != tag)
                pomo.repeats = 0;
            pomo.repeatTag = tag;
            int step = pomo.repeats++ < 7 ? 1 : 5;
            value = pomo.settings[key] + (tag >= TimerPlus ? step : -step);
            if (value < 1)
                value = 1;
            if (value > timerMaximum(key))
                value = timerMaximum(key);
        }
        tag = key;
        if (value == pomo.settings[key]) {
            refreshTimerNumber(key);
            return;
        }
    }
    switch (tag) {
    case TimerSettings:
        expandTimer(self, !pomo.expanded);
        return;
    case TimerPlay:
        playPomodoro();
        return;
    case TimerMode:
    case TimerReset:
        if (tag == TimerMode) {
            long selected = MSG(long, sender, "indexOfSelectedItem");
            if (selected < 1 || selected > LongBreak + 1)
                return;
            resetPomodoro((int)selected - 1);
        } else {
            resetPomodoro(pomo.mode);
        }
        break;
    default:
        if (tag < 0 || tag > TimerVisible)
            return;
        if (tag >= AutoBreak)
            value = !pomo.settings[tag];
        if (value < (tag < AutoBreak) || value > timerMaximum((int)tag))
            return;
        pomo.settings[tag] = value;
        if (tag < AutoBreak)
            refreshTimerNumber((int)tag);
        if (tag == AutoBreak || tag == TimerSound)
            updateTimerSwitch(sender, (int)tag);
        ((void (*)(id, SEL, long, id))objc_msgSend)(preferences, sel_registerName("setInteger:forKey:"), value,
                                                    STR(timerKeys[tag]));
        if (tag == TimerVisible) {
            displayPomodoro(sender);
            return;
        }
        if (tag == pomo.mode)
            resetPomodoro(pomo.mode);
    }
    timerControls();
    showTimerValue();
}
