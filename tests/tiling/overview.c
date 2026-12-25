// Exercise the display without registering any global shortcuts.
#include "orbit.h"
#include <assert.h>
#include <sys/stat.h>
static bool rejectManualKeys;
static int mainRegistrations;
static int rejectedSlot = -1;
static OSStatus rejection = eventHotKeyExistsErr;
static OSStatus localRegister(UInt32 code, UInt32 mods, EventHotKeyID key, EventTargetRef target, OptionBits flags,
                              EventHotKeyRef *ref) {
    (void)target;
    (void)flags;
    if (key.signature == 0x4f524c59) {
        *ref = (EventHotKeyRef)(uintptr_t)(code + 1);
        return noErr;
    }
    if (key.id == 0)
        mainRegistrations++;
    if ((int)key.id == rejectedSlot)
        return rejection;
    if (key.id == KEYS + 2)
        assert(code == kVK_ANSI_Grave && mods == optionKey);
    if (key.id == KEYS + 3 || key.id == KEYS + 4)
        assert(code == (key.id == KEYS + 3 ? kVK_ANSI_R : kVK_ANSI_M) && mods == (optionKey | shiftKey));
    if (key.id >= KEYS + 5) {
        if (code == kVK_ANSI_X)
            assert(mods == (cmdKey | shiftKey));
        else if (code == kVK_ANSI_V || code == kVK_ANSI_N)
            assert(mods == (controlKey | optionKey));
        else if (code == kVK_Space)
            assert(mods == optionKey || mods == (controlKey | optionKey));
        else {
            assert((mods & (controlKey | optionKey)) == (controlKey | optionKey));
            if (rejectManualKeys)
                return eventHotKeyExistsErr;
        }
    }
    *ref = (EventHotKeyRef)(uintptr_t)(code + 1);
    return noErr;
}
#define RegisterEventHotKey localRegister
#define UnregisterEventHotKey(ref) ((void)(ref))
// Limit event taps to the disposable fixture while exercising feature toggles.
#define CGEventTapCreate(location, place, options, mask, callback, context)                                            \
    CGEventTapCreateForPid(getpid(), place, options, mask, callback, context)
#define main managerMain
#include "main.c"
#undef main
#include "tiling/windows.c"
#include "../support/shortcut_queue.h"

static void waitForDisplay(double seconds) {
    // AppKit can stop a run loop early after dismissing a transient popover.
    uint64_t end = timerNow() + (uint64_t)(seconds * NSEC_PER_SEC);
    uint64_t now;
    while ((now = timerNow()) < end)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (end - now) / 1e9, false);
}
static void checkHUDLabel(const char *expected) {
    id labels = GET(GET(hud, "contentView"), "subviews");
    id icon = ONE(id, labels, "objectAtIndex:", long, 0);
    assert(GET(icon, "image") && GET(icon, "image") == GET(GET(item, "button"), "image"));
    assert(rect(icon, "frame").size.width == 28);
    id label = ONE(id, labels, "objectAtIndex:", long, 1);
    assert(ONE(BOOL, GET(label, "stringValue"), "isEqualToString:", id, STR(expected)));
    assert(ONE(BOOL, GET(label, "textColor"), "isEqual:", id, activeColor()));
    assert(rect(label, "frame").size.width >= MSG(CGSize, GET(label, "cell"), "cellSize").width);
}
static long status, nextStatus = LoginEnabled;
static int registrations, removals;
static long fakeStatus(id self, SEL action) {
    (void)self;
    (void)action;
    return status;
}
static BOOL fakeChange(id self, SEL operation, id *error) {
    if (operation == sel_registerName("unregisterAndReturnError:")) {
        removals++;
        status = 0;
        return YES;
    }
    registrations++;
    status = nextStatus;
    if (status != LoginEnabled)
        *error = self;
    return status == LoginEnabled;
}
static void testLogin(id login) {
    __block int approvals = 0, failures = 0;
    Class cls = objc_allocateClassPair(CLS("NSObject"), "TestLoginService", 0);
    class_addMethod(cls, sel_registerName("status"), (IMP)fakeStatus, "q@:");
    class_addMethod(cls, sel_registerName("registerAndReturnError:"), (IMP)fakeChange, "B@:^@");
    class_addMethod(cls, sel_registerName("unregisterAndReturnError:"), (IMP)fakeChange, "B@:^@");
    objc_registerClassPair(cls);
    id service = GET(cls, "new");
    void (^toggle)(void) = ^{
      changeLogin(
          service, login,
          ^{
            approvals++;
          },
          ^(id error) {
            assert(error == service);
            failures++;
          });
    };
    toggle();
    assert(registrations == 1 && MSG(long, login, "state") == 1);
    toggle();
    assert(removals == 1 && !MSG(long, login, "state"));
    nextStatus = LoginRequiresApproval;
    toggle();
    assert(approvals == 1 && !failures && ONE(BOOL, GET(login, "title"), "hasPrefix:", id, STR("Approve")));
    toggle();
    assert(approvals == 2 && registrations == 2 && removals == 1 && !failures);
    status = nextStatus = 0;
    toggle();
    assert(failures == 1 && approvals == 2 && registrations == 3);
    assert(!MSG(long, login, "state") && ONE(BOOL, GET(login, "title"), "isEqualToString:", id, STR("Start at Login")));
    MSG(void, service, "release");
}
static void testServiceModeHotkeys(void) {
    cfg.binds[cfg.count++] = (Binding){
        .mode = "service", .key = kVK_ANSI_N, .mods = controlKey | optionKey, .count = 1, .cmd = {"mode main"}};
    mode("service");
    assert(!scratchpadKey && refs[cfg.count - 1]);
    cfg.count--;
    mode("service");
    int esc = 0;
    while (esc < cfg.count && (!refs[esc] || cfg.binds[esc].key != kVK_Escape || cfg.binds[esc].mods))
        esc++;
    assert(esc < cfg.count);
    EventRef press;
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &press));
    assert(captureKey);
    EventHotKeyID key = {0x41455243, KeySlots};
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(bindingFor(press, NULL) == &captureBinding);
    assert(clipboardKey);
    key.id = KeySlots + 1;
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(bindingFor(press, NULL) == &clipboardBinding);
    assert(scratchpadKey);
    key.id = KeySlots + 2;
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(bindingFor(press, NULL) == &scratchpadBinding);
    assert(switcherKey);
    key.id = KeySlots + 3;
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(bindingFor(press, NULL) == &switcherBinding);
    key.id = (UInt32)esc;
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    strlcpy(path, "tests/fixtures/example.toml", sizeof path);
    strlcpy(cfg.binds[0].cmd[0], "workspace 2", sizeof cfg.binds[0].cmd[0]);
    pending = true; // Suppress live window discovery during the fixture reload.
    int before = mainRegistrations;
    assert(!hotkey(NULL, press, NULL));
    // reload-config binds main once and the following mode main binds it again.
    assert(mainRegistrations == before + 2 && !strcmp(boundMode, "main"));
    waitForDisplay(.06);
    checkHUDLabel("Main Mode");
    id panel = hud;
    cfg.binds[cfg.count++] =
        (Binding){.mode = "service", .key = kVK_ANSI_R, .count = 2, .cmd = {"flatten-workspace-tree", "mode main"}};
    key.id = 2;
    assert(!strcmp(cfg.binds[key.id].cmd[0], "mode service"));
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(!hotkey(NULL, press, NULL));
    waitForDisplay(.8);
    assert(hud == panel && inService());
    checkHUDLabel("Service Mode");
    key.id = cfg.count - 1;
    assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(!hotkey(NULL, press, NULL));
    cfg.count--;
    waitForDisplay(.06);
    assert(hud == panel && !inService());
    checkHUDLabel("Layout Flattened");
    waitForDisplay(.75);
    assert(!hud);
    ReleaseEvent(press);
    pending = false;
    assert(!strcmp(cfg.binds[0].cmd[0], "workspace 1"));
    clearKeysFrom(0);
    memset(defaultAvailable, 0, sizeof defaultAvailable);
    boundMode[0] = path[0] = 0;
}
static void checkTimerColor(id expected) {
    id title = GET(GET(item, "button"), "attributedTitle");
    id tint = ((id (*)(id, SEL, id, unsigned long, void *))objc_msgSend)(
        title, sel_registerName("attribute:atIndex:effectiveRange:"), NSForegroundColorAttributeName,
        MSG(unsigned long, title, "length") - 1, NULL);
    assert(ONE(BOOL, expected, "isEqual:", id, tint));
    assert(ONE(BOOL, GET(pomo.time, "textColor"), "isEqual:", id, uiInkColor(0.94)) ||
           MSG(double, GET(pomo.time, "textColor"), "alphaComponent") >= .90);
}
static void checkPomodoro(id entries, id options, long index) {
    id entry = ONE(id, options, "itemAtIndex:", long, index);
    assert(!MSG(long, entry, "state") && !countdown[0] && !pomo.source);
    ONE(void, options, "performActionForItemAtIndex:", long, index);
    waitForDisplay(.05);
    assert(MSG(long, entry, "state") && !strcmp(countdown, "25:00") && !pomo.source);
    id button = GET(item, "button");
    assert(ONE(BOOL, GET(button, "title"), "hasSuffix:", id, STR("25:00")));
    indicator("development");
    indicator("3");
    indicator("4");
    waitForDisplay(.05);
    CGRect f = timerRect(button);
    assert(CGRectContainsRect(rect(button, "bounds"), f));
    assert(pomo.clickMonitor && GET(item, "menu") == entries);
    // Invoke the workspace action and observe actual native menu tracking.
    __block bool opened = false;
    CFRunLoopTimerRef cancel =
        CFRunLoopTimerCreateWithHandler(NULL, CFAbsoluteTimeGetCurrent() + .3, 0, 0, 0, ^(CFRunLoopTimerRef timer) {
          (void)timer;
          opened = true;
          MSG(void, entries, "cancelTracking");
        });
    CFRunLoopAddTimer(CFRunLoopGetMain(), cancel, (CFStringRef)NSEventTrackingRunLoopMode);
    for (int i = 0; i < 3; i++) {
        CGPoint point = CGPointMake(i == 1 ? 10 : CGRectGetMidX(f), CGRectGetMidY(f));
        point = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(button, sel_registerName("convertPoint:toView:"),
                                                                  point, NULL);
        id event = ((id (*)(id, SEL, long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:"
                             "windowNumber:context:eventNumber:clickCount:pressure:"),
            i == 1 ? 3 : 1, point, i == 2 ? 1UL << 18 : 0, 0, MSG(long, GET(button, "window"), "windowNumber"), NULL, 1,
            1, 1.f);
        ONE(void, app, "sendEvent:", id, event);
        if (i == 0) {
            CFRunLoopTimerInvalidate(cancel);
            CFRelease(cancel);
            assert(opened && GET(item, "menu") == entries && !pomo.popover);
        } else if (i == 1) {
            waitForDisplay(.05);
            assert(timerShown());
            assert(pomo.outsideMonitor);
            timerOutsideClick(pomo.generation);
            waitForDisplay(.05);
            assert(!pomo.popover && !pomo.outsideMonitor);
        }
    }
    waitForDisplay(.05);
    assert(timerShown());
    assert(countdown[0] && ONE(BOOL, GET(button, "title"), "hasSuffix:", id, STR("25:00")));
    // Check the floating-point arguments received across the Objective-C ABI.
    SEL symbol = sel_registerName("configurationWithPointSize:weight:");
    Method factory = class_getClassMethod(CLS("NSImageSymbolConfiguration"), symbol);
    IMP original = method_getImplementation(factory);
    __block bool medium = false;
    IMP probe = imp_implementationWithBlock((id) ^ id(id receiver, double size, double weight) {
        medium = size == 12 && fabs(weight - .23) < 1e-6;
        return ((id (*)(id, SEL, double, double))original)(receiver, symbol, size, .23);
    });
    method_setImplementation(factory, probe);
    timerSymbol(pomo.play, "play.fill", "Play", 12., .23);
    method_setImplementation(factory, original);
    imp_removeBlock(probe);
    assert(medium);
    id bar = GET(pomo.play, "superview");
    assert(rect(bar, "frame").size.width == TimerWidth && rect(bar, "frame").size.height == TimerHeight);
    assert(MSG(BOOL, pomo.modePicker, "pullsDown"));
    CGRect modeFrame = rect(pomo.modePicker, "frame");
    id paused = GET(pomo.time, "textColor");
    assert(MSG(double, paused, "alphaComponent") >= .75);
    CGRect controls[TimerSettings + 1];
    for (int tag = TimerMode; tag <= TimerSettings; tag++)
        controls[tag] = rect(ONE(id, bar, "viewWithTag:", long, tag), "frame");
    for (int tag = TimerPlay; tag <= TimerSettings; tag++) {
        id control = ONE(id, bar, "viewWithTag:", long, tag);
        assert(MSG(BOOL, control, "isEnabled") && GET(control, "contentTintColor"));
        assert(GET(control, "accessibilityLabel"));
    }
    id target = GET(entry, "target");
    for (int mode = LongBreak; mode >= FocusTime; mode--) {
        ONE(void, pomo.modePicker, "selectItemAtIndex:", long, mode + 1);
        ONE(void, target, "pomodoro:", id, pomo.modePicker);
        assert(pomo.mode == mode);
        for (int tag = TimerMode; tag <= TimerSettings; tag++)
            assert(CGRectEqualToRect(controls[tag], rect(ONE(id, bar, "viewWithTag:", long, tag), "frame")));
        assert(MSG(CGSize, GET(pomo.time, "cell"), "cellSize").width <= rect(pomo.time, "frame").size.width);
        id header = ONE(id, pomo.modePicker, "itemAtIndex:", long, 0);
        assert(ONE(BOOL, GET(header, "title"), "isEqualToString:", id, STR(timerNames[mode])));
        CGRect picker = rect(pomo.modePicker, "frame");
        assert(CGRectGetMinX(picker) >= CGRectGetMaxX(rect(pomo.time, "frame")));
        assert(CGRectGetMaxX(picker) < 190);
        assert(CGRectEqualToRect(modeFrame, picker) && rect(bar, "frame").size.width == TimerWidth);
        assert(fabs(MSG(double, GET(pomo.time, "textColor"), "alphaComponent") - .94) < .01);
    }
    id gear = ONE(id, bar, "viewWithTag:", long, TimerSettings);
    ONE(void, gear, "performClick:", id, NULL);
    waitForDisplay(.21);
    assert(pomo.settingsView && rect(bar, "frame").origin.y == SettingsHeight);
    assert(pomo.expanded);
    for (int i = 0; i < 2; i++) {
        ONE(void, gear, "performClick:", id, NULL);
        waitForDisplay(.21);
        assert(MSG(BOOL, pomo.settingsView, "isHiddenOrHasHiddenAncestor") == (i == 0));
        assert(pomo.expanded == (i == 1));
        for (int tag = TimerMode; tag <= TimerSettings; tag++)
            assert(CGRectEqualToRect(controls[tag], rect(ONE(id, bar, "viewWithTag:", long, tag), "frame")));
    }
    expandTimer(target, false);
    waitForDisplay(.07);
    expandTimer(target, true);
    waitForDisplay(.22);
    assert(!MSG(BOOL, pomo.settingsView, "isHiddenOrHasHiddenAncestor"));
    assert(GET(pomo.settingsView, "superview") == GET(bar, "superview"));
    assert(CGRectGetMinY(rect(pomo.settingsView, "frame")) == 0);
    assert(CGRectGetMaxY(rect(pomo.settingsView, "frame")) == CGRectGetMinY(rect(bar, "frame")));
    assert(pomo.midSep && pomo.topSep);
    for (int key = FocusTime; key <= BreakInterval; key++) {
        id field = timerSetting(TimerField, key);
        assert(field && MSG(BOOL, field, "isEditable"));
        id minus = timerSetting(TimerMinus, key);
        id plus = timerSetting(TimerPlus, key);
        assert(MSG(BOOL, minus, "isContinuous") && MSG(BOOL, plus, "isContinuous"));
        assert(pomo.capsules[key] && pomo.units[key]);
        int initial = pomo.settings[key];
        ONE(void, plus, "performClick:", id, NULL);
        assert(pomo.settings[key] == initial + 1);
        ONE(void, minus, "performClick:", id, NULL);
        assert(pomo.settings[key] == initial);
        ONE(void, field, "setStringValue:", id, STR("2x"));
        ONE(void, target, "pomodoro:", id, field);
        assert(MSG(long, field, "integerValue") == initial);
        ONE(void, field, "setIntegerValue:", long, 1);
        ONE(void, target, "pomodoro:", id, field);
        assert(!MSG(BOOL, minus, "isEnabled"));
        ONE(void, field, "setIntegerValue:", long, initial);
        ONE(void, target, "pomodoro:", id, field);
        assert(MSG(BOOL, minus, "isEnabled"));
    }
    id duration = timerSetting(TimerField, FocusTime);
    id plus = timerSetting(TimerPlus, FocusTime);
    for (int i = 0; i < 8; i++)
        ONE(void, target, "pomodoro:", id, plus);
    assert(pomo.settings[FocusTime] == 37);
    for (int i = 0; i < 12; i++)
        ONE(void, target, "pomodoro:", id, plus);
    assert(pomo.settings[FocusTime] == 90 && !MSG(BOOL, plus, "isEnabled"));
    ONE(void, duration, "selectText:", id, NULL);
    id editor = GET(duration, "currentEditor");
    assert(editor);
    ONE(void, editor, "setString:", id, STR("23"));
    finishTimerEditing();
    assert(pomo.settings[FocusTime] == 23 && MSG(BOOL, plus, "isEnabled"));
    CGRect swFrame0 = rect(ONE(id, pomo.settingsView, "viewWithTag:", long, AutoBreak), "frame");
    CGRect swFrame1 = rect(ONE(id, pomo.settingsView, "viewWithTag:", long, TimerSound), "frame");
    assert(swFrame0.size.width == swFrame1.size.width && swFrame0.size.height == swFrame1.size.height);
    assert(CGRectGetMaxX(swFrame0) == TimerWidth - 18 && CGRectGetMaxX(swFrame1) == TimerWidth - 18);
    assert(CGRectGetMaxY(swFrame0) < 60 && CGRectGetMaxY(swFrame1) < 60);
    ONE(void, duration, "setStringValue:", id, STR("15"));
    ONE(void, target, "pomodoro:", id, duration);
    assert(pomo.remaining == 900ULL * NSEC_PER_SEC);
    ONE(void, target, "pomodoro:", id, ONE(id, pomo.settingsView, "viewWithTag:", long, TimerSound));
    assert(!pomo.settings[TimerSound] &&
           !MSG(long, ONE(id, pomo.settingsView, "viewWithTag:", long, TimerSound), "state"));
    ONE(void, pomo.play, "performClick:", id, NULL);
    assert(pomo.source);
    checkTimerColor(timerColor());
    waitForDisplay(1.15);
    assert(ONE(BOOL, GET(GET(item, "button"), "title"), "hasSuffix:", id, STR("14:59")));
    tickPomodoro(pomo.deadline - 1);
    assert(ONE(BOOL, GET(pomo.time, "stringValue"), "isEqualToString:", id, STR("00:01")));
    tickPomodoro(pomo.deadline);
    assert(!pomo.source && pomo.mode == ShortBreak && pomo.completed == 1);
    ONE(void, target, "pomodoro:", id, ONE(id, pomo.settingsView, "viewWithTag:", long, AutoBreak));
    assert(pomo.settings[AutoBreak] && MSG(long, ONE(id, pomo.settingsView, "viewWithTag:", long, AutoBreak), "state"));
    ONE(void, pomo.modePicker, "selectItemAtIndex:", long, FocusTime + 1);
    ONE(void, target, "pomodoro:", id, pomo.modePicker);
    for (int i = 2; i <= 4; i++) {
        playPomodoro();
        tickPomodoro(pomo.deadline + NSEC_PER_SEC);
        assert(pomo.source && pomo.mode == (i == 4 ? LongBreak : ShortBreak));
        checkTimerColor(timerColor());
        assert(pomo.remaining == (i == 4 ? 899ULL : 299ULL) * NSEC_PER_SEC);
        tickPomodoro(pomo.deadline);
        assert(!pomo.source && pomo.mode == FocusTime);
    }
    assert(!pomo.completed);
    playPomodoro();
    playPomodoro();
    checkTimerColor(timerColor());
    assert(!pomo.source && pomo.remaining < 900ULL * NSEC_PER_SEC);
    playPomodoro();
    ONE(void, ONE(id, bar, "viewWithTag:", long, TimerReset), "performClick:", id, NULL);
    assert(!pomo.source && pomo.remaining == 900ULL * NSEC_PER_SEC);
    playPomodoro();
    uint64_t deadline = pomo.deadline;
    // Opening the workspace menu is an outside interaction even when Orbit stays inactive.
    ONE(void, target, "menuWillOpen:", id, entries);
    waitForDisplay(.05);
    assert(!pomo.popover && !pomo.outsideMonitor && pomo.source && pomo.deadline == deadline);
    unsigned old = pomo.generation;
    openTimer(target, button);
    id windows[] = {GET(pomo.time, "window"), GET(button, "window")};
    for (int i = 0; i < 2; i++) {
        id event = ((id (*)(id, SEL, long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:"
                             "windowNumber:context:eventNumber:clickCount:pressure:"),
            1, CGPointMake(5, 5), 0, 0, MSG(long, windows[i], "windowNumber"), NULL, 1, 1, 1.f);
        assert(timerLocalClick(target, event) == event);
        waitForDisplay(.05);
        assert((pomo.popover != NULL) == (i == 0));
    }
    openTimer(target, button);
    expandTimer(target, true);
    timerOutsideClick(old);
    assert(pomo.popover && pomo.outsideMonitor && pomo.settingsView);
    id shortField = timerSetting(TimerField, ShortBreak);
    ONE(void, shortField, "selectText:", id, NULL);
    ONE(void, GET(shortField, "currentEditor"), "setString:", id, STR("7"));
    timerOutsideClick(pomo.generation);
    waitForDisplay(.05);
    assert(pomo.settings[ShortBreak] == 7);
    assert(!pomo.popover && !pomo.outsideMonitor && pomo.source && pomo.deadline == deadline);
    openTimer(target, button);
    ONE(void, options, "performActionForItemAtIndex:", long, index);
    assert(!pomo.clickMonitor && !pomo.outsideMonitor && !countdown[0] && !pomo.popover && !pomo.source &&
           !MSG(long, entry, "state"));
    assert(GET(item, "menu") == entries);
    loadPomodoro(entry);
    assert(pomo.settings[ShortBreak] == 7 && pomo.settings[FocusTime] == 15 && pomo.settings[AutoBreak] &&
           !pomo.settings[TimerSound]);
}

static long menuActionIndex(id menu, const char *action) {
    SEL selector = sel_registerName(action);
    for (long i = 0; i < MSG(long, menu, "numberOfItems"); i++)
        if (MSG(SEL, ONE(id, menu, "itemAtIndex:", long, i), "action") == selector)
            return i;
    assert(false && "missing menu action");
    return -1;
}

static void capturePanelView(id panel, const char *name, bool dark, const char *dir) {
    if (!dir || !*dir)
        return;
    id ap = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
    ONE(void, panel, "setAppearance:", id, ap);
    id view = GET(panel, "contentView");
    ONE(void, view, "setAppearance:", id, ap);
    MSG(void, view, "display");
    waitForDisplay(.05);
    CGRect bounds = rect(view, "bounds");
    id rep = ONE(id, view, "bitmapImageRepForCachingDisplayInRect:", CGRect, bounds);
    assert(rep);
    ((void (*)(id, SEL, CGRect, id))objc_msgSend)(view, sel_registerName("cacheDisplayInRect:toBitmapImageRep:"),
                                                  bounds, rep);
    id data = ((id (*)(id, SEL, unsigned long, id))objc_msgSend)(
        rep, sel_registerName("representationUsingType:properties:"), 4, MSG(id, CLS("NSDictionary"), "dictionary"));
    assert(data);
    char out[512];
    snprintf(out, sizeof out, "%s/%s_%s.png", dir, name, dark ? "dark" : "light");
    assert(
        ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(data, sel_registerName("writeToFile:atomically:"), STR(out), YES));
}

static void captureScratchView(id panel, const char *name, bool dark) {
    capturePanelView(panel, name, dark, getenv("ORBIT_SCRATCH_CAPTURE"));
}
static bool captureLayoutWindow(id panel, const char *name, bool dark, const char *dir) {
    if ((!getenv("ORBIT_LAYOUT_WINDOWS") && !getenv("ORBIT_SNAPPING_MENU")) || !dir || !*dir ||
        MSG(long, panel, "windowNumber") <= 0)
        return false;
    char target[1024], window[48];
    snprintf(target, sizeof target, "%s/%s_%s.png", dir, name, dark ? "dark" : "light");
    if (panel != library.chrome.panel && panel != GET(app, "modalWindow")) {
        // Window-only capture omits the compositor's menu material.
        CGRect box = rect(panel, "frame");
        snprintf(window, sizeof window, "-R%.0f,%.0f,%.0f,%.0f", box.origin.x,
                 CGRectGetMaxY(rect(at(GET(CLS("NSScreen"), "screens"), 0), "frame")) - CGRectGetMaxY(box),
                 box.size.width, box.size.height);
    } else
        snprintf(window, sizeof window, "-l%ld", MSG(long, panel, "windowNumber"));
    id args = GET(CLS("NSMutableArray"), "array");
    ONE(void, args, "addObject:", id, STR("-xo"));
    ONE(void, args, "addObject:", id, STR(window));
    ONE(void, args, "addObject:", id, STR(target));
    id task = ((id (*)(id, SEL, id, id))objc_msgSend)((id)CLS("NSTask"),
                                                      sel_registerName("launchedTaskWithLaunchPath:arguments:"),
                                                      STR("/usr/sbin/screencapture"), args);
    MSG(void, task, "waitUntilExit");
    return task && !MSG(int, task, "terminationStatus");
}
static void captureLibrary(const char *name) {
    for (int i = 0; i < 2; i++) {
        const char *dir = getenv("ORBIT_LAYOUT_CAPTURE");
        capturePanelView(library.chrome.panel, name, i != 0, dir);
        captureLayoutWindow(library.chrome.panel, name, i != 0, dir);
    }
}
static void checkScratchpad(id entries) {
    char home[] = "/tmp/orbit-scratchpad.XXXXXX";
    assert(mkdtemp(home));
    char library[PATH_MAX], support[PATH_MAX], folder[PATH_MAX], path[PATH_MAX];
    snprintf(library, sizeof library, "%s/Library", home);
    snprintf(support, sizeof support, "%s/Application Support", library);
    snprintf(folder, sizeof folder, "%s/Orbit", support);
    snprintf(path, sizeof path, "%s/scratchpad.txt", folder);
    assert(!mkdir(library, 0700) && !mkdir(support, 0700) && !mkdir(folder, 0700));
    char *saved = strdup(getenv("HOME"));
    assert(saved && !setenv("HOME", home, 1));
    id defs = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    const char *prefKeys[] = {"ScratchpadFrameX", "ScratchpadFrameY",  "ScratchpadFrameW",   "ScratchpadFrameH",
                              "ScratchpadCursor", "ScratchpadScrollY", "ScratchpadKeepOnTop"};
    for (size_t i = 0; i < sizeof prefKeys / sizeof *prefKeys; i++)
        ONE(void, defs, "removeObjectForKey:", id, STR(prefKeys[i]));
    id file = STR(path);
    id note = STR("Plan for Friday");
    FILE *seed = fopen(path, "w");
    assert(seed && fputs("Plan for Friday", seed) >= 0 && !fclose(seed));
    long index = menuActionIndex(entries, "scratchpad:");
    ONE(void, entries, "performActionForItemAtIndex:", long, index);
    waitForDisplay(.12);
    // A nonactivating panel may own the editor before NSApp reports a key window.
    id windows = GET(app, "windows"), panel = NULL;
    for (long i = 0; i < MSG(long, windows, "count"); i++) {
        id w = ONE(id, windows, "objectAtIndex:", long, i);
        if (MSG(BOOL, w, "isVisible") && ONE(BOOL, w, "isKindOfClass:", Class, CLS("NSPanel")) &&
            ONE(BOOL, GET(w, "firstResponder"), "isKindOfClass:", Class, CLS("NSTextView"))) {
            panel = w;
            break;
        }
    }
    id text = GET(panel, "firstResponder");
    assert(panel && scratchpadWidth() > 0 && ONE(BOOL, text, "isKindOfClass:", Class, CLS("NSTextView")));
    assert(rect(panel, "frame").size.width == 640 && rect(panel, "frame").size.height == 400);
    assert(ONE(BOOL, GET(text, "string"), "isEqualToString:", id, note));
    // Capture empty state.
    ONE(void, text, "selectAll:", id, NULL);
    ONE(void, text, "insertText:", id, STR(""));
    captureScratchView(panel, "scratch_empty", true);
    captureScratchView(panel, "scratch_empty", false);
    // Capture populated state with realistic text and visible "Saved" indicator.
    ONE(void, text, "selectAll:", id, NULL);
    ONE(void, text, "insertText:", id,
        STR("Quick notes for Friday\n\nCheck the new workspace shortcuts\nRecord a short demo for the release\nSend "
            "the build to Maya"));
    waitForDisplay(.65);
    captureScratchView(panel, "scratch_populated", true);
    captureScratchView(panel, "scratch_populated", false);
    // Exercise Keep on Top toggle & Expand / Restore.
    id delegate = GET(text, "delegate");
    long topLevel = MSG(long, panel, "level");
    ONE(void, delegate, "scratchpadKeepOnTop:", id, NULL);
    assert(MSG(long, panel, "level") == CGWindowLevelForKey(kCGNormalWindowLevelKey));
    ONE(void, delegate, "scratchpadKeepOnTop:", id, NULL);
    assert(MSG(long, panel, "level") == topLevel);
    ONE(void, delegate, "scratchpadExpand:", id, NULL);
    waitForDisplay(.1);
    assert(rect(panel, "frame").size.width > 640 && rect(panel, "frame").size.height > 400);
    assert(GET(panel, "firstResponder") == text);
    captureScratchView(panel, "scratch_expanded", true);
    captureScratchView(panel, "scratch_expanded", false);
    ONE(void, delegate, "scratchpadExpand:", id, NULL);
    waitForDisplay(.1);
    assert(rect(panel, "frame").size.width == 640 && rect(panel, "frame").size.height == 400);
    // Restore original test flow assertions for autosave, retry, flush, cursor, clear.
    ONE(void, text, "selectAll:", id, NULL);
    ONE(void, text, "insertText:", id, STR("Draft"));
    ONE(void, text, "insertText:", id, STR(" 🎯"));
    waitForDisplay(.7);
    id data = ONE(id, CLS("NSData"), "dataWithContentsOfFile:", id, file);
    assert(ONE(BOOL, data, "isEqual:", id, ONE(id, STR("Draft 🎯"), "dataUsingEncoding:", unsigned long, 4)));
    // Verify the "Saved" indicator fades out cleanly after saving.
    waitForDisplay(2.0);
    id fxView = GET(panel, "contentView");
    id subviews = GET(fxView, "subviews");
    for (long i = 0; i < MSG(long, subviews, "count"); i++) {
        id v = ONE(id, subviews, "objectAtIndex:", long, i);
        if (ONE(BOOL, v, "isKindOfClass:", Class, CLS("NSTextField")) &&
            ONE(BOOL, GET(v, "stringValue"), "isEqualToString:", id, STR("Saved"))) {
            assert(MSG(double, v, "alphaValue") < 0.05);
        }
    }
    // Verify manual resize persists across close/reopen.
    CGRect resized = rect(panel, "frame");
    resized.size.width = 720;
    resized.size.height = 460;
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(panel, sel_registerName("setFrame:display:"), resized, YES);
    waitForDisplay(.05);
    assert(!unlink(path) && !mkdir(path, 0700));
    ONE(void, text, "insertText:", id, STR("?"));
    waitForDisplay(.7);
    assert(!rmdir(path));
    waitForDisplay(1.1);
    data = ONE(id, CLS("NSData"), "dataWithContentsOfFile:", id, file);
    assert(ONE(BOOL, data, "isEqual:", id, ONE(id, STR("Draft 🎯?"), "dataUsingEncoding:", unsigned long, 4)));
    ONE(void, text, "insertText:", id, STR("!"));
    ONE(void, text, "setSelectedRange:", CFRange, ((CFRange){3, 0}));
    scratchpadClose();
    assert(!scratchpadWidth() && !MSG(BOOL, panel, "isVisible"));
    data = ONE(id, CLS("NSData"), "dataWithContentsOfFile:", id, file);
    assert(ONE(BOOL, data, "isEqual:", id, ONE(id, STR("Draft 🎯?!"), "dataUsingEncoding:", unsigned long, 4)));
    assert(runBuiltin(&scratchpadBinding));
    waitForDisplay(.1);
    assert(MSG(BOOL, panel, "isVisible"));
    assert(MSG(CFRange, text, "selectedRange").location == 3);
    assert(fabs(rect(panel, "frame").size.width - 720) < 1 && fabs(rect(panel, "frame").size.height - 460) < 1);
    id options = GET(ONE(id, entries, "itemWithTitle:", id, STR("Settings")), "submenu");
    long timerIndex = menuActionIndex(options, "pomodoro:");
    ONE(void, options, "performActionForItemAtIndex:", long, timerIndex);
    playPomodoro();
    waitForDisplay(.08);
    id button = GET(item, "button");
    assert(countdown[0] && scratchpadWidth() > 0 && timerWidth > 0);
    assert(CGRectGetMaxX(timerRect(button)) <= rect(button, "bounds").size.width - scratchpadWidth() + .01);
    ONE(void, options, "performActionForItemAtIndex:", long, timerIndex);
    assert(!countdown[0] && scratchpadVisible());
    ONE(void, delegate, "scratchpadClear:", id, NULL);
    assert(!MSG(unsigned long, GET(text, "string"), "length"));
    struct stat info;
    assert(!stat(path, &info) && !info.st_size);
    scratchpadClose();
    for (size_t i = 0; i < sizeof prefKeys / sizeof *prefKeys; i++)
        ONE(void, defs, "removeObjectForKey:", id, STR(prefKeys[i]));
    assert(!setenv("HOME", saved, 1));
    free(saved);
    assert(!unlink(path) && !rmdir(folder) && !rmdir(support) && !rmdir(library) && !rmdir(home));
}

static void captureRulesView(const char *name, bool dark) {
    const char *dir = getenv("ORBIT_RULES_CAPTURE");
    if (!dir || !*dir)
        return;
    id ap = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
    ONE(void, rulesUI.panel.panel, "setAppearance:", id, ap);
    ONE(void, rulesUI.panel.fxView, "setAppearance:", id, ap);
    refreshOrbitPanel(rulesUI.panel);
    if (rulesUI.page == RulesEditor)
        ruleChips();
    else if (rulesUI.page == RulesList || rulesUI.page == RulesPicker || rulesUI.page == RulesTest) {
        long sel = MSG(long, rulesUI.table, "selectedRow");
        MSG(void, rulesUI.table, "reloadData");
        if (sel >= 0)
            selectRuleRow(sel);
    }
    id view = rulesUI.panel.fxView;
    CGRect bounds = rect(view, "bounds");
    MSG(void, view, "display");
    id rep = ONE(id, view, "bitmapImageRepForCachingDisplayInRect:", CGRect, bounds);
    assert(rep);
    ((void (*)(id, SEL, CGRect, id))objc_msgSend)(view, sel_registerName("cacheDisplayInRect:toBitmapImageRep:"),
                                                  bounds, rep);
    id data = ((id (*)(id, SEL, unsigned long, id))objc_msgSend)(
        rep, sel_registerName("representationUsingType:properties:"), 4, MSG(id, CLS("NSDictionary"), "dictionary"));
    assert(data);
    char out[512];
    snprintf(out, sizeof out, "%s/%s_%s.png", dir, name, dark ? "dark" : "light");
    assert(
        ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(data, sel_registerName("writeToFile:atomically:"), STR(out), YES));
}

static void checkRuleEditor(id entries) {
    char tmp[] = "build/rule-ui.XXXXXX";
    int fd = mkstemp(tmp);
    assert(fd >= 0);
    close(fd);
    assert(!unlink(tmp));
    char oldPath[sizeof path];
    strlcpy(oldPath, path, sizeof oldPath);
    strlcpy(path, tmp, sizeof path);
    bool starter = useStarter;
    useStarter = false;
    assert(!cfg.ruleCount);
    assert(ONE(id, entries, "itemWithTitle:", id, STR("Application Rules")));
    openRules(false);
    id panel = rulesUI.panel.panel;
    assert(rect(panel, "frame").size.width == 640);
    assert(rulesUI.page == RulesPicker && !MSG(BOOL, rulesUI.browse, "isHidden") && !GET(panel, "attachedSheet"));
    assert(MSG(long, rulesUI.panel.fxView, "material") == UIPopover);
    assert(rulesUI.rows && MSG(long, rulesUI.table, "selectedRow") == 0);
    assert(MSG(BOOL, rulesUI.message, "isHidden"));
    captureRulesView("rules_picker", true);
    captureRulesView("rules_picker", false);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR("com.orbit.no-such-app.98321"));
    filterRuleApps();
    assert(!rulesUI.rows && !MSG(BOOL, rulesUI.browse, "isHidden"));
    assert(handleRuleKey(kVK_Return, 0));
    assert(rulesUI.directory && handleRuleKey(kVK_Escape, 0) && !rulesUI.directory);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR("Terminal.app"));
    filterRuleApps();
    assert(rulesUI.rows && MSG(long, rulesUI.table, "selectedRow") == 0);
    selectRuleRow(rulesUI.rows - 1);
    assert(handleRuleKey(kVK_DownArrow, 0) && MSG(long, rulesUI.table, "selectedRow") == -1);
    assert(handleRuleKey(kVK_UpArrow, 0) && MSG(long, rulesUI.table, "selectedRow") == rulesUI.rows - 1);
    selectRuleRow(0);
    assert(handleRuleKey(kVK_Return, 0) && rulesUI.page == RulesEditor);
    assert(!strcmp(rulesUI.draft.workspace, cfg.names[current]));
    captureRulesView("rules_new", true);
    captureRulesView("rules_new", false);
    assert(handleRuleKey(kVK_Escape, 0));
    editRule(0, (WindowRule){.app = "com.apple.Terminal", .workspace = "dev", .layout = "tiling"}, "Example");
    assert(rulesUI.page == RulesEditor && rulesUI.custom && !GET(panel, "attachedSheet"));
    assert(CGRectGetMidX(rect(rulesUI.replace, "frame")) == CGRectGetMidX(rect(rulesUI.disclosure, "frame")));
    assert(CGRectGetMidY(rect(rulesUI.icon, "frame")) == CGRectGetMidY(rect(rulesUI.replace, "frame")));
    assert(CGRectGetMaxX(rect(rulesUI.title, "frame")) < CGRectGetMinX(rect(rulesUI.disclosure, "frame")));
    WindowRule draft = {0};
    assert(!readRuleDraft(&draft) && !strcmp(draft.app, "com.apple.Terminal") && !*draft.title);
    assert(!strcmp(draft.workspace, "dev"));
    ONE(void, rulesUI.plus, "performClick:", id, NULL);
    assert(!rulesUI.custom && !readRuleDraft(&draft) && !*draft.workspace);
    ONE(void, rulesUI.layout[0], "performClick:", id, NULL);
    assert(!MSG(BOOL, rulesUI.save, "isEnabled"));
    saveRuleDraft();
    assert(!cfg.ruleCount && rulesUI.page == RulesEditor);
    ONE(void, rulesUI.layout[1], "performClick:", id, NULL);
    assert(MSG(BOOL, rulesUI.save, "isEnabled"));
    assert(handleRuleKey(kVK_ANSI_3, 0) && !readRuleDraft(&draft) && !strcmp(draft.workspace, "3"));
    assert(handleRuleKey(kVK_RightArrow, 0) && !readRuleDraft(&draft) && !strcmp(draft.layout, "floating"));
    ruleCommand(NULL, sel_registerName("replaceRuleApp:"), NULL);
    assert(rulesUI.page == RulesPicker && handleRuleKey(kVK_Escape, 0));
    assert(rulesUI.page == RulesEditor && !readRuleDraft(&draft) && !strcmp(draft.workspace, "3"));
    ONE(void, rulesUI.disclosure, "performClick:", id, NULL);
    assert(!MSG(BOOL, rulesUI.title, "isHidden") && !handleRuleKey(kVK_ANSI_9, 0));
    captureRulesView("rules_edit", true);
    captureRulesView("rules_edit", false);
    // Cmd+S saves rule
    assert(handleRuleKey(kVK_ANSI_S, 1UL << 20));
    assert(cfg.ruleCount == 1 && rulesUI.rows == 1 && !strcmp(cfg.rules[0].title, "Example"));
    assert(selectedRule() == 0 && rulesUI.page == RulesList);
    assert(ONE(BOOL, GET(rulesUI.panel.hintLabel, "stringValue"), "hasPrefix:", id, STR("Rule saved")));
    // Verify editing an existing rule shows "Edit Rule" and "Esc Cancel"
    editRule(0, cfg.rules[0], "");
    assert(!strcmp(MSG(const char *, GET(rulesUI.headerTitle, "stringValue"), "UTF8String"), "Edit Rule"));
    assert(!strcmp(MSG(const char *, GET(rulesUI.panel.hintLabel, "stringValue"), "UTF8String"), "Esc Cancel"));
    captureRulesView("rules_edit", true);
    captureRulesView("rules_edit", false);
    assert(handleRuleKey(kVK_Escape, 0));
    // Verify duplicate conflict warning blocks save while preserving Esc Back
    editRule(1, cfg.rules[0], "");
    assert(!MSG(BOOL, rulesUI.save, "isEnabled") && !MSG(BOOL, rulesUI.conflict, "isHidden"));
    assert(!strcmp(MSG(const char *, GET(rulesUI.panel.hintLabel, "stringValue"), "UTF8String"), "Esc Back"));
    captureRulesView("rules_conflict", true);
    captureRulesView("rules_conflict", false);
    assert(handleRuleKey(kVK_Escape, 0) && cfg.ruleCount == 1);
    // Add two more realistic rules to verify library & dynamic sizing
    WindowRule extras[3] = {
        cfg.rules[0],
        {.app = "com.apple.finder", .workspace = "1", .layout = "floating"},
        {.app = "com.apple.Safari", .workspace = "2", .layout = ""},
    };
    assert(!saveWindowRules(tmp, &cfg, extras, 3));
    refreshRules(0);
    assert(rulesUI.rows == 3);
    captureRulesView("rules_library", true);
    captureRulesView("rules_library", false);
    // Verify workspace search matches workspace field
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR("2"));
    refreshRules(-1);
    assert(rulesUI.rows == 1 && rulesUI.visibleRules[0] == 2);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR(""));
    refreshRules(0);
    // Verify Test Rule compact aligned summary
    runTestRule(0);
    assert(rulesUI.page == RulesTest);
    assert(ONE(BOOL, GET(rulesUI.message, "stringValue"), "containsString:", id, STR("Condition")));
    assert(ONE(BOOL, GET(rulesUI.message, "stringValue"), "containsString:", id, STR("Behavior")));
    captureRulesView("rules_test", true);
    captureRulesView("rules_test", false);
    assert(handleRuleKey(kVK_Escape, 0) && rulesUI.page == RulesList);
    // Verify disabled state styling
    changeRules(NULL, sel_registerName("toggleSelectedRule:"), NULL);
    assert(cfg.rules[0].disabled);
    captureRulesView("rules_disabled", true);
    captureRulesView("rules_disabled", false);
    assert(handleRuleKey(kVK_ANSI_N, 1UL << 20));
    assert(ONE(BOOL, rulesUI.ruledPaths, "containsObject:", id, GET(ruleURL(STR("com.apple.Terminal")), "path")));
    assert(handleRuleKey(kVK_Escape, 0));
    assert(handleRuleKey(kVK_ANSI_D, 1UL << 20) && rulesUI.page == RulesEditor && rulesUI.editing == 3);
    assert(handleRuleKey(kVK_Escape, 0) && cfg.ruleCount == 3);
    assert(handleRuleKey(kVK_Delete, 1UL << 20) && rulesUI.deleting == 0);
    assert(handleRuleKey(kVK_Escape, 0) && cfg.ruleCount == 3);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR("no such application"));
    refreshRules(-1);
    assert(!rulesUI.rows && rulesUI.page == RulesList);
    ONE(void, rulesUI.panel.searchField, "setStringValue:", id, STR(""));
    refreshRules(0);
    assert(!saveWindowRules(tmp, &cfg, NULL, 0));
    refreshRules(-1);
    assert(rulesUI.page == RulesPicker);
    closeRules();
    assert(!rulesUI.visible && !rulesUI.monitor && !rulesUI.rows);
    assert(!unlink(tmp));
    strlcpy(path, oldPath, sizeof path);
    useStarter = starter;
}

// A lone tile exercises queue draining at a boundary without making AX calls.
static void checkScrollQueue(void) {
    assert(!n && !pending && !cfg.count);
    cfg.count = 2;
    cfg.binds[0] = (Binding){.count = 1, .cmd = {"focus right"}};
    cfg.binds[1] = (Binding){.count = 1, .cmd = {"focus left"}};
    wins[0] = (Window){.rank = 1, .ws = current, .desktop = activeDesktop};
    n = 1;
    EventRef events[10];
    EventQueueRef queue = GetMainEventQueue();
    for (int j = 0; j < 10; j++) {
        assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &events[j]));
        EventHotKeyID key = {0x41455243, j == 8};
        assert(!SetEventParameter(events[j], kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
        assert(!PostEventToQueue(queue, events[j], kEventPriorityHigh));
    }
    checkBinding(0);
    assert(!IsEventInQueue(queue, events[6]) && IsEventInQueue(queue, events[7]));
    checkBinding(0);
    assert(!IsEventInQueue(queue, events[7]) && IsEventInQueue(queue, events[8]));
    for (int j = 0; j < 10; j++) {
        if (j >= 8)
            assert(!RemoveEventFromQueue(queue, events[j]));
        ReleaseEvent(events[j]);
    }
    wins[0] = (Window){0};
    cfg.count = n = 0;
}
static void mapProfile(void) {
    const int counts[] = {1, 3, 5, 10, 20, 50};
    ScrollItem list[50];
    for (int i = 0; i < 50; i++)
        list[i] = (ScrollItem){(uint32_t)i + 1, getpid(), i < 3, i == 0};
    for (int c = 0; c < 6; c++) {
        int count = counts[c];
        showWindowMap(list, count);
        waitForDisplay(.05);
        for (int changes = 0; changes < 2; changes++) {
            double footprint[2];
            uint64_t start = 0;
            for (int j = 0; j <= 1000; j++) {
                if (j == 0 || j == 1000) {
                    struct rusage_info_v4 info;
                    assert(!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&info));
                    footprint[j / 1000] = info.ri_phys_footprint / 1048576.;
                    if (j)
                        break;
                    start = timerNow();
                }
                id inner = GET(CLS("NSAutoreleasePool"), "new");
                list[1].focused = changes && j % 2 == 0;
                list[0].focused = !list[1].focused;
                showWindowMap(list, count);
                MSG(void, inner, "drain");
            }
            printf("map %d changed=%d %.3f us/call %.3f-%.3f MiB\n", count, changes, (timerNow() - start) / 1e6,
                   footprint[0], footprint[1]);
        }
    }
    showWindowMap(NULL, 0);
    waitForDisplay(1.3);
    assert(!windowMap.waiting && !windowMap.expires);
}
// Substitute workspace preferences only in this disposable process.
static BOOL enabledPreference(id self, SEL action) {
    (void)self;
    (void)action;
    return YES;
}
// Capture only the fixture's own AppKit windows, including transient menu panels.
static void captureLayoutPopup(const char *name, long action) {
    const char *dir = getenv("ORBIT_LAYOUT_CAPTURE");
    if (!dir || !*dir)
        return;
    id old = GET(GET(app, "appearance"), "retain");
    for (int dark = 0; dark < 2; dark++) {
        id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                            STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
        ONE(void, app, "setAppearance:", id, appearance);
        ONE(void, library.chrome.panel, "setAppearance:", id, appearance);
        ONE(void, GET(library.chrome.panel, "contentView"), "setAppearance:", id, appearance);
        id popup = ONE(id, library.chrome.listView, "viewWithTag:", long, SavedTrigger);
        bool file = action == SavedAdd || action == SavedImport || action == SavedExport;
        id menu = action == SavedTrigger                                  ? GET(popup, "menu")
                  : file || action == SavedCustom || action == SavedTitle ? NULL
                                                                          : libraryMenu(action);
        if (action == SavedDisplay) {
            id items = GET(libraryMenu(SavedPosition), "itemArray");
            for (long j = 0; j < countOf(items); j++) {
                id sub = GET(at(items, j), "submenu");
                if (sub) {
                    menu = sub;
                    break;
                }
            }
        }
        CFRunLoopTimerRef timer = CFRunLoopTimerCreateWithHandler(
            NULL, CFAbsoluteTimeGetCurrent() + (file ? .85 : .65), 0, 0, 0, ^(CFRunLoopTimerRef t) {
              (void)t;
              id panel = GET(app, "modalWindow");
              if (menu) {
                  id windows = GET(app, "windows");
                  for (long i = 0; i < countOf(windows); i++) {
                      id w = at(windows, i);
                      if (MSG(BOOL, w, "isVisible") && w != library.chrome.panel &&
                          MSG(long, w, "level") >= MSG(long, library.chrome.panel, "level") &&
                          rect(w, "frame").size.width > 90) {
                          panel = w;
                          break;
                      }
                  }
              }
              if (panel && !file)
                  capturePanelView(panel, name, dark, dir);
              if (panel && (menu || file))
                  captureLayoutWindow(panel, name, dark, dir);
              if (menu)
                  MSG(void, menu, "cancelTracking");
              else if (file && panel)
                  ONE(void, panel, "cancel:", id, NULL);
              else
                  MSG(void, app, "abortModal");
            });
        CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
        if (menu)
            ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
                menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, CGPointMake(26, 22),
                library.chrome.listView);
        else
            libraryAction(action);
        CFRunLoopTimerInvalidate(timer);
        CFRelease(timer);
    }
    ONE(void, app, "setAppearance:", id, old);
    MSG(void, old, "release");
}
static void testLibrary(void) {
    assert(MSG(long, snappingItem, "state") && !MSG(BOOL, pickerEntry, "isHidden"));
    CGRect second = CGRectMake(-1920, 32, 1920, 1080);
    CGRect right = restoredFrame(CGRectMake(.5, 0, .5, 1), second);
    assert(CGRectEqualToRect(right, CGRectMake(-960, 32, 960, 1080)));
    assert(CGRectEqualToRect(relativeFrame(right, second), CGRectMake(.5, 0, .5, 1)));
    showLibrary(NULL, -1);
    captureLibrary("empty");
    libraryAction(SavedBlank);
    assert(library.draft && !library.expanded && !MSG(BOOL, library.primary, "isEnabled"));
    captureLibrary("custom");
    addLayoutApp(STR("com.apple.Terminal"), STR("Terminal"));
    refreshLibrary();
    libraryAction(SavedAnother);
    assert(countOf(library.indices) == 2);
    libraryAction(SavedPosition + PositionCount - 1);
    assert(ONE(BOOL, positionName(librarySelection()), "isEqual:", id, STR("Center")));
    captureLibrary("multiple-windows");
    libraryAction(SavedInclude + 1);
    captureLibrary("excluded");
    libraryAction(SavedInclude + 1);
    libraryAction(SavedRemove);
    assert(countOf(library.indices) == 1);
    captureLibrary("remove-window");
    closeLibrary();
    const char *names[] = {"Development", "Research", "Meetings"};
    const char *apps[] = {"Zed", "Google Chrome", "Terminal"};
    const char *bundles[] = {"dev.zed.Zed", "com.google.Chrome", "com.apple.Terminal"};
    unsigned codes[] = {kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3};
    for (int k = 0; k < 3; k++) {
        id draft = GET(CLS("NSMutableDictionary"), "dictionary"), rows = GET(CLS("NSMutableArray"), "array");
        put(draft, "windows", rows);
        for (int i = 0; i < (k == 2 ? 2 : 3); i++) {
            id row = GET(CLS("NSMutableDictionary"), "dictionary");
            put(row, "bundle", STR(bundles[i]));
            put(row, "name", STR(apps[i]));
            put(row, "display", screenIdentifier(0));
            setLayoutRect(row, k == 1   ? positionRatio(8 + i)
                               : k == 2 ? positionRatio(i)
                               : i      ? CGRectMake(.6, (i - 1) * .5, .4, .5)
                                        : CGRectMake(0, 0, .6, 1));
            ONE(void, rows, "addObject:", id, row);
        }
        showLibrary(draft, -1);
        ONE(void, library.chrome.searchField, "setStringValue:", id, STR(names[k]));
        libraryChanged(NULL, NULL, NULL);
        libraryAction(SavedRecord);
        assert(libraryKey(codes[k], 3UL << 18));
        assert(libraryKey(kVK_Return, 0));
        assert(!library.chrome.panel && countOf(layoutLibrary()) == k + 1);
    }
    assert(!savedKeyAvailable(kVK_LeftArrow, controlKey | optionKey, -1));
    assert(!savedKeyAvailable(kVK_ANSI_N, cmdKey, -1));
    assert(!savedKeyAvailable(codes[0], controlKey | optionKey, 1));
    showLibrary(NULL, -1);
    captureLibrary("picker");
    captureLayoutPopup("create-menu", SavedCreate);
    captureLayoutPopup("more-menu", SavedMore);
    if (getenv("ORBIT_LAYOUT_WINDOWS")) {
        captureLayoutPopup("import", SavedImport);
        captureLayoutPopup("export", SavedExport);
    }
    ONE(void, library.chrome.searchField, "setStringValue:", id, STR("No results"));
    libraryChanged(NULL, NULL, NULL);
    captureLibrary("no-results");
    ONE(void, library.chrome.searchField, "setStringValue:", id, STR("terminal"));
    libraryChanged(NULL, NULL, NULL);
    assert(countOf(library.indices) == 2);
    captureLibrary("app-search");
    ONE(void, library.chrome.searchField, "setStringValue:", id, STR("research"));
    libraryChanged(NULL, NULL, NULL);
    assert(countOf(library.indices) == 1 && libraryIndex() == 1);
    ONE(void, library.chrome.searchField, "setStringValue:", id, STR(""));
    libraryChanged(NULL, NULL, NULL);
    assert(libraryKey(kVK_Space, 0) && library.preview);
    captureLibrary("preview");
    assert(libraryKey(kVK_Escape, 0) && !library.preview);
    libraryAction(SavedEdit);
    captureLibrary("editor");
    if (getenv("ORBIT_LAYOUT_WINDOWS"))
        captureLayoutPopup("add-app", SavedAdd);
    captureLayoutPopup("positions", SavedPosition);
    captureLayoutPopup("target-display", SavedDisplay);
    captureLayoutPopup("when", SavedTrigger);
    captureLayoutPopup("title", SavedTitle);
    captureLayoutPopup("dimensions", SavedCustom);
    captureLayoutPopup("shortcut-menu", SavedMore);
    libraryAction(SavedRecord);
    captureLibrary("record");
    assert(libraryKey(kVK_ANSI_N, 1UL << 20) && library.recording);
    captureLibrary("conflict");
    assert(libraryKey(kVK_Escape, 0) && !library.recording);
    libraryAction(SavedExpand);
    assert(library.expanded);
    captureLibrary("options");
    for (int i = 0; i < OptionCount; i++)
        libraryAction(SavedOption + i);
    for (int i = 1; i < LayoutTriggerCount; i++) {
        put(library.draft, "trigger", num(i));
        refreshLibrary();
        char name[32];
        snprintf(name, sizeof name, "trigger-%d", i);
        captureLibrary(name);
    }
    id imported = importLayout(library.draft);
    assert(imported && !field(imported, "mods") && !field(imported, "trigger") && integerField(imported, "all"));
    assert(!importLayout(STR("bad")));
    showLibrary(imported, -1);
    captureLibrary("imported-draft");
    put(imported, "windows", STR("bad"));
    assert(!importLayout(imported));
    showLibrary(NULL, -1);
    assert(libraryKey(kVK_DownArrow, 0) && libraryIndex() == 1);
    assert(libraryKey(kVK_ANSI_D, 1UL << 20) && countOf(layoutLibrary()) == 4);
    assert(!integerField(librarySelection(), "mods"));
    assert(libraryKey(kVK_ANSI_E, 1UL << 20) && library.draft);
    assert(layoutRaises(library.draft));
    captureLibrary("duplicate-rename");
    ONE(void, library.chrome.searchField, "setStringValue:", id,
        STR("Research on an external screen with two browser windows"));
    libraryChanged(NULL, NULL, NULL);
    captureLibrary("long-name");
    put(library.draft, "trigger", num(LayoutOpened));
    libraryAction(SavedPosition + 5);
    libraryAction(SavedInclude + 1);
    libraryAction(SavedOption);
    libraryAction(SavedOption + 2);
    assert(libraryKey(kVK_Return, 0));
    assert(integerField(at(layoutLibrary(), 3), "launch") && !layoutRaises(at(layoutLibrary(), 3)));
    assert(triggeredLayout(LayoutOpened, STR("dev.zed.Zed")));
    assert(!triggeredLayout(LayoutOpened, STR("com.google.Chrome")));
    assert(!triggeredLayout(LayoutWake, NULL));
    managementDisabled = false;
    assert(!triggeredLayout(LayoutOpened, STR("dev.zed.Zed")));
    managementDisabled = true;
    showLibrary(NULL, -1);
    for (int i = 0; i < 8; i++)
        assert(libraryKey(kVK_ANSI_D, 1UL << 20));
    captureLibrary("overflow");
    assert(countOf(library.indices) == 12 &&
           rect(library.scroll, "frame").size.height < rect(library.chrome.listView, "frame").size.height);
    for (int i = 0; i < 12; i++)
        assert(libraryKey(kVK_Delete, 1UL << 20));
    assert(!countOf(layoutLibrary()));
    assert(libraryKey(kVK_Escape, 0));
    assert(!savedKeyCount && !library.chrome.panel);
}
static void captureSnappingMenu(id root, const char *dir) {
    // Place the submenu row under the pointer without moving it.
    CGPoint pointer = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    CGRect frame = CGRectMake(round(pointer.x - 152), round(pointer.y - 398), 550, 510);
    id backdrop = pointerOverlay(frame);
    ONE(void, backdrop, "setOpaque:", BOOL, YES);
    ONE(void, backdrop, "setLevel:", long, 3);
    id submenu = GET(snappingGroup, "submenu");
    for (int dark = 0; dark < 2; dark++) {
        id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                            STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
        ONE(void, app, "setAppearance:", id, appearance);
        ONE(void, backdrop, "setBackgroundColor:", id, dark ? clipRgba(.11, .12, .18, 1) : clipRgba(.84, .9, .98, 1));
        MSG(void, backdrop, "orderFrontRegardless");
        waitForDisplay(.15);
        __block bool captured = false;
        CFRunLoopTimerRef capture = CFRunLoopTimerCreateWithHandler(
            NULL, CFAbsoluteTimeGetCurrent() + .85, .35, 0, 0, ^(CFRunLoopTimerRef timer) {
              (void)timer;
              if (captured) {
                  assert(GET(submenu, "highlightedItem") == throwEntry);
                  MSG(void, root, "cancelTrackingWithoutAnimation");
                  return;
              }
              CGRect parent = rect(root, "accessibilityFrame"), child = rect(submenu, "accessibilityFrame");
              assert(GET(root, "highlightedItem") == snappingGroup);
              assert(!CGRectIsEmpty(child) && CGRectContainsRect(frame, child) && CGRectContainsRect(frame, parent));
              assert(captureLayoutWindow(backdrop, "snapping", dark, dir));
              captured = true;
              // Exercise native navigation using only this application's event queue.
              CGKeyCode codes[] = {kVK_RightArrow, kVK_DownArrow};
              for (int k = 0; k < 2; k++) {
                  CGEventRef key = CGEventCreateKeyboardEvent(NULL, codes[k], true);
                  CGEventSetFlags(key, kCGEventFlagMaskSecondaryFn | kCGEventFlagMaskNumericPad);
                  id event = ONE(id, CLS("NSEvent"), "eventWithCGEvent:", CGEventRef, key);
                  ((void (*)(id, SEL, id, BOOL))objc_msgSend)(app, sel_registerName("postEvent:atStart:"), event, NO);
                  CFRelease(key);
              }
            });
        CFRunLoopAddTimer(CFRunLoopGetMain(), capture, kCFRunLoopCommonModes);
        ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
            root, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), snappingGroup,
            CGPointMake(frame.origin.x + 32, CGRectGetMaxY(frame) - 100), NULL);
        CFRunLoopTimerInvalidate(capture);
        CFRelease(capture);
        assert(captured);
    }
    ONE(void, backdrop, "orderOut:", id, NULL);
    MSG(void, backdrop, "release");
}

static void testSnappingMenu(id root) {
    assert(!MSG(BOOL, snappingGroup, "isHidden"));
    assert(ONE(id, root, "itemAtIndex:", long, 5) == pickerEntry &&
           ONE(id, root, "itemAtIndex:", long, 6) == saveEntry &&
           ONE(id, root, "itemAtIndex:", long, 7) == snappingGroup);
    id sub = GET(snappingGroup, "submenu");
    assert(MSG(long, sub, "numberOfItems") == 7 && MSG(BOOL, ONE(id, sub, "itemAtIndex:", long, 3), "isSeparatorItem"));
    const char *names[] = {"Snap Areas",
                           "Window Throw",
                           "Window Stash",
                           "Configure Snap Areas…",
                           "Configure Window Throw…",
                           "Configure Window Stash…"};
    for (int i = 0; i < 6; i++)
        assert(ONE(long, sub, "indexOfItemWithTitle:", id, STR(names[i])) == i + (i >= 3));
    assert(MSG(long, snapAreasEntry, "state") && !MSG(long, throwEntry, "state") && !MSG(long, stashEntry, "state"));
    ONE(void, sub, "performActionForItemAtIndex:", long, 0);
    assert(!snapAreas.enabled && !MSG(long, snapAreasEntry, "state"));
    ONE(void, sub, "performActionForItemAtIndex:", long, 1);
    assert(throwIdleTap && MSG(long, throwEntry, "state") && !stashEnabled());
    ONE(void, sub, "performActionForItemAtIndex:", long, 2);
    assert(stashEnabled() && stashDrag && MSG(long, stashEntry, "state") && !snapAreas.enabled);
    loadSnapAreasPreferences();
    loadThrowOptions();
    assert(!snapAreas.enabled && throwOptions[ThrowEnabled] && stashEnabled());
    ONE(void, sub, "performActionForItemAtIndex:", long, 0);
    assert(snapAreas.enabled && MSG(long, snapAreasEntry, "state"));
    const char *dir = getenv("ORBIT_SNAPPING_MENU");
    if (dir) {
        ONE(void, root, "performActionForItemAtIndex:", long, 5);
        assert(library.chrome.panel && !library.draft);
        closeLibrary();
        ONE(void, root, "performActionForItemAtIndex:", long, 6);
        assert(library.chrome.panel && library.draft);
        closeLibrary();
        captureSnappingMenu(root, dir);
    }
    ONE(void, sub, "performActionForItemAtIndex:", long, 4);
    assert(snapUI.chrome.panel && MSG(long, snapUI.toggle, "state"));
    ONE(void, sub, "performActionForItemAtIndex:", long, 0);
    assert(!MSG(long, snapUI.toggle, "state"));
    ONE(void, snapUI.toggle, "performClick:", id, NULL);
    assert(MSG(long, snapAreasEntry, "state"));
    closeSnapAreas();
    ONE(void, sub, "performActionForItemAtIndex:", long, 5);
    assert(throwUI.surface.panel);
    id toggle = ONE(id, throwUI.surface.fxView, "viewWithTag:", long, ThrowEnabled + 1);
    ONE(void, sub, "performActionForItemAtIndex:", long, 1);
    assert(toggle && !MSG(long, toggle, "state") && !throwIdleTap && !MSG(long, throwEntry, "state"));
    ONE(void, toggle, "performClick:", id, NULL);
    assert(MSG(long, throwEntry, "state"));
    ONE(void, toggle, "performClick:", id, NULL);
    assert(!MSG(long, throwEntry, "state"));
    closeThrowSettings();
    ONE(void, sub, "performActionForItemAtIndex:", long, 6);
    assert(stashUI.surface.panel);
    ONE(void, sub, "performActionForItemAtIndex:", long, 2);
    assert(!stashEnabled() && !stashDrag && !MSG(long, stashEntry, "state") && snapAreas.enabled);
    for (int pass = 0; pass < 2; pass++) {
        id views = GET(stashUI.surface.fxView, "subviews");
        for (long index = 0; index < countOf(views); index++) {
            id control = at(views, index);
            if (ONE(BOOL, control, "isKindOfClass:", Class, CLS("NSSwitch")) && !MSG(long, control, "tag")) {
                ONE(void, control, "performClick:", id, NULL);
                break;
            }
        }
        assert(MSG(long, stashEntry, "state") == !pass && stashEnabled() == !pass);
    }
    closeStashSettings();
}

#include <mach/mach.h>
#include <sys/resource.h>

static struct {
    int count;
    int placedCalls;
    CGWindowID lastWid;
    CGRect lastTarget;
    CGRect lastDisplay;
    bool captureAllowed;
    bool placeSucceeds;
} fakeAssist;

static CGImageRef makeSyntheticWindowThumb(int index) {
    // Mix landscape (16:10) and portrait (3:4) windows to verify aspect-ratio preservation.
    bool portrait = (index % 5 == 1);
    int w = portrait ? 240 : 480, h = portrait ? 320 : 300;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx =
        CGBitmapContextCreate(NULL, (size_t)w, (size_t)h, 8, (size_t)w * 4, space, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    static const CGFloat bg[][3] = {
        {0.97, 0.98, 0.99}, // Chrome-like light page
        {0.11, 0.12, 0.15}, // Terminal-like dark shell
        {0.25, 0.10, 0.27}, // Slack-like sidebar + chat
        {0.14, 0.18, 0.24}, // Code editor
    };
    const CGFloat *c = bg[index % 4];
    CGContextSetRGBFillColor(ctx, c[0], c[1], c[2], 1.);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
    // Window title bar
    CGContextSetRGBFillColor(ctx, index % 4 == 0 ? 0.90 : 0.18, index % 4 == 0 ? 0.91 : 0.19,
                             index % 4 == 0 ? 0.93 : 0.22, 1.);
    CGContextFillRect(ctx, CGRectMake(0, h - 28, w, 28));
    // Traffic light dots
    CGContextSetRGBFillColor(ctx, 1., 0.37, 0.34, 1.);
    CGContextFillEllipseInRect(ctx, CGRectMake(12, h - 19, 10, 10));
    CGContextSetRGBFillColor(ctx, 1., 0.74, 0.18, 1.);
    CGContextFillEllipseInRect(ctx, CGRectMake(28, h - 19, 10, 10));
    CGContextSetRGBFillColor(ctx, 0.15, 0.79, 0.25, 1.);
    CGContextFillEllipseInRect(ctx, CGRectMake(44, h - 19, 10, 10));
    // Content blocks
    if (index % 4 == 2) {
        CGContextSetRGBFillColor(ctx, 0.97, 0.97, 0.98, 1.);
        CGContextFillRect(ctx, CGRectMake(120, 0, w - 120, h - 28));
        CGContextSetRGBFillColor(ctx, 0.85, 0.86, 0.90, 1.);
        for (int r = 0; r < 5; r++)
            CGContextFillRect(ctx, CGRectMake(140, h - 70 - r * 38, 220 + (r % 2) * 80, 16));
    } else {
        CGContextSetRGBFillColor(ctx, index % 4 == 0 ? 0.82 : 0.30, index % 4 == 0 ? 0.84 : 0.34,
                                 index % 4 == 0 ? 0.88 : 0.42, 1.);
        for (int r = 0; r < 6; r++)
            CGContextFillRect(ctx, CGRectMake(24, h - 64 - r * 34, 180 + (r % 3) * 75, 12));
    }
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}

static bool fakeAssistCaptureAllowed(void) { return fakeAssist.captureAllowed; }

static bool fakeAssistPlace(CGWindowID wid, pid_t pid, CGRect target, CGRect display) {
    (void)pid;
    fakeAssist.placedCalls++;
    fakeAssist.lastWid = wid;
    fakeAssist.lastTarget = target;
    fakeAssist.lastDisplay = display;
    return fakeAssist.placeSucceeds;
}

static int fakeAssistDiscover(SnapAssistCandidate *out, int cap, const CGWindowID *placed, int placedCount,
                              CGRect *existing, int *existingCount, int maxExisting, CGRect display) {
    (void)existing;
    (void)maxExisting;
    if (existingCount)
        *existingCount = 0;
    static const char *const titles[] = {"Google Chrome", "Terminal", "Slack", "Notes", "Finder", "Calendar"};
    id icon = indicatorImageAtSize(48.);
    int nOut = 0;
    for (int i = 0; i < fakeAssist.count && nOut < cap; i++) {
        CGWindowID wid = (CGWindowID)(9000 + i);
        bool skip = false;
        for (int p = 0; p < placedCount; p++)
            if (placed[p] == wid)
                skip = true;
        if (skip)
            continue;
        SnapAssistCandidate *c = &out[nOut++];
        memset(c, 0, sizeof *c);
        c->wid = wid;
        c->pid = (pid_t)(40000 + i);
        c->bounds = CGRectMake(display.origin.x + 80 + (i % 4) * 30, display.origin.y + 60, 960, 600);
        c->minimized = (i == 3);
        if (i < 6)
            strlcpy(c->title, titles[i], sizeof c->title);
        else
            snprintf(c->title, sizeof c->title, "Window %d", i + 1);
        strlcpy(c->appName, c->title, sizeof c->appName);
        if (icon)
            c->icon = MSG(id, icon, "retain");
    }
    return nOut;
}

static double currentRssMB(void) {
    struct mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
        return 0.;
    return (double)info.resident_size / (1024. * 1024.);
}

static int cmpDouble(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return da < db ? -1 : da > db ? 1 : 0;
}

static void testSnapAssist(void) {
    // Default off under Snap Areas, persists and resets cleanly.
    snapAreasDefaults(&snapAreas);
    assert(!snapAreas.assist);
    showSnapAreas();
    assert(snapUI.assistToggle && !MSG(long, snapUI.assistToggle, "state"));
    ONE(void, snapUI.assistToggle, "setState:", long, 1);
    snapAreaClick(NULL, NULL, snapUI.assistToggle);
    assert(snapAreas.assist);
    snapAreasDefaults(&snapAreas);
    loadSnapAreasPreferences();
    assert(snapAreas.assist);
    const char *capDir = getenv("ORBIT_SNAP_ASSIST_CAPTURE");
    if (capDir && *capDir) {
        capturePanelView(snapUI.chrome.panel, "snap_areas", true, capDir);
        capturePanelView(snapUI.chrome.panel, "snap_areas", false, capDir);
    }
    closeSnapAreas();

    // Wire deterministic test hooks (no real AX or ScreenCaptureKit side effects).
    assistCaptureAllowedHook = fakeAssistCaptureAllowed;
    assistPlaceWindowHook = fakeAssistPlace;
    assistDiscoverHook = fakeAssistDiscover;
    memset(&fakeAssist, 0, sizeof fakeAssist);
    fakeAssist.count = 4;
    fakeAssist.captureAllowed = false;
    fakeAssist.placeSucceeds = true;

    CGRect screen = CGRectMake(0, 25, 1440, 875);
    CGRect leftHalf = CGRectMake(0, 25, 720, 875);
    CGRect rightHalf = CGRectMake(720, 25, 720, 875);

    // Must NOT open when Window Snapping mode is off.
    bool savedSnapping = snappingEnabled;
    snappingEnabled = false;
    handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
    assert(!assist.chrome.panel);
    snappingEnabled = true;

    // Must NOT open for maximized windows.
    handleSnapAssist((SnapEvent){1001, screen, screen, SnapActMaximize});
    assert(!assist.chrome.panel);

    // Open in right half with permission unavailable -> icon-only fallback (0 thumbs).
    handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
    assert(assist.chrome.panel && assist.count == 4 && assist.selected == 0 && assist.activeThumbs == 0);
    assert(CGRectEqualToRect(assist.regions.rects[0], rightHalf));

    if (capDir && *capDir) {
        capturePanelView(assist.chrome.panel, "snap_assist_fallback", true, capDir);
        static const int counts[] = {1, 2, 3, 4, 6, 9};
        for (int ci = 0; ci < 6; ci++) {
            closeSnapAssist();
            fakeAssist.count = counts[ci];
            handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
            assert(assist.chrome.panel && assist.count == counts[ci]);
            for (int i = 0; i < assist.count; i++) {
                assist.candidates[i].thumb = makeSyntheticWindowThumb(i);
                assist.activeThumbs++;
            }
            ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
            char name[64];
            snprintf(name, sizeof name, "snap_assist_%d", counts[ci]);
            capturePanelView(assist.chrome.panel, name, true, capDir);
            capturePanelView(assist.chrome.panel, name, false, capDir);
        }
        // Also capture 2 windows in a wide bottom-half region (horizontal arrangement).
        closeSnapAssist();
        fakeAssist.count = 2;
        handleSnapAssist((SnapEvent){1001, CGRectMake(0, 25, 1440, 437), screen, SnapActTopHalf});
        for (int i = 0; i < assist.count; i++) {
            assist.candidates[i].thumb = makeSyntheticWindowThumb(i);
            assist.activeThumbs++;
        }
        ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
        capturePanelView(assist.chrome.panel, "snap_assist_2_wide", true, capDir);
        capturePanelView(assist.chrome.panel, "snap_assist_2_wide", false, capDir);

        // Restore 4-window half state for the remaining assertions.
        closeSnapAssist();
        fakeAssist.count = 4;
        handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
        for (int i = 0; i < assist.count; i++) {
            assist.candidates[i].thumb = makeSyntheticWindowThumb(i);
            assist.activeThumbs++;
        }
        ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
        assert(snapAssistKey(kVK_Space, 0) && assist.previewMode);
        capturePanelView(assist.chrome.panel, "snap_assist_preview", true, capDir);
        assert(snapAssistKey(kVK_Space, 0) && !assist.previewMode);
    }

    // Keyboard navigation: Right, Down, Tab, Shift-Tab, Space preview + Esc exits preview first.
    assert(snapAssistKey(kVK_RightArrow, 0) && assist.selected == 1);
    assert(snapAssistKey(kVK_DownArrow, 0) && assist.selected == 3);
    assert(snapAssistKey(kVK_Tab, 0) && assist.selected == 0);
    assert(snapAssistKey(kVK_Tab, 1UL << 17) && assist.selected == 3);
    assert(snapAssistKey(kVK_Space, 0) && assist.previewMode);
    assert(snapAssistKey(kVK_Escape, 0) && !assist.previewMode && assist.chrome.panel);
    // Second Escape dismisses without undoing existing snaps.
    assert(snapAssistKey(kVK_Escape, 0) && !assist.chrome.panel && fakeAssist.placedCalls == 0);

    // Direct 1-9 key selection snaps immediately (including minimized windows).
    handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
    assert(assist.chrome.panel && assist.candidates[3].minimized);
    assert(snapAssistKey(kVK_ANSI_4, 0));
    assert(!assist.chrome.panel && fakeAssist.placedCalls == 1 && fakeAssist.lastWid == 9003 &&
           CGRectEqualToRect(fakeAssist.lastTarget, rightHalf));

    // Multi-step continuation for quarters: 3 remaining slots filled in sequence.
    fakeAssist.placedCalls = 0;
    CGRect topLeft = CGRectMake(0, 25, 720, 437);
    handleSnapAssist((SnapEvent){1001, topLeft, screen, SnapActTopLeft});
    assert(assist.chrome.panel && assist.regions.count == 3 && assist.regionIdx == 0);
    assert(snapAssistKey(kVK_Return, 0)); // fills TR
    assert(assist.chrome.panel && assist.regionIdx == 1 && assist.count == 3);
    assert(snapAssistKey(kVK_Return, 0)); // fills BL
    assert(assist.chrome.panel && assist.regionIdx == 2 && assist.count == 2);
    assert(snapAssistKey(kVK_Return, 0)); // fills BR -> closes cleanly
    assert(!assist.chrome.panel && fakeAssist.placedCalls == 3);

    // Multi-display: secondary display left half -> overlay exclusively on secondary display right half.
    CGRect secondDisplay = CGRectMake(1440, 0, 1920, 1080);
    handleSnapAssist((SnapEvent){2001, CGRectMake(1440, 0, 960, 1080), secondDisplay, SnapActLeftHalf});
    assert(assist.chrome.panel && CGRectEqualToRect(assist.regions.rects[0], CGRectMake(2400, 0, 960, 1080)));
    closeSnapAssist();
    assert(!assist.chrome.panel && assist.count == 0 && assist.activeThumbs == 0);

    // Optional benchmark & leak verification (5, 10, 25, 50 windows + 50 open/dismiss cycles).
    if (getenv("ORBIT_SNAP_ASSIST_BENCH")) {
        static const int scales[] = {5, 10, 25, 50};
        puts("Snap Assist benchmark (open latency, CPU, RSS delta, AX calls):");
        for (int s = 0; s < 4; s++) {
            fakeAssist.count = scales[s];
            double times[20];
            struct rusage r0, r1;
            getrusage(RUSAGE_SELF, &r0);
            double rss0 = currentRssMB();
            for (int it = 0; it < 20; it++) {
                uint64_t t0 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
                handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
                uint64_t t1 = clock_gettime_nsec_np(CLOCK_MONOTONIC);
                times[it] = (double)(t1 - t0) / 1e6;
                closeSnapAssist();
            }
            getrusage(RUSAGE_SELF, &r1);
            double rss1 = currentRssMB();
            qsort(times, 20, sizeof(double), cmpDouble);
            double cpuMs =
                ((r1.ru_utime.tv_sec - r0.ru_utime.tv_sec) + (r1.ru_stime.tv_sec - r0.ru_stime.tv_sec)) * 1000. +
                ((r1.ru_utime.tv_usec - r0.ru_utime.tv_usec) + (r1.ru_stime.tv_usec - r0.ru_stime.tv_usec)) / 1000.;
            printf("  windows=%2d  p50=%.2fms  p95=%.2fms  max=%.2fms  cpu=%.2fms  rss_delta=%+.2fMB  ax_calls=0\n",
                   scales[s], times[10], times[18], times[19], cpuMs, rss1 - rss0);
        }
        // Leak check: 50 repeated open + thumbnail + navigate + dismiss cycles.
        fakeAssist.count = 16;
        double rssBefore = currentRssMB();
        for (int cycle = 0; cycle < 50; cycle++) {
            id cyclePool = GET(CLS("NSAutoreleasePool"), "new");
            handleSnapAssist((SnapEvent){1001, leftHalf, screen, SnapActLeftHalf});
            for (int i = 0; i < assist.count && i < 8; i++) {
                assist.candidates[i].thumb = makeSyntheticWindowThumb(i);
                assist.activeThumbs++;
            }
            snapAssistKey(kVK_RightArrow, 0);
            snapAssistKey(kVK_Space, 0);
            snapAssistKey(kVK_Escape, 0);
            snapAssistKey(kVK_Escape, 0);
            assert(!assist.chrome.panel && assist.count == 0 && assist.activeThumbs == 0 && !assist.localMonitor &&
                   !assist.globalMonitor);
            MSG(void, cyclePool, "drain");
        }
        double rssAfter = currentRssMB();
        printf("  leak_check(50 cycles): activeThumbs=%d panel=%p rss_before=%.2fMB rss_after=%.2fMB delta=%+.2fMB\n",
               assist.activeThumbs, (void *)assist.chrome.panel, rssBefore, rssAfter, rssAfter - rssBefore);
    }

    assistCaptureAllowedHook = NULL;
    assistPlaceWindowHook = NULL;
    assistDiscoverHook = NULL;
    snappingEnabled = savedSnapping;
    snapAreasDefaults(&snapAreas);
    saveSnapAreasPreferences();
}

static void testSnapAreas(void) {
    assert(snapAreasEntry && !MSG(BOOL, snappingGroup, "isHidden"));
    snapAreasDefaults(&snapAreas);
    assert(snapAreas.enabled && snapAreas.haptics && snapAreas.animate && snapAreas.distance == 12 &&
           snapAreas.modifier == 0);
    assert(snapAreas.actions[SnapLeft] == SnapActLeftHalf && snapAreas.actions[SnapTop] == SnapActMaximize &&
           snapAreas.actions[SnapBottom] == SnapActBottomHalf && snapAreas.actions[SnapTopLeft] == SnapActTopLeft &&
           snapAreas.actions[SnapBottomRight] == SnapActBottomRight);
    CGRect mon = CGRectMake(-1920, 32, 1920, 1080);
    assert(snapZoneAt(CGPointMake(-1915, 500), mon, 12) == SnapLeft);
    assert(snapZoneAt(CGPointMake(-1910, 500), mon, 6) == SnapZoneCount);
    assert(snapZoneAt(CGPointMake(-1900, 500), mon, 24) == SnapLeft);
    assert(snapZoneAt(CGPointMake(-1915, 40), mon, 12) == SnapTopLeft);
    assert(snapZoneAt(CGPointMake(-5, 1105), mon, 12) == SnapBottomRight);
    assert(snapZoneAt(CGPointMake(-960, 35), mon, 12) == SnapTop);
    assert(snapZoneAt(CGPointMake(-960, 1108), mon, 12) == SnapBottom);
    assert(snapZoneAt(CGPointMake(-960, 540), mon, 12) == SnapZoneCount);
    CGRect twoThirds = snapActionFrame(SnapActLeftTwoThirds, CGRectZero, mon, CGRectZero);
    assert(CGRectEqualToRect(twoThirds, CGRectMake(-1920, 32, 1280, 1080)));
    CGRect rightTwoThirds = snapActionFrame(SnapActRightTwoThirds, CGRectZero, mon, CGRectZero);
    assert(CGRectEqualToRect(rightTwoThirds, CGRectMake(-1280, 32, 1280, 1080)));
    CGRect custom = snapActionFrame(SnapActCustom, CGRectZero, mon, CGRectMake(.1, .1, .6, .8));
    assert(CGRectEqualToRect(custom, CGRectMake(-1728, 140, 1152, 864)));
    assert(CGRectIsEmpty(snapActionFrame(SnapActNone, CGRectZero, mon, CGRectZero)));

    showSnapAreas();
    assert(snapUI.chrome.panel && snapUI.selected == SnapLeft);
    assert(snapAreaKey(kVK_UpArrow, 0) && snapUI.selected == SnapTopLeft);
    assert(snapAreaKey(kVK_RightArrow, 0) && snapUI.selected == SnapTop);
    assert(snapAreaKey(kVK_DownArrow, 0) && snapUI.selected == SnapBottom);
    assert(snapAreaKey(kVK_Tab, 0) && snapUI.selected == SnapBottomRight);
    snapAreaClick(NULL, NULL, snapUI.zoneBtns[SnapLeft]);
    assert(snapUI.selected == SnapLeft);

    id popup = snapUI.actionPopup;
    ONE(BOOL, popup, "selectItemWithTag:", long, SnapActLeftTwoThirds);
    snapAreaClick(NULL, NULL, popup);
    assert(snapAreas.actions[SnapLeft] == SnapActLeftTwoThirds);
    ONE(void, snapUI.toggle, "setState:", long, 0);
    snapAreaClick(NULL, NULL, snapUI.toggle);
    assert(!snapAreas.enabled && !MSG(long, snapAreasEntry, "state"));
    ONE(void, snapUI.toggle, "setState:", long, 1);
    snapAreaClick(NULL, NULL, snapUI.toggle);
    assert(snapAreas.enabled);

    id dummy = GET(CLS("NSMenuItem"), "new");
    ONE(void, dummy, "setTag:", long, SnapToggleHaptics);
    snapAreaClick(NULL, NULL, dummy);
    ONE(void, dummy, "setTag:", long, SnapToggleAnimate);
    snapAreaClick(NULL, NULL, dummy);
    ONE(void, dummy, "setTag:", long, SnapDistBase + 24);
    snapAreaClick(NULL, NULL, dummy);
    ONE(void, dummy, "setTag:", long, SnapModBase + 2);
    snapAreaClick(NULL, NULL, dummy);
    assert(!snapAreas.haptics && !snapAreas.animate && snapAreas.distance == 24 && snapAreas.modifier == optionKey);

    // Reload from preferences to verify automatic persistence.
    snapAreasDefaults(&snapAreas);
    loadSnapAreasPreferences();
    assert(snapAreas.actions[SnapLeft] == SnapActLeftTwoThirds && !snapAreas.haptics && !snapAreas.animate &&
           snapAreas.distance == 24 && snapAreas.modifier == optionKey);

    ONE(void, dummy, "setTag:", long, SnapResetDefaults);
    snapAreaClick(NULL, NULL, dummy);
    MSG(void, dummy, "release");
    assert(snapAreas.actions[SnapLeft] == SnapActLeftHalf && snapAreas.haptics && snapAreas.animate &&
           snapAreas.distance == 12 && snapAreas.modifier == 0);
    assert(snapAreaKey(kVK_Escape, 0) && !snapUI.chrome.panel);
}
int main(void) {
    alarm(getenv("ORBIT_LAYOUT_CAPTURE") ? 120 : 22);
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    MSG(void, app, "finishLaunching");
    if (getenv("ORBIT_MAP_PROFILE")) {
        mapProfile();
        MSG(void, pool, "drain");
        return 0;
    }
    const char *appearance = getenv("ORBIT_MAP_APPEARANCE");
    if (appearance)
        ONE(void, app, "setAppearance:", id, ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR(appearance)));
    if (getenv("ORBIT_MASTER_PICKER")) {
        bool accessible = getenv("ORBIT_MASTER_ACCESSIBILITY") != NULL;
        if (accessible) {
            const char *prefs[] = {"isVoiceOverEnabled", "accessibilityDisplayShouldReduceMotion",
                                   "accessibilityDisplayShouldIncreaseContrast"};
            for (size_t j = 0; j < sizeof prefs / sizeof *prefs; j++) {
                Method m = class_getInstanceMethod(object_getClass(GET(CLS("NSWorkspace"), "sharedWorkspace")),
                                                   sel_registerName(prefs[j]));
                assert(m);
                method_setImplementation(m, (IMP)enabledPreference);
            }
            assert(workspaceHighContrast() && !uiMotionEnabled());
        }
        assert(load("tests/fixtures/example.toml", &cfg) && bindMode(&cfg, "main"));
        assert(defaultAvailable[3] && defaultAvailable[4]);
        if (accessible)
            assert(!layoutKey);
        rejectedSlot = KEYS + 3;
        assert(bindMode(&cfg, "main") && !defaultAvailable[3] && defaultAvailable[4]);
        rejectedSlot = -1;
        cfg.binds[cfg.count++] = (Binding){
            .mode = "main", .key = kVK_ANSI_R, .mods = optionKey | shiftKey, .count = 1, .cmd = {"focus left"}};
        cfg.binds[cfg.count++] =
            (Binding){.mode = "main", .key = kVK_ANSI_G, .mods = optionKey, .count = 1, .cmd = {"master promote"}};
        assert(bindMode(&cfg, "main") && !defaultAvailable[3] && !defaultAvailable[4]);
        char key[80] = {0};
        layoutShortcut("master rotate", key, sizeof key);
        assert(!key[0]);
        layoutShortcut("master promote", key, sizeof key);
        assert(strstr(key, "⌥G"));
        cfg.count -= 2;
        assert(bindMode(&cfg, "main"));
        displayCount = screens(displays);
        assert(displayCount == 1);
        toggleLayoutPicker();
        assert(layoutPicker.visible && layoutPicker.selected == LayoutTiling);
        id masterButton = layoutPicker.options[LayoutMaster];
        layoutHover(masterButton, sel_registerName("mouseEntered:"), NULL);
        layoutHover(masterButton, sel_registerName("mouseExited:"), NULL);
        waitForDisplay(.6);
        assert(!layoutPicker.tip.panel);
        if (accessible) {
            assert(MSG(long, layoutPicker.chrome.panel, "animationBehavior") == 2);
            CGColorRef tint = MSG(CGColorRef, GET(layoutPicker.tint, "layer"), "backgroundColor");
            assert(CGColorGetAlpha(tint) == 1);
        }
        assert(layoutHandleKey(kVK_RightArrow, 0, false) && layoutPicker.selected == LayoutMaster);
        id button = layoutPicker.options[LayoutMaster];
        assert(!layoutPicker.tip.panel);
        waitForDisplay(.12);
        id previousKey = GET(app, "keyWindow");
        assert(MSG(BOOL, layoutPicker.chrome.panel, "isVisible") && !layoutPicker.tip.panel);
        waitForDisplay(.55);
        assert(MSG(BOOL, layoutPicker.tip.panel, "isVisible") &&
               MSG(BOOL, layoutPicker.tip.panel, "ignoresMouseEvents"));
        assert(GET(app, "keyWindow") == previousKey && !MSG(BOOL, layoutPicker.tip.panel, "isKeyWindow"));
        for (int i = 0; i < MasterCount; i++) {
            assert(layoutPicker.orientation == i);
            assert(ONE(BOOL, GET(button, "accessibilityLabel"), "isEqualToString:", id, STR(masterLabels[i])));
            waitForDisplay(.04);
            const char *tip = MSG(const char *, GET(layoutPicker.tip.hintLabel, "stringValue"), "UTF8String");
            assert(strstr(tip, masterLabels[i]) && strstr(tip, "Space to rotate") && strstr(tip, "Promote"));
            assert(layoutHandleKey(kVK_Space, 0, false));
            assert(layoutHandleKey(kVK_Space, 0, true) && layoutPicker.orientation == (i + 1) % MasterCount);
        }
        assert(layoutHandleKey(kVK_Return, 0, false) && workspaceLayout(0) == LayoutMaster);
        assert(!MSG(BOOL, layoutPicker.tip.panel, "isVisible"));
        toggleLayoutPicker();
        assert(layoutHandleKey(kVK_Space, 0, false) && layoutHandleKey(kVK_Escape, 0, false));
        assert(masterOrientation(0) == MasterLeft);
        toggleLayoutPicker();
        assert(layoutHandleKey(kVK_Space, 0, false) && layoutHandleKey(kVK_Return, 0, false));
        assert(masterOrientation(0) == MasterRight);
        tilingPaused = true;
        toggleLayoutPicker();
        assert(!MSG(BOOL, button, "isEnabled"));
        assert(layoutHandleKey(kVK_Space, 0, false) && layoutPicker.orientation == MasterRight);
        assert(layoutHandleKey(kVK_Escape, 0, false));
        puts("Master picker preview, commit, cancel, accessibility labels and disabled state passed");
        MSG(void, pool, "drain");
        return 0;
    }
    ScrollItem mapItems[5];
    for (int j = 0; j < 5; j++)
        mapItems[j] = (ScrollItem){(uint32_t)j + 1, getpid(), j > 0 && j < 4, j == 2};
    showWindowMap(mapItems, 5);
    waitForDisplay(.05);
    assert(MSG(BOOL, windowMap.panel, "isVisible") && windowMap.focus == 2);
    assert(MSG(double, windowMap.icons[0], "alphaValue") == .4);
    assert(MSG(long, windowMap.glass, "material") == UIPopover);
    displayCount = screens(displays);
    if (displayCount == 1) {
        cfg.n = 2;
        setWorkspaceLayout(current, 1);
        checkScrollQueue();
        setWorkspaceLayout(1, 2);
        assert(scrollMode() == 1 && workspaceLayout(1) == 2);
        displayCount = 2;
        setWorkspaceLayout(1, 0);
        assert(!scrollMode() && workspaceLayout(1) == 2);
        displayCount = 1;
        tilingPaused = true;
        setWorkspaceLayout(current, 0);
        tilingPaused = false;
        assert(scrollMode() == 1);
        cfg.n = 0;
        memset(spaces, 0, sizeof spaces);
    }
    if (getenv("ORBIT_MAP_CAPTURE")) {
        id view = windowMap.glass;
        CGRect bounds = rect(view, "bounds");
        id rep = ONE(id, view, "bitmapImageRepForCachingDisplayInRect:", CGRect, bounds);
        ((void (*)(id, SEL, CGRect, id))objc_msgSend)(view, sel_registerName("cacheDisplayInRect:toBitmapImageRep:"),
                                                      bounds, rep);
        id data = ((id (*)(id, SEL, unsigned long, id))objc_msgSend)(
            rep, sel_registerName("representationUsingType:properties:"), 4, GET(CLS("NSDictionary"), "dictionary"));
        assert(((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(data, sel_registerName("writeToFile:atomically:"),
                                                           STR("build/scroll-map.png"), YES));
    }
    if (getenv("ORBIT_MAP_CAPTURE")) {
        for (int j = 0; j < 1000; j++) {
            id inner = GET(CLS("NSAutoreleasePool"), "new");
            mapItems[2].focused = j % 2;
            mapItems[1].focused = !mapItems[2].focused;
            showWindowMap(mapItems, 5);
            if (j % 100 == 99)
                waitForDisplay(.01);
            MSG(void, inner, "drain");
        }
        assert(MSG(unsigned long, GET(windowMap.glass, "subviews"), "count") == 6);
        assert(MSG(unsigned long, GET(GET(windowMap.line, "layer"), "animationKeys"), "count") <= 1);
    }
    id firstIcon = windowMap.icons[0];
    ScrollItem firstItem = mapItems[0];
    mapItems[0] = mapItems[3];
    mapItems[3] = firstItem;
    showWindowMap(mapItems, 5);
    assert(windowMap.icons[3] == firstIcon && MSG(double, firstIcon, "alphaValue") == .4);
    assert(CGRectGetMidX(rect(firstIcon, "frame")) == 8 + windowMap.slot * 3.5);
    assert(MSG(double, windowMap.icons[0], "alphaValue") == 1.);
    waitForDisplay(1.25);
    assert(!MSG(BOOL, windowMap.panel, "isVisible"));
    showWindowMap(mapItems, 2);
    assert(!windowMap.icons[2]);
    showWindowMap(mapItems, 1);
    assert(!windowMap.icons[0] && !windowMap.count);
    assert(!MSG(BOOL, windowMap.panel, "isVisible"));
    if (getenv("ORBIT_MAP_CAPTURE")) {
        MSG(void, pool, "drain");
        return 0;
    }
    assert(updateSessionHold(SystemAsleep, true));
    assert(!updateSessionHold(ScreenLocked, true));
    assert(!updateSessionHold(SessionInactive, true));
    assert(!updateSessionHold(SystemAsleep, false) && sessionLocked);
    assert(!updateSessionHold(ScreenLocked, false) && sessionLocked);
    assert(!updateSessionHold(ScreenLocked, false) && sessionLocked);
    assert(updateSessionHold(SessionInactive, false) && !sessionLocked && wakePending);
    wakePending = false;
    __block int refreshes = 0;
    scheduleWakeRefresh(^{
      refreshes += 10;
    });
    assert(updateSessionHold(ScreenLocked, true));
    assert(updateSessionHold(ScreenLocked, false));
    scheduleWakeRefresh(^{
      refreshes += 100;
    });
    scheduleWakeRefresh(^{
      refreshes++;
    });
    waitForDisplay(1.1);
    assert(refreshes == 1);
    checkQueueOrder();
    assert(CFEqual(actionTitle("resize smart +50"), CFSTR("Grow by 50")));
    assert(CFEqual(actionTitle("resize smart-opposite -25"), CFSTR("Shrink smart-opposite by 25")));
    assert(CFEqual(actionTitle("resize width +00000000000000000000000000000005"), CFSTR("Grow width by 5")));
    assert(CFEqual(actionTitle("resize height -10000"), CFSTR("Shrink height by 10000")));
    assert(load("tests/fixtures/example.toml", &cfg));
    id suite = GET(GET(CLS("NSUUID"), "UUID"), "UUIDString");
    preferences = ONE(id, GET(CLS("NSUserDefaults"), "alloc"), "initWithSuiteName:", id, suite);
    // A shortcut can run without a status item in the disposable live manager.
    queueHUD(NULL);
    waitForDisplay(0.05);
    assert(!hud);
    assert(bindMode(&cfg, "main"));
    menu();
    id entries = GET(item, "menu");
    if (getenv("ORBIT_SNAPPING_MENU")) {
        managementDisabled = true;
        setSnapping(true);
        testSnappingMenu(entries);
        setSnapping(false);
        ONE(void, preferences, "removePersistentDomainForName:", id, suite);
        MSG(void, pool, "drain");
        return 0;
    }
    id settings = ONE(id, entries, "itemWithTitle:", id, STR("Settings"));
    id options = GET(settings, "submenu");
    assert(managementItem && MSG(long, managementItem, "state"));
    assert(MSG(BOOL, snappingGroup, "isHidden") && MSG(BOOL, layoutSeparator, "isHidden"));
    id modes = GET(ONE(id, options, "itemWithTitle:", id, STR("Window Management")), "submenu");
    assert(MSG(long, modes, "numberOfItems") == 3 && GET(snappingItem, "menu") == modes);
    put(preferences, "WindowSnapping", num(1));
    loadWindowPreferences();
    assert(!managementDisabled && !snappingEnabled);
    ONE(void, preferences, "removeObjectForKey:", id, STR("WindowSnapping"));
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), YES,
                                                STR("DisableWindowManagement"));
    loadWindowPreferences();
    assert(managementDisabled && !snappingEnabled);
    ONE(void, preferences, "removeObjectForKey:", id, STR("DisableWindowManagement"));
    loadWindowPreferences();
    assert(!managementDisabled && !snappingEnabled);
    if (loginItem)
        assert(ONE(long, options, "indexOfItemWithTitle:", id, STR("Window Management")) ==
               menuActionIndex(options, "toggleLogin:") + 1);
    managementDisabled = true;
    assert(bindMode(&cfg, "main"));
    updateManagementMenu();
    updateToolKeys();
    id statusBtn = GET(item, "button");
    assert(!MSG(long, managementItem, "state") && !indicatorTitle[0] && GET(statusBtn, "image"));
    assert(CGSizeEqualToSize(MSG(CGSize, GET(statusBtn, "image"), "size"), CGSizeMake(16., 16.)));
    {
        unsigned char px[16 * 16 * 4] = {0};
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef ctx = CGBitmapContextCreate(px, 16, 16, 8, 16 * 4, cs, kCGImageAlphaPremultipliedLast);
        CGImageRef cg = ((CGImageRef (*)(id, SEL, CGRect *, id, id))objc_msgSend)(
            GET(statusBtn, "image"), sel_registerName("CGImageForProposedRect:context:hints:"), NULL, NULL, NULL);
        assert(cg);
        CGContextDrawImage(ctx, CGRectMake(0, 0, 16, 16), cg);
        unsigned char *left = &px[(8 * 16 + 3) * 4];
        // Stable uses the blue mark (green > red); Local uses purple (red > green).
        assert(left[3] > 200 && left[1] > left[0]);
        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
    }
    assert(MSG(long, statusBtn, "imagePosition") == 1);
    assert(!GET(statusBtn, "appearance"));
    assert(!MSG(CGColorRef, GET(statusBtn, "layer"), "backgroundColor"));
    assert(MSG(double, GET(statusBtn, "layer"), "cornerRadius") == 0.);
    assert(!MSG(long, GET(statusBtn, "title"), "length"));
    for (int i = 0; i < 5; i++)
        assert(MSG(BOOL, ONE(id, entries, "itemAtIndex:", long, i), "isHidden"));
    assert(MSG(BOOL, positionItem, "isHidden") && MSG(BOOL, workspaceHUDItem, "isHidden"));
    assert(!switcherKey && !layoutKey && !createRuleKey && !refs[0]);
    put(preferences, "DisableWindowManagement", num(1));
    setSnapping(true);
    loadWindowPreferences();
    assert(snappingEnabled && managementDisabled);
    assert(CGSizeEqualToSize(MSG(CGSize, GET(statusBtn, "image"), "size"), CGSizeMake(16., 16.)) &&
           MSG(long, statusBtn, "imagePosition") == 1 && !MSG(CGColorRef, GET(statusBtn, "layer"), "backgroundColor"));
    testSnappingMenu(entries);
    testLibrary();
    testSnapAreas();
    testSnapAssist();
    assert(throwEntry && !MSG(BOOL, throwEntry, "isHidden"));
    openThrowSettings(GET(throwEntry, "target"), NULL, NULL);
    assert(throwUI.surface.panel && !throwOptions[ThrowEnabled] && !throwIdleTap);
    id sections = ONE(id, throwUI.surface.fxView, "viewWithTag:", long, ThrowEnd + 2);
    CGRect initialThrowFrame = rect(throwUI.surface.panel, "frame");
    for (int section = 3; section >= 1; section--) {
        ONE(void, sections, "setSelectedSegment:", long, section);
        changeThrow(NULL, NULL, sections);
        assert(throwUI.tabs == sections && GET(sections, "window") == throwUI.surface.panel);
        assert(CGRectGetMaxY(rect(throwUI.surface.panel, "frame")) == CGRectGetMaxY(initialThrowFrame));
        assert((ONE(id, throwUI.rows, "viewWithTag:", long, ThrowLong + 1) != NULL) == (section == 2));
    }
    assert(throwUI.section == 1);
    id rightAction = ONE(id, throwUI.surface.fxView, "viewWithTag:", long, ThrowDirections + 1);
    assert(MSG(long, rightAction, "indexOfSelectedItem") == ManualRight);
    ONE(void, rightAction, "selectItemAtIndex:", long, ManualCenter);
    changeThrow(NULL, NULL, rightAction);
    closeThrowSettings();
    loadThrowOptions();
    assert(throwOptions[ThrowDirections] == ManualCenter && !throwIdleTap && !throwUI.monitor && !throwUI.outside);
    ONE(void, preferences, "removeObjectForKey:", id, STR("WindowThrowV1"));
    assert(!stashEnabled());
    openStashSettings(NULL, NULL, NULL);
    assert(stashUI.surface.panel);
    stashSave("enabled", num(1));
    drawStashSettings();
    for (int i = 0; i < 2; i++)
        capturePanelView(stashUI.surface.panel, "stash", i, getenv("ORBIT_STASH_CAPTURE"));
    CGRect mockDisplays[] = {CGRectMake(-1440, 25, 1440, 800), CGRectMake(0, 25, 1440, 800)};
    CGRect highlight = CGRectZero;
    stashModifier = optionKey;
    stashDistance = 12;
    assert(handleStashDrag(NULL, CGRectZero, CGPointMake(-1, 400), optionKey, false, &highlight, mockDisplays, 2));
    assert(CGRectIsEmpty(highlight));
    assert(handleStashDrag(NULL, CGRectZero, CGPointMake(-1439, 400), optionKey, false, &highlight, mockDisplays, 2));
    assert(!CGRectIsEmpty(highlight));
    assert(!handleStashDrag(NULL, CGRectZero, CGPointMake(-1439, 400), 0, false, &highlight, mockDisplays, 2));
    assert(CGPointEqualToPoint(parkingCorner(mockDisplays, 2), CGPointMake(1439, 824)));
    assert(CGPointEqualToPoint(parkingCorner(mockDisplays, 1), CGPointMake(-1, 824)));
    for (int tag = 8; tag >= 7; tag--) {
        id disclosure = ONE(id, stashUI.surface.fxView, "viewWithTag:", long, tag);
        assert(disclosure);
        stashSetting(NULL, NULL, disclosure);
        assert(stashUI.section == tag);
        for (int i = 0; i < 2; i++)
            capturePanelView(stashUI.surface.panel, tag == 7 ? "shortcuts" : "advanced", i,
                             getenv("ORBIT_STASH_CAPTURE"));
    }
    stashUI.record = ONE(id, stashUI.surface.fxView, "viewWithTag:", long, 10);
    assert(stashUI.record && stashRecordKey(kVK_LeftArrow, 3UL << 18) && stashUI.record);
    assert(stashRecordKey(kVK_ANSI_B, 3UL << 19) && !stashUI.record);
    stashUI.record = ONE(id, stashUI.surface.fxView, "viewWithTag:", long, 11);
    assert(stashRecordKey(kVK_ANSI_B, 3UL << 19) && stashUI.record);
    closeStashSettings();
    put(preferences, "WindowStashV1", NULL);
    bindSavedKeys();
    for (int edge = 0; edge < 4; edge++) {
        CGRect area = CGRectMake(-1440, 25, 1440, 800);
        for (int j = 0; j < 12; j++) {
            CGRect tab = stashTabRect(area, edge, j, 12, true);
            assert(CGRectContainsRect(area, tab));
            assert(stashEdge(CGPointMake(CGRectGetMidX(tab), CGRectGetMidY(tab)), area, 20) == edge);
            if (j)
                assert(!CGRectIntersectsRect(tab, stashTabRect(area, edge, j - 1, 12, true)));
        }
    }
    // Verify Window Stash resting 16x16 Orbit logo -> expanding frosted glass strip & tooltip.
    {
        CGRect area = CGRectMake(0, 25, 1440, 875);
        static const char *const tips[3] = {"Finder — Documents", "Zed — main.c", "System Settings"};
        id icon = indicatorImageAtSize(24.);
        for (int i = 0; i < 3; i++) {
            StashedWindow *w = &stash.windows[stash.count++];
            memset(w, 0, sizeof *w);
            w->pid = (pid_t)(50000 + i);
            w->wid = (CGWindowID)(7000 + i);
            w->area = area;
            w->edge = 0;
            w->icon = icon ? MSG(id, icon, "retain") : NULL;
            strlcpy(w->tooltip, tips[i], sizeof w->tooltip);
        }
        layoutStashTabs();
        assert(stash.stripCount == 1);
        StashEdgeStrip *strip = &stash.strips[0];
        assert(!strip->expanded && strip->restRect.origin.x == 4. && strip->restRect.size.width == 16. &&
               strip->restRect.size.height == 16.);
        assert(!MSG(BOOL, strip->logoView, "isHidden") && MSG(BOOL, strip->stripView, "isHidden"));
        const char *edgeDir = getenv("ORBIT_STASH_EDGE_CAPTURE");
        if (edgeDir && *edgeDir) {
            capturePanelView(strip->panel, "stash_rest", true, edgeDir);
            capturePanelView(strip->panel, "stash_rest", false, edgeDir);
        }
        // Hovering resting logo expands strip without accidentally scheduling window activation.
        CGPoint restPt = CGPointMake(CGRectGetMidX(strip->restRect), CGRectGetMidY(strip->restRect));
        stashPointerWithFlags(5, restPt, false);
        assert(strip->expanded && MSG(BOOL, strip->logoView, "isHidden") && !MSG(BOOL, strip->stripView, "isHidden"));
        assert(strip->stripRect.origin.x == area.origin.x);
        for (int i = 0; i < 3; i++)
            assert(!stash.windows[i].pending);
        // Hovering middle icon highlights it and displays tooltip.
        CGPoint midTab = CGPointMake(CGRectGetMidX(stash.windows[1].tab), CGRectGetMidY(stash.windows[1].tab));
        stashPointerWithFlags(5, midTab, false);
        assert(strip->hovered == 1 && strip->tipPanel && MSG(BOOL, strip->tipPanel, "isVisible"));
        if (edgeDir && *edgeDir) {
            capturePanelView(strip->panel, "stash_expanded", true, edgeDir);
            capturePanelView(strip->panel, "stash_expanded", false, edgeDir);
            capturePanelView(strip->tipPanel, "stash_tooltip", true, edgeDir);
            capturePanelView(strip->tipPanel, "stash_tooltip", false, edgeDir);
        }
        // Keep strip expanded while a window on that edge is revealed.
        stash.windows[1].visible = true;
        stashPointerWithFlags(5, CGPointMake(600, 400), false);
        assert(strip->expanded);
        // Collapse back to Orbit logo once no window is visible and cursor leaves.
        stash.windows[1].visible = false;
        stashPointerWithFlags(5, CGPointMake(600, 400), false);
        assert(!strip->expanded && !MSG(BOOL, strip->logoView, "isHidden") && MSG(BOOL, strip->stripView, "isHidden"));
        // Clean up synthetic stash entries and verify strip disappears completely.
        for (int i = 0; i < stash.count; i++)
            if (stash.windows[i].icon)
                MSG(void, stash.windows[i].icon, "release");
        stash.count = 0;
        layoutStashTabs();
        assert(stash.stripCount == 0);
    }
    ONE(void, preferences, "removeObjectForKey:", id, STR("DisableWindowManagement"));
    assert(tileMonitor && !switcherKey && refs[ManualBase] && !refs[0]);
    setSnapping(false);
    assert(!tileMonitor && !refs[ManualBase] && MSG(BOOL, snappingGroup, "isHidden"));
    assert(captureKey && clipboardKey && snippetKey && taskKeyRef && promptsKey && scratchpadKey);
    for (int i = KEYS; i < KeySlots; i++)
        assert(!refs[i]);
    assert(!runBuiltin(&switcherBinding) && !runBuiltin(&layoutBinding) && !runBuiltin(&createRuleBinding));
    strlcpy(countdown, "12:34", sizeof countdown);
    indicator("9");
    assert(ONE(BOOL, GET(statusBtn, "title"), "hasSuffix:", id, STR("12:34")) &&
           MSG(long, statusBtn, "imagePosition") == 2 && !MSG(CGColorRef, GET(statusBtn, "layer"), "backgroundColor") &&
           MSG(double, item, "length") == -1.);
    countdown[0] = 0;
    indicator("9");
    assert(!MSG(long, GET(statusBtn, "title"), "length") && MSG(long, statusBtn, "imagePosition") == 1 &&
           !MSG(CGColorRef, GET(statusBtn, "layer"), "backgroundColor") && MSG(double, item, "length") == -1.);
    {
        long pomoIdx = menuActionIndex(options, "pomodoro:");
        ONE(void, options, "performActionForItemAtIndex:", long, pomoIdx);
        assert(pomo.settings[TimerVisible] && !strcmp(countdown, "25:00") &&
               ONE(BOOL, GET(statusBtn, "title"), "hasSuffix:", id, STR("25:00")) &&
               MSG(long, statusBtn, "imagePosition") == 2);
        ONE(void, options, "performActionForItemAtIndex:", long, pomoIdx);
        assert(!pomo.settings[TimerVisible] && !countdown[0] && !MSG(long, GET(statusBtn, "title"), "length") &&
               MSG(long, statusBtn, "imagePosition") == 1);
    }
    managementDisabled = false;
    assert(bindMode(&cfg, "main"));
    updateManagementMenu();
    updateToolKeys();
    assert(switcherKey && createRuleKey && refs[0] && indicatorTitle[0]);
    assert(CGSizeEqualToSize(MSG(CGSize, GET(statusBtn, "image"), "size"), CGSizeMake(14., 14.)) &&
           MSG(long, statusBtn, "imagePosition") == 2);
    assert(options && !GET(settings, "offStateImage") && GET(browserMenu, "supermenu") == options);
    long first = menuActionIndex(options, "toggleHUD:");
    assert(first == 1 && ONE(id, options, "itemAtIndex:", long, first + 1) == positionItem);
    assert(ONE(id, options, "itemAtIndex:", long, 0) == history.menuItem);
    assert(!ONE(id, entries, "itemWithTitle:", id, STR("Workspace Overview")));
    id hudItem = ONE(id, options, "itemAtIndex:", long, first);
    id positions = GET(positionItem, "submenu");
    {
        id delegate = GET(entries, "delegate"), button = GET(item, "button"), layer = GET(button, "layer");
        id image = GET(button, "image"), title = GET(button, "title");
        CGRect frame = rect(button, "frame");
        assert(delegate && MSG(CGColorRef, layer, "backgroundColor") && MSG(double, layer, "cornerRadius") == 11. &&
               MSG(BOOL, layer, "masksToBounds"));
        assert(
            ONE(BOOL, GET(GET(button, "appearance"), "name"), "isEqualToString:", id, STR("NSAppearanceNameDarkAqua")));
        ONE(void, delegate, "menuWillOpen:", id, entries);
        assert(!MSG(double, layer, "borderWidth") && MSG(CGColorRef, layer, "backgroundColor"));
        assert(GET(button, "image") == image && ONE(BOOL, title, "isEqual:", id, GET(button, "title")));
        assert(CGRectEqualToRect(frame, rect(button, "frame")));
    }
    CGRect menuScreen = CGRectMake(-1000, 0, 1000, 800);
    CGRect parent = CGRectMake(-600, 200, 253, 222);
    CGRect left = CGRectMake(-708, 250, 113, 82), right = CGRectMake(-352, 250, 113, 82);
    assert(submenuX(parent, left, menuScreen, CGRectZero) == -717);
    assert(submenuX(parent, right, menuScreen, CGRectZero) == -343);
    assert(submenuX(parent, left, CGRectMake(-710, 0, 710, 800), CGRectZero) == left.origin.x);
    assert(submenuX(parent, right, CGRectMake(-1000, 0, 765, 800), CGRectZero) == right.origin.x);
    CGRect rootRight = CGRectMake(-343, 200, 250, 300);
    CGRect rootLeft = CGRectMake(-854, 200, 250, 300);
    assert(submenuX(parent, right, menuScreen, rootRight) == -717);
    assert(submenuX(parent, left, menuScreen, rootLeft) == -343);
    assert(submenuX(parent, right, CGRectMake(-710, 0, 710, 800), rootRight) == -343);
    assert(GET(positions, "delegate") && GET(GET(history.menuItem, "submenu"), "delegate"));
    MSG(void, positions, "update");
    assert(
        ONE(BOOL, GET(ONE(id, positions, "itemAtIndex:", long, 0), "title"), "isEqualToString:", id, STR("Top Left")));
    assert(menuActionIndex(entries, "toggleTiling:") == 2);
    assert(ONE(BOOL, GET(entries, "font"), "isEqual:", id, GET(positions, "font")));
    assert(MSG(double, entries, "minimumWidth") == 0 && MSG(double, positions, "minimumWidth") == 0);
    assert(MSG(BOOL, entries, "showsStateColumn") && MSG(BOOL, positions, "showsStateColumn"));
    assert(ONE(BOOL, GET(hudItem, "title"), "isEqualToString:", id, STR("Show Workspace HUD")));
    assert(MSG(long, hudItem, "state"));
    assert(MSG(long, ONE(id, positions, "itemAtIndex:", long, TopCenter), "state"));
    assert(MSG(BOOL, ONE(id, options, "itemAtIndex:", long, first + 2), "isSeparatorItem"));
    long last = MSG(long, entries, "numberOfItems") - 1;
    assert(MSG(BOOL, ONE(id, entries, "itemAtIndex:", long, last - 1), "isSeparatorItem"));
    assert(ONE(id, entries, "itemAtIndex:", long, last - 2) == settings);
    for (long i = 0; i < MSG(long, options, "numberOfItems"); i++)
        assert(MSG(SEL, ONE(id, options, "itemAtIndex:", long, i), "action") != sel_registerName("welcome:"));
    assert(
        !MSG(BOOL, ONE(id, options, "itemAtIndex:", long, MSG(long, options, "numberOfItems") - 1), "isSeparatorItem"));
    assert(MSG(SEL, ONE(id, entries, "itemAtIndex:", long, last), "action") == sel_registerName("quit:"));
    id rules = GET(ONE(id, entries, "itemAtIndex:", long, 3), "submenu");
    assert(menuActionIndex(rules, "showRules:") == 0 && menuActionIndex(rules, "quickRule:") == 1);
    assert(MSG(BOOL, undoItem, "isHidden") && MSG(BOOL, selectionItem, "isHidden"));
    assert(GET(shortcutWarning, "menu") == options);
    const char *group1[] = {"switcher:", "windowLayout:", "toggleTiling:"};
    for (long i = 0; i < 3; ++i)
        assert(MSG(SEL, ONE(id, entries, "itemAtIndex:", long, i), "action") == sel_registerName(group1[i]));
    assert(
        ONE(BOOL, GET(ONE(id, entries, "itemAtIndex:", long, 0), "keyEquivalent"), "isEqualToString:", id, STR(" ")));
    assert(MSG(unsigned long, ONE(id, entries, "itemAtIndex:", long, 0), "keyEquivalentModifierMask") == (1UL << 19));
    assert(MSG(BOOL, ONE(id, entries, "itemAtIndex:", long, 4), "isSeparatorItem"));
    const char *tools[] = {
        "capture:", "clipboard:",     "snippets:",   "undoExpansion:", "prompts:", "saveSelectionPrompt:",
        "tasks:",   "selectionTask:", "scratchpad:", "openPomodoro:"};
    const char *keys[] = {"x", "v", "s", "", "p", "", "t", "", "n", ""};
    const unsigned long masks[] = {
        (1UL << 17) | (1UL << 20), 3UL << 18, 3UL << 18, 0, 3UL << 18, 0, 3UL << 18, 0, 3UL << 18, 0};
    assert(menuActionIndex(GET(snappingGroup, "submenu"), "openSnapAreas:") == 4);
    assert(menuActionIndex(GET(snappingGroup, "submenu"), "openThrowSettings:") == 5);
    assert(menuActionIndex(GET(snappingGroup, "submenu"), "openStashSettings:") == 6);
    for (long i = 0; i < 10; ++i) {
        id tool = ONE(id, entries, "itemAtIndex:", long, 9 + i);
        assert(MSG(SEL, tool, "action") == sel_registerName(tools[i]));
        assert(ONE(BOOL, GET(tool, "keyEquivalent"), "isEqualToString:", id, STR(keys[i])));
        if (keys[i][0])
            assert(MSG(unsigned long, tool, "keyEquivalentModifierMask") == masks[i]);
    }
    assert(MSG(BOOL, ONE(id, entries, "itemAtIndex:", long, 19), "isSeparatorItem"));
    assert(menuActionIndex(entries, "toggleClipboardPause:") == 20);
    id voiceMenu = GET(ONE(id, entries, "itemAtIndex:", long, 21), "submenu");
    assert(menuActionIndex(voiceMenu, "toggleVoiceTyping:") == 0 && MSG(long, voiceMenu, "numberOfItems") == 5);
    assert(MSG(BOOL, ONE(id, voiceMenu, "itemAtIndex:", long, 1), "isSeparatorItem"));
    // Exercise language persistence without opening the microphone or requesting Apple assets.
    for (int i = 0; i < VoiceLanguageCount; i++) {
        assert(ONE(id, voiceMenu, "itemAtIndex:", long, i + 2) == voiceChoices[i]);
        assert(MSG(SEL, voiceChoices[i], "action") == sel_registerName("chooseVoiceLanguage:"));
        selectVoiceLanguage((VoiceLanguage)i);
        voiceLanguage = VoiceEnglish;
        loadVoicePreference(preferences);
        assert(voiceLanguage == (VoiceLanguage)i);
        for (int j = 0; j < VoiceLanguageCount; j++)
            assert(MSG(long, voiceChoices[j], "state") == (i == j));
    }
    put(preferences, "VoiceLanguage", STR("unknown"));
    loadVoicePreference(preferences);
    assert(voiceLanguage == VoiceEnglish);
    put(preferences, "VoiceLanguage", NULL);
    refreshVoiceChoices();
    assert(MSG(BOOL, ONE(id, entries, "itemAtIndex:", long, 22), "isSeparatorItem"));
    for (long i = 0; i <= last; ++i) {
        id entry = ONE(id, entries, "itemAtIndex:", long, i);
        assert(!GET(entry, "offStateImage") && !GET(entry, "image"));
    }
    {
        int savedN = cfg.n, savedPersistent = cfg.persistent, savedCurrent = current, savedPrevious = previous,
            savedDesktop = activeDesktop;
        char savedName2[32], savedName3[32];
        strlcpy(savedName2, cfg.names[2], sizeof savedName2);
        strlcpy(savedName3, cfg.names[3], sizeof savedName3);
        cfg.persistent = 2;
        cfg.n = 4;
        strlcpy(cfg.names[2], "dev", sizeof cfg.names[2]);
        strlcpy(cfg.names[3], "tmp", sizeof cfg.names[3]);
        activeDesktop = 0;
        current = 0;
        previous = 2;
        n = 5;
        wins[0] = (Window){.desktop = 0, .ws = 0, .pid = 101, .recent = 5};
        wins[1] = (Window){.desktop = 0, .ws = 2, .pid = 202, .recent = 1};
        wins[2] = (Window){.desktop = 0, .ws = 2, .pid = 303, .recent = 9};
        wins[3] = (Window){.desktop = 0, .ws = 2, .pid = 202, .recent = 12};
        wins[4] = (Window){.desktop = 0, .ws = 3, .pid = 404, .minimized = true, .recent = 20};
        WorkspaceEntry rows[SPACES];
        int rowCount = workspaceSnapshot(rows, SPACES);
        assert(rowCount == 3); // persistent "1", "2", occupied dynamic "dev" (excludes minimized-only "tmp")
        assert(rows[0].ws == 0 && rows[0].appCount == 1 && rows[0].windowCount == 1);
        assert(rows[1].ws == 1 && rows[1].appCount == 0 && rows[1].windowCount == 0);
        assert(rows[2].ws == 2 && rows[2].appCount == 2 && rows[2].windowCount == 3);
        assert(rows[2].pids[0] == 202 && rows[2].pids[1] == 303);
        memset(wins, 0, 5 * sizeof *wins);
        n = 0;
        assert(workspaceSnapshot(rows, SPACES) == 2); // Empty dynamic workspaces disappear.
        cfg.n = cfg.persistent = 3;
        strlcpy(boundMode, "main", sizeof boundMode);
        transitionsDisabled = true;
        toggleSwitcher();
        assert(sw.visible && sw.suspendedKeys && switcherItemCount() == 3 && sw.filteredCount == 1 &&
               sw.emptyCount == 2 && sw.origin.ws == 0 && sw.origin.previous == 2);
        assert(sw.rows[switcherRowIndex(sw.selected)].ws == 0 && current == 0);
        assert(switcherHandleKey(kVK_Tab, 0, false) && sw.rows[switcherRowIndex(sw.selected)].ws == 1 && current == 1);
        assert(previous == 2); // Live browsing does not clobber back-and-forth history.
        assert(switcherHandleKey(kVK_RightArrow, 0, false) && sw.rows[switcherRowIndex(sw.selected)].ws == 2 &&
               current == 2);
        assert(switcherHandleKey(kVK_Tab, 0, false) && sw.rows[switcherRowIndex(sw.selected)].ws == 0 && current == 0);
        assert(switcherHandleKey(kVK_LeftArrow, 0, false) && sw.rows[switcherRowIndex(sw.selected)].ws == 2 &&
               current == 2);
        strlcpy(sw.query, "d", sizeof sw.query);
        switcherRebuildFilter(false);
        assert(sw.filteredCount == 1 && sw.emptyCount == 0 && sw.rows[sw.filtered[0]].ws == 2);
        if (displayCount == 1) {
            assert(switcherHandleKey(kVK_ANSI_S, 1UL << 20, false));
            assert(layoutPicker.visible && layoutPicker.ws == 2 && !MSG(BOOL, sw.chrome.panel, "isVisible"));
            assert(layoutHandleKey(kVK_Tab, 1UL << 17, false) && layoutPicker.selected == LayoutManual);
            assert(!workspaceLayout(2));
            assert(layoutHandleKey(kVK_LeftArrow, 0, false) && layoutPicker.selected == LayoutCenter);
            assert(layoutHandleKey(kVK_Escape, 0, false) && !layoutPicker.visible && !workspaceLayout(2));
            assert(sw.visible && sw.selected == 0 && !strcmp(sw.query, "d"));
            toggleLayoutPicker();
            assert(layoutHandleKey(kVK_RightArrow, 0, false) && layoutHandleKey(kVK_Return, 0, false));
            assert(workspaceLayout(2) == LayoutMaster && sw.visible);
            toggleLayoutPicker();
            assert(layoutHandleKey(kVK_Space, 0, false) && layoutPicker.orientation == MasterRight);
            assert(layoutHandleKey(kVK_Escape, 0, false) && masterOrientation(2) == MasterLeft);
            toggleLayoutPicker();
            assert(layoutHandleKey(kVK_Space, 0, false) && layoutHandleKey(kVK_Return, 0, false));
            assert(masterOrientation(2) == MasterRight);
            toggleLayoutPicker();
            assert(layoutHandleKey(kVK_RightArrow, 0, false) && layoutHandleKey(kVK_Return, 0, false));
            assert(workspaceLayout(2) == LayoutSmart && sw.visible);
            toggleLayoutPicker();
            ONE(void, layoutPicker.options[2], "performClick:", id, NULL);
            assert(workspaceLayout(2) == 2 && !layoutPicker.visible);
            toggleLayoutPicker();
            ONE(void, layoutPicker.options[LayoutManual], "performClick:", id, NULL);
            assert(workspaceLayout(2) == LayoutManual && !tilingPaused);
            toggleLayoutPicker();
            ONE(void, layoutPicker.options[0], "performClick:", id, NULL);
            assert(!workspaceLayout(2));
        }
        assert(switcherHandleKey(kVK_Escape, 0, false) && sw.visible && !sw.query[0] && switcherItemCount() == 3);
        assert(switcherHandleKey(kVK_Escape, 0, false) && !sw.visible && !sw.suspendedKeys);
        assert(current == 0 && previous == 2 && !strcmp(boundMode, "main")); // Esc restores starting workspace.
        toggleSwitcher();
        assert(switcherHandleKey(kVK_Tab, 0, false) && current == 1);
        assert(switcherHandleKey(kVK_Return, 0, false) && !sw.visible && current == 1 && previous == 0);
        assert(!workspaceMoveOriginAndFollow(2, sw.origin));
        assert(!transitionAllowed());
        transitionsDisabled = false;
        cfg.n = savedN;
        cfg.persistent = savedPersistent;
        current = savedCurrent;
        previous = savedPrevious;
        activeDesktop = savedDesktop;
        strlcpy(cfg.names[2], savedName2, sizeof cfg.names[2]);
        strlcpy(cfg.names[3], savedName3, sizeof cfg.names[3]);
    }
    rejectedSlot = 1;
    assert(bindMode(&cfg, "main") && refs[0] && !refs[1] && refs[2]);
    updateShortcutWarning(GET(entries, "delegate"));
    assert(!MSG(BOOL, shortcutWarning, "isHidden"));
    id detail = ONE(id, GET(shortcutWarning, "submenu"), "itemAtIndex:", long, 0);
    assert(ONE(BOOL, GET(detail, "title"), "hasPrefix:", id, STR("Option + Shift + 2")));
    rejectedSlot = -1;
    int beforeRetry = mainRegistrations;
    clip.suspendedKeys = true;
    retryShortcuts(NULL, NULL, NULL);
    assert(!refs[1]);
    clip.suspendedKeys = false;
    retryShortcuts(NULL, NULL, NULL);
    assert(refs[1] && mainRegistrations == beforeRetry);
    updateShortcutWarning(GET(entries, "delegate"));
    assert(MSG(BOOL, shortcutWarning, "isHidden"));
    Binding original = cfg.binds[0];
    cfg.binds[0] =
        (Binding){.mode = "main", .key = kVK_Space, .mods = controlKey | optionKey, .count = 1, .cmd = {"workspace 1"}};
    assert(bindMode(&cfg, "main") && refs[0] && !layoutKey);
    cfg.binds[0].key = kVK_ANSI_W;
    strlcpy(cfg.binds[0].cmd[0], "window-layout", sizeof cfg.binds[0].cmd[0]);
    assert(valid(&cfg, "window-layout") && bindMode(&cfg, "main") && !layoutKey);
    updateToolKeys();
    id layoutEntry = ONE(id, entries, "itemAtIndex:", long, 1);
    assert(ONE(BOOL, GET(layoutEntry, "keyEquivalent"), "isEqualToString:", id, STR("w")));
    assert(runBuiltin(&cfg.binds[0]) && layoutPicker.visible && layoutPicker.ws == current);
    assert(layoutHandleKey(kVK_Escape, 0, false) && !sw.visible && !sw.suspendedKeys);
    cfg.binds[0] = original;
    rejectedSlot = KeySlots + 3;
    assert(bindMode(&cfg, "main") && !switcherKey);
    updateToolKeys();
    assert(!MSG(long, GET(ONE(id, entries, "itemAtIndex:", long, 0), "keyEquivalent"), "length"));
    retryShortcuts(NULL, NULL, NULL);
    assert(!switcherKey && shortcutFailures[rejectedSlot].error == eventHotKeyExistsErr);
    rejectedSlot = -1;
    retryShortcuts(NULL, NULL, NULL);
    assert(switcherKey && !shortcutFailures[KeySlots + 3].error);
    rejectedSlot = 3;
    mode("service");
    assert(!strcmp(boundMode, "main") && refs[0] && !refs[3]);
    rejectedSlot = 1;
    rejection = paramErr;
    assert(!bindMode(&cfg, "main") && !refs[0] && !refs[1]);
    rejectedSlot = -1;
    rejection = eventHotKeyExistsErr;
    assert(bindMode(&cfg, "main"));
    assert(defaultAvailable[2] && refs[KEYS + 2]);
    assert(!strcmp(defaults[2].cmd[0], "focus last"));
    cfg.binds[cfg.count++] =
        (Binding){.mode = "main", .key = kVK_ANSI_G, .mods = optionKey, .count = 1, .cmd = {"focus last"}};
    assert(bindMode(&cfg, "main") && !defaultAvailable[2] && !refs[KEYS + 2]);
    cfg.count--;
    assert(bindMode(&cfg, "main") && defaultAvailable[2]);
    cfg.binds[cfg.count++] = (Binding){
        .mode = "main", .key = kVK_ANSI_Comma, .mods = cmdKey | optionKey, .count = 1, .cmd = {"prompt-manager"}};
    assert(bindMode(&cfg, "main"));
    updateToolKeys();
    id prompts = ONE(id, entries, "itemAtIndex:", long, menuActionIndex(entries, "prompts:"));
    assert(ONE(BOOL, GET(prompts, "keyEquivalent"), "isEqualToString:", id, STR(",")));
    assert(MSG(unsigned long, prompts, "keyEquivalentModifierMask") == (3UL << 19));
    cfg.count--;
    assert(bindMode(&cfg, "main"));
    updateToolKeys();
    assert(ONE(BOOL, GET(prompts, "keyEquivalent"), "isEqualToString:", id, STR("p")));
    checkScratchpad(entries);
    ONE(void, entries, "performActionForItemAtIndex:", long, menuActionIndex(entries, "openPomodoro:"));
    waitForDisplay(.05);
    assert(timerShown() && !countdown[0]);
    dismissTimerPopover();
    waitForDisplay(.05);
    checkPomodoro(entries, options, menuActionIndex(options, "pomodoro:"));
    testServiceModeHotkeys();
    setTilingPaused(true);
    assert(!boundMode[0] && manualForID(0) == ManualCount);
    bindManualKeys(&cfg);
    for (int k = 0; k <= ShiftPlus; k++)
        assert(manualIDs[k] == KeySlots);
    setTilingPaused(false);
    strlcpy(boundMode, "main", sizeof boundMode);
    long pauseIndex = menuActionIndex(entries, "toggleTiling:");
    id pauseItem = ONE(id, entries, "itemAtIndex:", long, pauseIndex);
    ONE(void, entries, "performActionForItemAtIndex:", long, pauseIndex);
    assert(tilingPaused && ONE(BOOL, GET(pauseItem, "title"), "isEqualToString:", id, STR("Resume Tiling")));
    ONE(void, entries, "performActionForItemAtIndex:", long, pauseIndex);
    managementDisabled = true;
    assert(bindMode(&cfg, "main"));
    setSnapping(true);
    assert(!tilingPaused && refs[ManualBase] && MSG(long, snappingItem, "state"));
    for (int k = 0; k <= ShiftPlus; k++) {
        EventRef press;
        assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &press));
        EventHotKeyID idKey = {0x41455243, ManualBase + k};
        assert(!SetEventParameter(press, kEventParamDirectObject, typeEventHotKeyID, sizeof idKey, &idKey));
        ManualAction action = ManualCount;
        assert(!bindingFor(press, &action) && action == (ManualAction)(k == ShiftPlus ? ManualGrow : k));
        ReleaseEvent(press);
    }
    rejectManualKeys = true;
    bindManualKeys(&cfg);
    rejectManualKeys = false;
    retryShortcuts(NULL, NULL, NULL);
    for (int k = 0; k <= ShiftPlus; k++)
        assert(manualIDs[k] == (unsigned)(ManualBase + k) && refs[ManualBase + k]);
    Binding savedBindings[2] = {cfg.binds[0], cfg.binds[1]};
    cfg.binds[0] = (Binding){.mode = "main",
                             .mods = controlKey | optionKey,
                             .key = kVK_LeftArrow,
                             .count = 1,
                             .cmd = {"workspace --wrap-around prev"}};
    cfg.binds[1] = (Binding){.mode = "main",
                             .mods = controlKey | optionKey,
                             .key = kVK_RightArrow,
                             .count = 1,
                             .cmd = {"workspace --wrap-around next"}};
    bindManualKeys(&cfg);
    assert(refs[ManualBase] && refs[ManualBase + 1] && manualForID(0) == ManualCount);
    setSnapping(false);
    managementDisabled = false;
    assert(bindMode(&cfg, "main"));
    for (int i = 0; i < 2; i++) {
        assert(refs[i] && manualForID(i) == ManualCount);
        cfg.binds[i] = savedBindings[i];
    }
    assert(bindMode(&cfg, "main"));
    updateManagementMenu();
    for (int k = ManualBase; k < KeySlots; k++)
        assert(!refs[k]);
    assert(!tilingPaused && ONE(BOOL, GET(pauseItem, "title"), "isEqualToString:", id, STR("Pause Tiling")));
    if (__builtin_available(macOS 13.0, *)) {
        id service = GET(CLS("SMAppService"), "mainAppService");
        assert(service);
        id login = ONE(id, options, "itemAtIndex:", long, menuActionIndex(options, "toggleLogin:"));
        assert(MSG(SEL, login, "action") == sel_registerName("toggleLogin:"));
        ONE(void, login, "setState:", long, -1);
        ONE(void, GET(options, "delegate"), "menuNeedsUpdate:", id, options);
        assert(MSG(long, login, "state") == (MSG(long, service, "status") == LoginEnabled));
        testLogin(login);
    }
    CGRect screen = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    // Run the existing Option+1 binding with no real windows attached.
    n = 0;
    EventRef event;
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &event));
    EventHotKeyID key = {0x41455243, 0};
    assert(!SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(!hotkey(NULL, event, NULL));
    waitForDisplay(.1);
    assert(!hud);
    strlcpy(cfg.names[2], "3", sizeof cfg.names[2]);
    cfg.n = 3;
    strlcpy(cfg.binds[0].cmd[0], "workspace 3", sizeof cfg.binds[0].cmd[0]);
    assert(!hotkey(NULL, event, NULL));
    waitForDisplay(.4);
    assert(current == 2 && hud && MSG(BOOL, hud, "isVisible"));
    assert(!MSG(BOOL, hud, "isKeyWindow") && MSG(BOOL, hud, "ignoresMouseEvents"));
    checkHUDLabel("3");
    id panel = hud, backdrop = GET(hud, "contentView");
    CGRect frame = rect(hud, "frame");
    assert(!MSG(BOOL, hud, "hasShadow"));
    assert(MSG(BOOL, GET(backdrop, "layer"), "masksToBounds"));
    strlcpy(cfg.names[1], "dev", sizeof cfg.names[1]);
    strlcpy(cfg.binds[0].cmd[0], "workspace dev", sizeof cfg.binds[0].cmd[0]);
    assert(!hotkey(NULL, event, NULL));
    ReleaseEvent(event);
    waitForDisplay(.4);
    assert(hud == panel && current == 1);
    checkHUDLabel("D");
    assert(GET(hud, "contentView") == backdrop && CGRectEqualToRect(frame, rect(hud, "frame")));
    assert(!strcmp(cfg.names[current], "dev"));
    waitForDisplay(.45);
    assert(!hud);
    for (long i = TopLeft; i <= TopRight; i++) {
        ONE(void, positions, "performActionForItemAtIndex:", long, i);
        for (long j = TopLeft; j <= TopRight; j++)
            assert(MSG(long, ONE(id, positions, "itemAtIndex:", long, j), "state") == (i == j));
        queueHUD(NULL);
        waitForDisplay(.1);
        assert(hud);
        CGRect r = rect(hud, "frame");
        assert(CGRectGetMaxY(r) == CGRectGetMaxY(screen) - 24);
        if (i == TopLeft)
            assert(CGRectGetMinX(r) == CGRectGetMinX(screen) + 24);
        else if (i == TopRight)
            assert(CGRectGetMaxX(r) == CGRectGetMaxX(screen) - 24);
        else
            assert(fabs(CGRectGetMidX(r) - CGRectGetMidX(screen)) <= .5);
    }
    queueHUD(NULL);
    ONE(void, options, "performActionForItemAtIndex:", long, first);
    assert(!hud && !MSG(BOOL, positionItem, "isEnabled") && !MSG(long, hudItem, "state"));
    hudDisabled = false;
    hudPosition = TopCenter;
    MSG(void, preferences, "release");
    preferences = ONE(id, GET(CLS("NSUserDefaults"), "alloc"), "initWithSuiteName:", id, suite);
    loadPanelPreferences();
    assert(hudDisabled && hudPosition == TopRight);
    ONE(void, options, "performActionForItemAtIndex:", long, first);
    assert(MSG(BOOL, positionItem, "isEnabled") && !hudDisabled && hudPosition == TopRight);
    checkRuleEditor(entries);
    ONE(void, preferences, "removePersistentDomainForName:", id, suite);
    MSG(void, preferences, "release");
    // Enabling flattening via reload() must normalize inactive workspaces before any removal.
    char tmp[] = "/tmp/orbit-reload-XXXXXX";
    int fd = mkstemp(tmp);
    assert(fd >= 0);
    close(fd);
    Config savedCfg = cfg;
    char savedPath[sizeof path];
    strlcpy(savedPath, path, sizeof savedPath);
    FILE *f = fopen(tmp, "w");
    assert(f);
    fputs("enable-normalization-flatten-containers = false\n"
          "enable-normalization-opposite-orientation-for-nested-containers = true\n"
          "[mode.main.binding]\nalt-1 = 'workspace 1'\nalt-2 = 'workspace 2'\n",
          f);
    fclose(f);
    assert(load(tmp, &cfg));
    strlcpy(path, tmp, sizeof path);
    memset(desktops, 0, sizeof desktops);
    activeDesktop = 0;
    current = 1;
    Workspace *inactive = &desktops[0].workspaces[0];
    inactive->initialized = true;
    Node *root = &inactive->root;
    root->index = -1;
    root->vertical = false;
    Node *leaves[3];
    for (int i = 0; i < 3; i++) {
        leaves[i] = calloc(1, sizeof *leaves[i]);
        leaves[i]->index = i;
        leaves[i]->weight = 1;
        insertNode(root, NULL, leaves[i]);
    }
    Node *group = wrap(leaves[0], true);
    detach(leaves[1]);
    insertNode(group, NULL, leaves[1]);
    detach(leaves[2]);
    insertNode(group, NULL, leaves[2]);
    assert(!root->vertical && root->first == group && root->last == group);
    f = fopen(tmp, "w");
    assert(f);
    fputs("enable-normalization-flatten-containers = true\n"
          "enable-normalization-opposite-orientation-for-nested-containers = true\n"
          "[mode.main.binding]\nalt-1 = 'workspace 1'\nalt-2 = 'workspace 2'\n",
          f);
    fclose(f);
    reload();
    assert(cfg.flatten && root->vertical && root->first == leaves[0] && root->last == leaves[2]);
    for (int i = 0; i < 3; i++) {
        assert(leaves[i]->parent == root);
        free(leaves[i]);
    }
    unlink(tmp);
    cfg.borderWidth = 2;
    updateTileOverlay(CGRectMake(40, 70, 260, 160), false);
    assert(borderPanel && MSG(BOOL, borderPanel, "ignoresMouseEvents") && !MSG(BOOL, borderPanel, "isKeyWindow"));
    assert(MSG(double, GET(GET(borderPanel, "contentView"), "layer"), "borderWidth") == 2);
    cfg.borderWidth = 0;
    updateTileOverlay(CGRectMake(40, 70, 260, 160), false);
    assert(!MSG(BOOL, borderPanel, "isVisible"));
    updateTileOverlay(CGRectMake(40, 70, 260, 80), true);
    assert(MSG(BOOL, borderPanel, "isVisible"));
    stopTileMonitor();
    assert(!borderPanel);
    cfg = savedCfg;
    strlcpy(path, savedPath, sizeof path);
    MSG(void, pool, "drain");
    puts("HUD, Scratchpad, Pomodoro, menu toggles, positions, preference reload and cleanup passed");
}
