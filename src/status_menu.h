#pragma once

static id positionItem, browserMenu, loginItem;
static id menuEntry(id menu, id target, const char *title, const char *action);
#ifdef ORBIT_RELEASE
// NSMenuItem holds a weak target. Keep one controller for the manager lifetime.
static id updateController, updateItem;
static void addUpdates(id menu) {
    id controller = GET(CLS("SPUStandardUpdaterController"), "alloc");
    SEL init = sel_registerName("initWithUpdaterDelegate:userDriverDelegate:");
    updateController = ((id (*)(id, SEL, id, id))objc_msgSend)(controller, init, NULL, NULL);
    updateItem = menuEntry(menu, updateController, UPDATE_TITLE, "checkForUpdates:");
}
#endif

#include "app/indicator.h"
#include "app/login.h"

static double submenuX(CGRect parent, CGRect child, CGRect screen, CGRect root) {
    const double gap = 4;
    // Continue outwards when AppKit would cover the original menu.
    if (!CGRectIsEmpty(root) && CGRectIntersectsRect(root, child)) {
        double outward = CGRectGetMidX(parent) < CGRectGetMidX(root) ? CGRectGetMinX(parent) - gap - child.size.width
                                                                     : CGRectGetMaxX(parent) + gap;
        if (outward >= CGRectGetMinX(screen) && outward + child.size.width <= CGRectGetMaxX(screen))
            return outward;
    }
    if (CGRectGetMidX(child) < CGRectGetMidX(parent)) {
        double x = CGRectGetMinX(parent) - gap - child.size.width;
        return x >= CGRectGetMinX(screen) ? fmin(child.origin.x, x) : child.origin.x;
    }
    double x = CGRectGetMaxX(parent) + gap;
    return x + child.size.width <= CGRectGetMaxX(screen) ? fmax(child.origin.x, x) : child.origin.x;
}
#include "pomodoro.h"
#include "tasks/panel.h"

#include "app/menu_events.h"
static bool isBrowserApp(id path) {
    id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id, path);
    if (!bundle)
        return false;
    id urlTypes = ONE(id, bundle, "objectForInfoDictionaryKey:", id, STR("CFBundleURLTypes"));
    if (!urlTypes || !ONE(BOOL, urlTypes, "isKindOfClass:", Class, CLS("NSArray")))
        return false;
    long n = MSG(long, urlTypes, "count");
    for (long i = 0; i < n; i++) {
        id entry = ONE(id, urlTypes, "objectAtIndex:", long, i);
        if (!ONE(BOOL, entry, "isKindOfClass:", Class, CLS("NSDictionary")))
            continue;
        id schemes = ONE(id, entry, "objectForKey:", id, STR("CFBundleURLSchemes"));
        if (!schemes || !ONE(BOOL, schemes, "isKindOfClass:", Class, CLS("NSArray")))
            continue;
        bool hasHTTPS = false;
        long sc = MSG(long, schemes, "count");
        for (long j = 0; j < sc; j++) {
            id s = ONE(id, schemes, "objectAtIndex:", long, j);
            if (ONE(BOOL, s, "isKindOfClass:", Class, CLS("NSString")) &&
                ONE(long, s, "caseInsensitiveCompare:", id, STR("https")) == 0) {
                hasHTTPS = true;
                break;
            }
        }
        if (!hasHTTPS)
            continue;
        id rank = ONE(id, entry, "objectForKey:", id, STR("LSHandlerRank"));
        if (rank && ONE(BOOL, rank, "isKindOfClass:", Class, CLS("NSString")) &&
            (ONE(long, rank, "caseInsensitiveCompare:", id, STR("Alternate")) == 0 ||
             ONE(long, rank, "caseInsensitiveCompare:", id, STR("None")) == 0))
            continue;
        return true;
    }
    return false;
}
static void populateBrowserMenu(id target) {
    if (!browserMenu)
        return;
    MSG(void, browserMenu, "removeAllItems");
    id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id fm = GET(CLS("NSFileManager"), "defaultManager");
    id httpsURL = ONE(id, CLS("NSURL"), "URLWithString:", id, STR("https://"));
    id currentURL = ONE(id, ws, "URLForApplicationToOpenURL:", id, httpsURL);
    id currentPath = currentURL ? GET(GET(currentURL, "path"), "stringByStandardizingPath") : NULL;
    id urls = ONE(id, ws, "URLsForApplicationsToOpenURL:", id, httpsURL);
    long n = urls ? MSG(long, urls, "count") : 0;
    id entries = GET(CLS("NSMutableArray"), "array");
    id seen = GET(CLS("NSMutableSet"), "set");
    for (long i = 0; i < n; i++) {
        id url = ONE(id, urls, "objectAtIndex:", long, i);
        id p = GET(GET(url, "path"), "stringByStandardizingPath");
        if (!p || !ONE(BOOL, p, "hasSuffix:", id, STR(".app")) || ONE(BOOL, seen, "containsObject:", id, p))
            continue;
        bool isCurrent = currentPath && ONE(BOOL, p, "isEqualToString:", id, currentPath);
        if (!isCurrent && !isBrowserApp(p))
            continue;
        ONE(void, seen, "addObject:", id, p);
        id name = GET(ONE(id, fm, "displayNameAtPath:", id, p), "stringByDeletingPathExtension");
        if (!name || !MSG(long, name, "length"))
            name = GET(GET(p, "lastPathComponent"), "stringByDeletingPathExtension");
        id entry = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(GET(CLS("NSMenuItem"), "alloc"),
                                                                sel_registerName("initWithTitle:action:keyEquivalent:"),
                                                                name, sel_registerName("selectBrowser:"), STR(""));
        ONE(void, entry, "setTarget:", id, target);
        ONE(void, entry, "setRepresentedObject:", id, url);
        if (isCurrent)
            ONE(void, entry, "setState:", long, 1);
        ONE(void, entries, "addObject:", id, entry);
        MSG(void, entry, "release");
    }
    long count = MSG(long, entries, "count");
    if (count == 0) {
        id empty = menuEntry(browserMenu, NULL, "No browsers found", NULL);
        ONE(void, empty, "setEnabled:", BOOL, NO);
        return;
    }
    // Simple insertion sort by localized case-insensitive title.
    for (long i = 1; i < count; i++) {
        id cur = ONE(id, entries, "objectAtIndex:", long, i);
        MSG(id, cur, "retain");
        long j = i - 1;
        while (j >= 0) {
            id prev = ONE(id, entries, "objectAtIndex:", long, j);
            long cmp = ONE(long, GET(prev, "title"), "localizedCaseInsensitiveCompare:", id, GET(cur, "title"));
            if (cmp <= 0)
                break;
            ((void (*)(id, SEL, long, id))objc_msgSend)(entries, sel_registerName("replaceObjectAtIndex:withObject:"),
                                                        j + 1, prev);
            j--;
        }
        ((void (*)(id, SEL, long, id))objc_msgSend)(entries, sel_registerName("replaceObjectAtIndex:withObject:"),
                                                    j + 1, cur);
        MSG(void, cur, "release");
    }
    for (long i = 0; i < count; i++)
        ONE(void, browserMenu, "addItem:", id, ONE(id, entries, "objectAtIndex:", long, i));
}
static void selectBrowser(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    id url = GET(sender, "representedObject");
    if (!url)
        return;
    id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id targetPath = GET(GET(url, "path"), "stringByStandardizingPath");
    id httpsURL = ONE(id, CLS("NSURL"), "URLWithString:", id, STR("https://"));
    id curHTTPS = ONE(id, ws, "URLForApplicationToOpenURL:", id, httpsURL);
    if (curHTTPS &&
        ONE(BOOL, GET(GET(curHTTPS, "path"), "stringByStandardizingPath"), "isEqualToString:", id, targetPath))
        return;
    if (!ONE(BOOL, ws, "respondsToSelector:", SEL,
             sel_registerName("setDefaultApplicationAtURL:toOpenURLsWithScheme:completionHandler:")))
        return;
    MSG(id, url, "retain");
    MSG(id, targetPath, "retain");
    ((void (*)(id, SEL, id, id, void (^)(id)))objc_msgSend)(
        ws, sel_registerName("setDefaultApplicationAtURL:toOpenURLsWithScheme:completionHandler:"), url, STR("https"),
        ^(id err) {
          dispatch_async(dispatch_get_main_queue(), ^{
            if (!err) {
                id httpURL = ONE(id, CLS("NSURL"), "URLWithString:", id, STR("http://"));
                id curHTTP = ONE(id, ws, "URLForApplicationToOpenURL:", id, httpURL);
                if (!curHTTP || !ONE(BOOL, GET(GET(curHTTP, "path"), "stringByStandardizingPath"),
                                     "isEqualToString:", id, targetPath))
                    ((void (*)(id, SEL, id, id, void (^)(id)))objc_msgSend)(
                        ws, sel_registerName("setDefaultApplicationAtURL:toOpenURLsWithScheme:completionHandler:"), url,
                        STR("http"), NULL);
            }
            MSG(void, url, "release");
            MSG(void, targetPath, "release");
          });
        });
}
#ifdef ORBIT_LOCAL
static void updateDeveloperMenu(id menu);
#endif
static id shortcutWarning;
static void updateShortcutWarning(id target) {
    id submenu = GET(shortcutWarning, "submenu");
    MSG(void, submenu, "removeAllItems");
    int count = 0;
    for (int i = 0; i < KeySlots + BuiltinCount; i++) {
        if (!shortcutFailures[i].error)
            continue;
        char key[96], line[320];
        shortcutName(i, key, sizeof key);
        const char *title;
        if (i < KEYS)
            title = MSG(const char *, actionTitle(cfg.binds[i].cmd[0]), "UTF8String");
        else if (i < ManualBase)
            title = MSG(const char *, actionTitle(defaults[i - KEYS].cmd[0]), "UTF8String");
        else if (i < KeySlots)
            title = manualKeys[i == ManualBase + ShiftPlus ? ManualGrow : i - ManualBase].title;
        else
            title = builtinKeys[i - KeySlots].binding->cmd[0];
        snprintf(line, sizeof line, "%s — %s", key, title);
        id row = menuEntry(submenu, NULL, line, NULL);
        ONE(void, row, "setEnabled:", BOOL, NO);
        count++;
    }
    ONE(void, shortcutWarning, "setHidden:", BOOL, !count);
    if (!count)
        return;
    ONE(void, submenu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id hint = menuEntry(submenu, NULL, "Free the shortcut in the other app, then retry.", NULL);
    ONE(void, hint, "setEnabled:", BOOL, NO);
    id retry = menuEntry(submenu, target, "Retry Shortcuts", "retryShortcuts:");
    ONE(void, retry, "setEnabled:", BOOL, canRetryShortcuts());
}

#include "app/rules_window.h"
static id menuTools[BuiltinCount];

static id menuTool(id menu, id target, const char *title, const char *action, const Binding *binding) {
    id entry = menuEntry(menu, target, title, action);
    for (int i = 0; i < BuiltinCount; i++)
        if (builtinKeys[i].binding == binding)
            menuTools[i] = entry;
    return entry;
}

static void updateToolKeys(void) {
    static const char *const special[] = {[kVK_Space] = " ",
                                          [kVK_Return] = "\r",
                                          [kVK_Tab] = "\t",
                                          [kVK_Delete] = "\b",
                                          [kVK_Escape] = "\033",
                                          [kVK_LeftArrow] = "\uF702",
                                          [kVK_RightArrow] = "\uF703",
                                          [kVK_UpArrow] = "\uF700",
                                          [kVK_DownArrow] = "\uF701",
                                          [kVK_ANSI_Equal] = "=",
                                          [kVK_ANSI_Minus] = "-",
                                          [kVK_ANSI_LeftBracket] = "[",
                                          [kVK_ANSI_RightBracket] = "]",
                                          [kVK_ANSI_Quote] = "'",
                                          [kVK_ANSI_Semicolon] = ";",
                                          [kVK_ANSI_Backslash] = "\\",
                                          [kVK_ANSI_Comma] = ",",
                                          [kVK_ANSI_Slash] = "/",
                                          [kVK_ANSI_Period] = ".",
                                          [kVK_ANSI_Grave] = "`"};
    for (int i = 0; i < BuiltinCount; i++) {
        const Binding *b = *builtinKeys[i].ref ? builtinKeys[i].binding : NULL;
        if (!b && (builtinKeys[i].binding == &taskBinding || builtinKeys[i].binding == &promptsBinding ||
                   builtinKeys[i].binding == &layoutBinding))
            for (int j = 0; j < cfg.count && !b; j++)
                if (refs[j])
                    for (int k = 0; k < cfg.binds[j].count; k++)
                        if (!strcmp(cfg.binds[j].cmd[k], builtinKeys[i].binding->cmd[0]))
                            b = &cfg.binds[j];
        const char *key = b ? bindingKeyName(b->key) : NULL;
        if (key && key[1] && b->key < sizeof special / sizeof *special)
            key = special[b->key];
        unsigned mods = b ? b->mods : 0;
        unsigned long mask = (mods & shiftKey ? 1UL << 17 : 0) | (mods & controlKey ? 1UL << 18 : 0) |
                             (mods & optionKey ? 1UL << 19 : 0) | (mods & cmdKey ? 1UL << 20 : 0);
        ONE(void, menuTools[i], "setKeyEquivalent:", id, STR(key ? key : ""));
        ONE(void, menuTools[i], "setKeyEquivalentModifierMask:", unsigned long, mask);
    }
}

static void menuUpdate(id self, SEL action, id menu) {
    (void)action;
#ifdef ORBIT_LOCAL
    updateDeveloperMenu(menu);
#endif
    if (menu == GET(item, "menu")) {
        updateShortcutWarning(self);
        updateToolKeys();
    }
    if (menu == GET(ruleShortcut, "menu"))
        updateRuleShortcut();
    if (menu == browserMenu) {
        populateBrowserMenu(self);
        return;
    }
#ifdef ORBIT_RELEASE
    if (menu == GET(updateItem, "menu")) {
        BOOL ready = MSG(BOOL, GET(updateController, "updater"), "canCheckForUpdates");
        ONE(void, updateItem, "setEnabled:", BOOL, ready);
    }
#endif
    if (!loginItem || menu != GET(loginItem, "menu") || !CLS("SMAppService"))
        return;
    id service = GET(CLS("SMAppService"), "mainAppService");
    updateLoginItem(loginItem, MSG(long, service, "status"));
}

#include "app/preferences.h"
static id menuEntry(id menu, id target, const char *title, const char *action) {
    id entry =
        ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"),
                                                     STR(title), action ? sel_registerName(action) : NULL, STR(""));
    ONE(void, entry, "setTarget:", id, target);
    return entry;
}

static BOOL reopenOrbit(id self, SEL action, id sender, BOOL visible) {
    (void)self;
    (void)action;
    (void)sender;
    (void)visible;
    ONE(void, GET(item, "button"), "performClick:", id, NULL);
    return NO;
}

#include "app/welcome_hint.h"
#ifdef ORBIT_LOCAL
#include <spawn.h>
extern char **environ;

static bool stableInstalled(void) {
    id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id, STR("/Applications/Orbit.app"));
    return ONE(BOOL, GET(bundle, "bundleIdentifier"), "isEqualToString:", id, STR(OTHER_ID));
}

static void launchAfterExit(char *bundle, char *log, bool reset) {
    // Older stable builds cannot wait for our manager lock. Launch only after normal exit.
    char pid[32];
    snprintf(pid, sizeof pid, "%d", getpid());
    char *args[] = {"/bin/sh",
                    "-c",
                    "i=0; while kill -0 \"$1\" 2>/dev/null; do i=$((i+1)); [ $i -lt 100 ] || exit 1; "
                    "/bin/sleep 0.1; done; "
                    "if [ \"$4\" = reset ]; then /usr/bin/defaults delete local.orbit.local || exit 1; fi; "
                    "if [ -n \"$3\" ]; then exec /usr/bin/open --stderr \"$3\" \"$2\"; fi; exec /usr/bin/open \"$2\"",
                    "orbit-switch",
                    pid,
                    bundle,
                    log,
                    reset ? "reset" : "",
                    NULL};
    pid_t child;
    if (!posix_spawn(&child, args[0], NULL, NULL, args, environ))
        stop();
}
static void switchToStable(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    if (!stableInstalled())
        return;
    launchAfterExit("/Applications/Orbit.app", "", false);
}
#endif
#include "app/local_menu.h"
#include "app/saved_layouts.h"
#include "app/snap_areas.h"
static void managerError(const char *title, const char *reason);
#include "app/window_stash.h"
#include "app/stash_settings.h"
#include "app/throw_settings.h"
static id snappingGroup, stashEntry, throwEntry;
static id managementItem, snappingItem, offItem, workspaceHUDItem, saveEntry, pickerEntry, snapAreasEntry,
    layoutSeparator;
static void syncSnappingMenu(void) {
    if (!snappingEnabled || !snappingGroup)
        return;
    ONE(void, snapAreasEntry, "setState:", long, snapAreas.enabled);
    ONE(void, throwEntry, "setState:", long, throwOptions[ThrowEnabled]);
    ONE(void, stashEntry, "setState:", long, stashEnabled());
    if (throwUI.surface.panel)
        ONE(void, ONE(id, throwUI.surface.fxView, "viewWithTag:", long, ThrowEnabled + 1), "setState:", long,
            throwOptions[ThrowEnabled]);
}

static void toggleSnapFeature(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    if (!snappingEnabled || sessionLocked || quitting)
        return;
    if (sender == snapAreasEntry)
        setSnapAreasEnabled(!snapAreas.enabled);
    else if (sender == stashEntry)
        setStashEnabled(!stashEnabled());
    else if (sender == throwEntry) {
        saveThrowOption(ThrowEnabled, !throwOptions[ThrowEnabled]);
        updatePointerMonitor();
    }
}

static void updateManagementMenu(void) {
    id root = GET(item, "menu");
    // The leading group ends at the separator before Capture Screenshot.
    for (long i = 0; i < MSG(long, root, "numberOfItems"); i++) {
        id entry = ONE(id, root, "itemAtIndex:", long, i);
        ONE(void, entry, "setHidden:", BOOL, managementDisabled);
        if (MSG(BOOL, entry, "isSeparatorItem"))
            break;
    }
    ONE(void, workspaceHUDItem, "setHidden:", BOOL, managementDisabled);
    ONE(void, positionItem, "setHidden:", BOOL, managementDisabled);
    ONE(void, managementItem, "setState:", long, !managementDisabled);
    ONE(void, snappingItem, "setState:", long, snappingEnabled);
    ONE(void, offItem, "setState:", long, managementDisabled && !snappingEnabled);
    ONE(void, saveEntry, "setHidden:", BOOL, !snappingEnabled);
    ONE(void, pickerEntry, "setHidden:", BOOL, !snappingEnabled);
    ONE(void, snappingGroup, "setHidden:", BOOL, !snappingEnabled);
    syncSnappingMenu();
    ONE(void, layoutSeparator, "setHidden:", BOOL, !snappingEnabled);
    bool dim = !managementDisabled && tilingPaused;
    id button = GET(item, "button");
    ONE(void, button, "setAlphaValue:", double, dim ? .6 : 1.);
    ONE(void, button, "setToolTip:", id, dim ? STR("Tiling paused") : NULL);
    styleIndicator(button, managementDisabled);
    indicator(cfg.names[current]);
}
static void menu(void) {
    item = ONE(id, GET(CLS("NSStatusBar"), "systemStatusBar"), "statusItemWithLength:", double, -1.);
    MSG(id, item, "retain");
    styleIndicator(GET(item, "button"), managementDisabled);
    id menu = GET(CLS("NSMenu"), "new");
    Class cls = objc_allocateClassPair(CLS("NSObject"), "OrbitActions", 0);
    registerRuleActions(cls);
    class_addMethod(cls, sel_registerName("openLayouts:"), (IMP)openLayouts, "v@:@");
    class_addMethod(cls, sel_registerName("toggleSnapFeature:"), (IMP)toggleSnapFeature, "v@:@");
    class_addMethod(cls, sel_registerName("openThrowSettings:"), (IMP)openThrowSettings, "v@:@");
    class_addMethod(cls, sel_registerName("changeThrow:"), (IMP)changeThrow, "v@:@");
    class_addMethod(cls, sel_registerName("openStashSettings:"), (IMP)openStashSettings, "v@:@");
    class_addMethod(cls, sel_registerName("openSnapAreas:"), (IMP)openSnapAreas, "v@:@");
    class_addMethod(cls, sel_registerName("toggleManagement:"), (IMP)toggleManagement, "v@:@");
    class_addMethod(cls, sel_registerName("tasks:"), (IMP)taskOpen, "v@:@");
    class_addMethod(cls, sel_registerName("selectionTask:"), (IMP)saveSelectionAction, "v@:@");
    class_addMethod(cls, sel_registerName("scratchpad:"), (IMP)scratchpadAction, "v@:@");
    class_addMethod(cls, sel_registerName("clipboard:"), (IMP)clipboardAction, "v@:@");
    class_addMethod(cls, sel_registerName("snippets:"), (IMP)snippetAction, "v@:@");
    class_addMethod(cls, sel_registerName("undoExpansion:"), (IMP)expansionUndo, "v@:@");
    class_addMethod(cls, sel_registerName("prompts:"), (IMP)promptsAction, "v@:@");
    class_addMethod(cls, sel_registerName("saveSelectionPrompt:"), (IMP)saveSelectionAction, "v@:@");
    class_addMethod(cls, sel_registerName("windowLayout:"), (IMP)layoutPickerAction, "v@:@");
    class_addMethod(cls, sel_registerName("switcher:"), (IMP)switcherAction, "v@:@");
    class_addMethod(cls, sel_registerName("historyControl:"), (IMP)historyControl, "v@:@");
    class_addMethod(cls, sel_registerName("toggleClipboardPause:"), (IMP)toggleClipboardPause, "v@:@");
    class_addMethod(cls, sel_registerName("toggleVoiceTyping:"), (IMP)toggleVoiceTyping, "v@:@");
    class_addMethod(cls, sel_registerName("capture:"), (IMP)captureAction, "v@:@");
    class_addMethod(cls, sel_registerName("quit:"), (IMP)quitAction, "v@:@");
    class_addMethod(cls, sel_registerName("terminating:"), (IMP)quitNotice, "v@:@");
    class_addMethod(cls, sel_registerName("toggleTiling:"), (IMP)toggleTiling, "v@:@");
    class_addMethod(cls, sel_registerName("retryShortcuts:"), (IMP)retryShortcuts, "v@:@");
    class_addMethod(cls, sel_registerName("toggleHUD:"), (IMP)toggleHUD, "v@:@");
    class_addMethod(cls, sel_registerName("selectPosition:"), (IMP)selectPosition, "v@:@");
    class_addMethod(cls, sel_registerName("selectBrowser:"), (IMP)selectBrowser, "v@:@");
    class_addMethod(cls, sel_registerName("toggleLogin:"), (IMP)toggleLogin, "v@:@");
    class_addMethod(cls, sel_registerName("menuWillOpen:"), (IMP)menuWillOpen, "v@:@");
    class_addMethod(cls, sel_registerName("menuDidClose:"), (IMP)menuDidClose, "v@:@");
    class_addMethod(cls, sel_registerName("menuNeedsUpdate:"), (IMP)menuUpdate, "v@:@");
    class_addMethod(cls, sel_registerName("openPomodoro:"), (IMP)openPomodoro, "v@:@");
    class_addMethod(cls, sel_registerName("pomodoro:"), (IMP)pomodoroAction, "v@:@");
    class_addMethod(cls, sel_registerName("popoverWillClose:"), (IMP)timerWillClose, "v@:@");
    class_addMethod(cls, sel_registerName("popoverDidClose:"), (IMP)timerClosed, "v@:@");
    class_addMethod(cls, sel_registerName("applicationShouldHandleReopen:hasVisibleWindows:"), (IMP)reopenOrbit,
                    __OBJC_BOOL_IS_BOOL ? "B@:@B" : "c@:@c");
#ifdef ORBIT_LOCAL
    class_addMethod(cls, sel_registerName("welcome:"), (IMP)welcomeAction, "v@:@");
    class_addMethod(cls, sel_registerName("switchToStable:"), (IMP)switchToStable, "v@:@");
#endif
#ifdef ORBIT_LOCAL
    const char *actions[] = {"openLocalConfig:", "openLocalLog:", "restartLocal:", "resetLocal:",
                             "rebuildLocal:",    "watchLocal:",   "openBuildLog:"};
    for (size_t i = 0; i < sizeof actions / sizeof *actions; i++)
        class_addMethod(cls, sel_registerName(actions[i]), (IMP)localAction, "v@:@");
#endif
    objc_registerClassPair(cls);
    id target = GET(cls, "new");
    ONE(void, app, "setDelegate:", id, target);
    if (!preferences)
        preferences = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    loadPanelPreferences();
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    ONE(void, menu, "setDelegate:", id, target);
    menuTool(menu, target, "Workspace Switcher", "switcher:", &switcherBinding);
    menuTool(menu, target, "Window Layout…", "windowLayout:", &layoutBinding);
    menuEntry(menu, target, tilingPaused ? "Resume Tiling" : "Pause Tiling", "toggleTiling:");
    id rules = GET(CLS("NSMenu"), "new");
    ONE(void, rules, "setDelegate:", id, target);
    ONE(void, rules, "setAutoenablesItems:", BOOL, NO);
    ONE(void, menuEntry(menu, NULL, "Application Rules", NULL), "setSubmenu:", id, rules);
    menuEntry(rules, target, "Manage Rules…", "showRules:");
    ruleShortcut = menuTool(rules, target, "Create Rule for Focused Window…", "quickRule:", &createRuleBinding);
    MSG(void, rules, "release");
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    pickerEntry = menuEntry(menu, target, "Saved Layouts…", "openLayouts:");
    saveEntry = menuEntry(menu, target, "Save Current Layout…", "openLayouts:");
    ONE(void, saveEntry, "setTag:", long, 1);
    snappingGroup = menuEntry(menu, NULL, "Window Snapping", NULL);
    id snapping = GET(CLS("NSMenu"), "new");
    ONE(void, snapping, "setDelegate:", id, target);
    ONE(void, snapping, "setAutoenablesItems:", BOOL, NO);
    ONE(void, snappingGroup, "setSubmenu:", id, snapping);
    snapAreasEntry = menuEntry(snapping, target, "Snap Areas", "toggleSnapFeature:");
    throwEntry = menuEntry(snapping, target, "Window Throw", "toggleSnapFeature:");
    stashEntry = menuEntry(snapping, target, "Window Stash", "toggleSnapFeature:");
    ONE(void, snapping, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    menuEntry(snapping, target, "Configure Snap Areas…", "openSnapAreas:");
    menuEntry(snapping, target, "Configure Window Throw…", "openThrowSettings:");
    menuEntry(snapping, target, "Configure Window Stash…", "openStashSettings:");
    MSG(void, snapping, "release");
    layoutSeparator = GET(CLS("NSMenuItem"), "separatorItem");
    ONE(void, menu, "addItem:", id, layoutSeparator);
    menuTool(menu, target, "Capture Screenshot", "capture:", &captureBinding);
    menuTool(menu, target, "Clipboard History", "clipboard:", &clipboardBinding);
    menuTool(menu, target, "Text Expander", "snippets:", &snippetBinding);
    undoItem = menuEntry(menu, target, "Undo Last Expansion", "undoExpansion:");
    ONE(void, undoItem, "setHidden:", BOOL, YES);
    menuTool(menu, target, "Prompt Manager", "prompts:", &promptsBinding);
    selectionItem = menuEntry(menu, target, "Save Selection as Prompt…", "saveSelectionPrompt:");
    ONE(void, selectionItem, "setHidden:", BOOL, YES);
    menuTool(menu, target, "Tasks", "tasks:", &taskBinding);
    taskSelectionItem = menuEntry(menu, target, "Save Selection as Task…", "selectionTask:");
    ONE(void, taskSelectionItem, "setHidden:", BOOL, YES);
    menuTool(menu, target, "Scratchpad", "scratchpad:", &scratchpadBinding);
    updateToolKeys();
    menuEntry(menu, target, "Pomodoro", "openPomodoro:");
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id clipPause = menuEntry(menu, target, "Record Clipboard", "toggleClipboardPause:");
    ONE(void, clipPause, "setState:", long, clipboardRecordingEnabled());
    // Fn is a modifier. AppKit interprets a "Fn" key equivalent as Shift-F.
    id voiceToggle = menuEntry(menu, target, "Voice Typing (Fn)", "toggleVoiceTyping:");
    ONE(void, voiceToggle, "setState:", long, voiceTypingEnabled());
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id settings = menuEntry(menu, NULL, "Settings", NULL);
    id options = GET(CLS("NSMenu"), "new");
    ONE(void, options, "setDelegate:", id, target);
    ONE(void, options, "setAutoenablesItems:", BOOL, NO);
    id storage = menuEntry(options, NULL, "Clipboard Storage", NULL);
    history.menuItem = storage;
    id choices = GET(CLS("NSMenu"), "new");
    ONE(void, choices, "setDelegate:", id, target);
    ONE(void, storage, "setSubmenu:", id, choices);
    id persist = menuEntry(choices, target, "Save Future Copies", "historyControl:");
    ONE(void, persist, "setState:", long, history.enabled);
    long days[] = {1, 7, 30, 90};
    for (int i = 0; i < 4; i++) {
        char label[48];
        snprintf(label, sizeof label, "Keep for %ld Day%s", days[i], i ? "s" : "");
        id choice = menuEntry(choices, target, label, "historyControl:");
        ONE(void, choice, "setTag:", long, days[i]);
        ONE(void, choice, "setState:", long, days[i] == history.days);
    }
    id clear = menuEntry(choices, target, "Clear Clipboard History", "historyControl:");
    ONE(void, clear, "setTag:", long, -1);
    MSG(void, choices, "release");
    workspaceHUDItem = menuEntry(options, target, "Show Workspace HUD", "toggleHUD:");
    ONE(void, workspaceHUDItem, "setState:", long, !hudDisabled);
    positionItem = menuEntry(options, NULL, "HUD Position", NULL);
    id positions = GET(CLS("NSMenu"), "new");
    ONE(void, positions, "setDelegate:", id, target);
    const char *titles[] = {"Top Left", "Top Center", "Top Right"};
    for (long i = TopLeft; i <= TopRight; i++) {
        id choice = menuEntry(positions, target, titles[i], "selectPosition:");
        ONE(void, choice, "setState:", long, i == hudPosition);
    }
    ONE(void, positionItem, "setSubmenu:", id, positions);
    ONE(void, positionItem, "setEnabled:", BOOL, !hudDisabled);
    MSG(void, positions, "release");
    ONE(void, options, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id timerEntry = menuEntry(options, target, "Show Pomodoro in Menu Bar", "pomodoro:");
    ONE(void, timerEntry, "setTag:", long, TimerVisible);
    id browserItem = menuEntry(options, NULL, "Default Browser", NULL);
    browserMenu = GET(CLS("NSMenu"), "new");
    ONE(void, browserMenu, "setAutoenablesItems:", BOOL, NO);
    ONE(void, browserMenu, "setDelegate:", id, target);
    ONE(void, browserItem, "setSubmenu:", id, browserMenu);
    MSG(void, browserMenu, "release");
    if (ORBIT_INSTALLABLE && CLS("SMAppService"))
        loginItem = menuEntry(options, target, "Start at Login", "toggleLogin:");
    id modes = GET(CLS("NSMenu"), "new");
    ONE(void, menuEntry(options, NULL, "Window Management", NULL), "setSubmenu:", id, modes);
    ONE(void, modes, "setDelegate:", id, target);
    managementItem = menuEntry(modes, target, "Automatic Tiling", "toggleManagement:");
    snappingItem = menuEntry(modes, target, "Window Snapping", "toggleManagement:");
    offItem = menuEntry(modes, target, "Off", "toggleManagement:");
    MSG(void, modes, "release");
    shortcutWarning = menuEntry(options, NULL, "Unavailable Shortcuts", NULL);
    id conflicts = GET(CLS("NSMenu"), "new");
    ONE(void, conflicts, "setAutoenablesItems:", BOOL, NO);
    ONE(void, shortcutWarning, "setSubmenu:", id, conflicts);
    MSG(void, conflicts, "release");
    updateShortcutWarning(target);
    ONE(void, settings, "setSubmenu:", id, options);
#ifdef ORBIT_LOCAL
    id info = GET(GET(CLS("NSBundle"), "mainBundle"), "infoDictionary");
    developerMenu(menu, target, ONE(id, info, "objectForKey:", id, STR("OrbitRevision")));
#elif defined(ORBIT_RELEASE)
    ONE(void, options, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    addUpdates(options);
    id version = ONE(id, GET(CLS("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:", id,
                     STR("CFBundleShortVersionString"));
    if (version)
        ONE(void, menuEntry(options, NULL, MSG(const char *, version, "UTF8String"), NULL), "setEnabled:", BOOL, NO);
#endif
    MSG(void, options, "release");
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    menuEntry(menu, target, "Quit " ORBIT_NAME, "quit:");
    ONE(void, item, "setMenu:", id, menu);
    MSG(void, menu, "release");
    loadPomodoro(timerEntry);
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    ((void (*)(id, SEL, id, SEL, id, id))objc_msgSend)(center, sel_registerName("addObserver:selector:name:object:"),
                                                       target, sel_registerName("terminating:"),
                                                       STR("NSApplicationWillTerminateNotification"), NULL);
    listenNotification(center, "NSApplicationDidChangeScreenParametersNotification", ^(id note) {
      (void)note;
      stopCaptureWorker();
      finishThrow(false);
      if (stash.count)
          restoreStashes(true);
      updateLayoutDisplays(true);
      if (!managementDisabled)
          environmentChanged();
    });
    updateManagementMenu();
}
