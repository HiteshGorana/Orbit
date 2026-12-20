#pragma once

static id preferences, positionItem, browserMenu, loginItem;
static id menuEntry(id menu, id target, const char *title, const char *action);
#ifdef ORBIT_RELEASE
// NSMenuItem holds a weak target. Keep one controller for the manager lifetime.
static id updateController, updateItem;
static void addUpdates(id menu) {
    id controller = GET(CLS("SPUStandardUpdaterController"), "alloc");
    SEL init = sel_registerName("initWithUpdaterDelegate:userDriverDelegate:");
    updateController = ((id (*)(id, SEL, id, id))objc_msgSend)(controller, init, NULL, NULL);
    updateItem = menuEntry(menu, updateController, "Check for Updates…", "checkForUpdates:");
}
#endif

#include "app/indicator.h"
#include "app/login.h"

static double submenuX(CGRect parent, CGRect child, CGRect screen) {
    const double gap = 4;
    if (CGRectGetMidX(child) < CGRectGetMidX(parent)) {
        double x = CGRectGetMinX(parent) - gap - child.size.width;
        return x >= CGRectGetMinX(screen) ? fmin(child.origin.x, x) : child.origin.x;
    }
    double x = CGRectGetMaxX(parent) + gap;
    return x + child.size.width <= CGRectGetMaxX(screen) ? fmax(child.origin.x, x) : child.origin.x;
}
#include "pomodoro.h"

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
        id icon = ONE(id, ws, "iconForFile:", id, p);
        if (icon) {
            id small = MSG(id, icon, "copy");
            ONE(void, small, "setSize:", CGSize, CGSizeMake(16, 16));
            ONE(void, entry, "setImage:", id, small);
            MSG(void, small, "release");
        }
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
static void menuUpdate(id self, SEL action, id menu) {
    (void)action;
    if (menu == browserMenu) {
        populateBrowserMenu(self);
        return;
    }
#ifdef ORBIT_RELEASE
    if (menu == GET(item, "menu")) {
        BOOL ready = MSG(BOOL, GET(updateController, "updater"), "canCheckForUpdates");
        ONE(void, updateItem, "setEnabled:", BOOL, ready);
    }
#endif
    if (menu != GET(item, "menu") || !CLS("SMAppService") || !loginItem)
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
static void menu(void) {
    item = ONE(id, GET(CLS("NSStatusBar"), "systemStatusBar"), "statusItemWithLength:", double, -1.);
    MSG(id, item, "retain");
    styleIndicator(GET(item, "button"));
    if (tilingPaused) {
        ONE(void, GET(item, "button"), "setAlphaValue:", double, .6);
        ONE(void, GET(item, "button"), "setToolTip:", id, STR("Tiling paused"));
    }
    id menu = GET(CLS("NSMenu"), "new");
    Class cls = objc_allocateClassPair(CLS("NSObject"), "OrbitActions", 0);
    class_addMethod(cls, sel_registerName("welcome:"), (IMP)welcomeAction, "v@:@");
    class_addMethod(cls, sel_registerName("scratchpad:"), (IMP)scratchpadAction, "v@:@");
    class_addMethod(cls, sel_registerName("clipboard:"), (IMP)clipboardAction, "v@:@");
    class_addMethod(cls, sel_registerName("toggleClipboardPause:"), (IMP)toggleClipboardPause, "v@:@");
    class_addMethod(cls, sel_registerName("capture:"), (IMP)captureAction, "v@:@");
    class_addMethod(cls, sel_registerName("quit:"), (IMP)quitAction, "v@:@");
    class_addMethod(cls, sel_registerName("terminating:"), (IMP)quitNotice, "v@:@");
    class_addMethod(cls, sel_registerName("toggleTiling:"), (IMP)toggleTiling, "v@:@");
    class_addMethod(cls, sel_registerName("toggleHUD:"), (IMP)toggleHUD, "v@:@");
    class_addMethod(cls, sel_registerName("selectPosition:"), (IMP)selectPosition, "v@:@");
    class_addMethod(cls, sel_registerName("selectBrowser:"), (IMP)selectBrowser, "v@:@");
    class_addMethod(cls, sel_registerName("toggleLogin:"), (IMP)toggleLogin, "v@:@");
    class_addMethod(cls, sel_registerName("menuWillOpen:"), (IMP)menuWillOpen, "v@:@");
    class_addMethod(cls, sel_registerName("menuDidClose:"), (IMP)menuDidClose, "v@:@");
    class_addMethod(cls, sel_registerName("menuNeedsUpdate:"), (IMP)menuUpdate, "v@:@");
    class_addMethod(cls, sel_registerName("pomodoro:"), (IMP)pomodoroAction, "v@:@");
    class_addMethod(cls, sel_registerName("popoverWillClose:"), (IMP)timerWillClose, "v@:@");
    class_addMethod(cls, sel_registerName("popoverDidClose:"), (IMP)timerClosed, "v@:@");
    class_addMethod(cls, sel_registerName("applicationShouldHandleReopen:hasVisibleWindows:"), (IMP)reopenOrbit,
                    __OBJC_BOOL_IS_BOOL ? "B@:@B" : "c@:@c");
    objc_registerClassPair(cls);
    id target = GET(cls, "new");
    ONE(void, app, "setDelegate:", id, target);
    if (!preferences)
        preferences = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    loadPanelPreferences();
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    ONE(void, menu, "setDelegate:", id, target);
    menuEntry(menu, target, tilingPaused ? "Resume Tiling" : "Pause Tiling", "toggleTiling:");
    id hudItem = menuEntry(menu, target, "Switching HUD", "toggleHUD:");
    ONE(void, hudItem, "setState:", long, !hudDisabled);
    positionItem = menuEntry(menu, NULL, "HUD Position", NULL);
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
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id capture = menuEntry(menu, target, "Capture Screenshot", "capture:");
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id clipItem = menuEntry(menu, target, "Clipboard History", "clipboard:");
    id clipPause = menuEntry(menu, target, "Record Clipboard", "toggleClipboardPause:");
    ONE(void, clipPause, "setState:", long, clipboardRecordingEnabled());
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id scratchItem = menuEntry(menu, target, "Scratchpad", "scratchpad:");
    ONE(void, scratchItem, "setAccessibilityLabel:", id, STR("Scratchpad, Control Option N"));
    id timerEntry = menuEntry(menu, target, "Pomodoro", "pomodoro:");
    ONE(void, timerEntry, "setTag:", long, TimerVisible);
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    id browserItem = menuEntry(menu, NULL, "Default Browser", NULL);
    browserMenu = GET(CLS("NSMenu"), "new");
    ONE(void, browserMenu, "setAutoenablesItems:", BOOL, NO);
    ONE(void, browserMenu, "setDelegate:", id, target);
    ONE(void, browserItem, "setSubmenu:", id, browserMenu);
    MSG(void, browserMenu, "release");
    if (CLS("SMAppService"))
        loginItem = menuEntry(menu, target, "Start at Login", "toggleLogin:");
    ONE(void, capture, "setAccessibilityLabel:", id, STR("Capture Screenshot, Shift Command X"));
    ONE(void, clipItem, "setAccessibilityLabel:", id, STR("Clipboard History, Control Option V"));
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    menuEntry(menu, target, "Welcome to Orbit…", "welcome:");
#ifdef ORBIT_RELEASE
    addUpdates(menu);
#endif
    menuEntry(menu, target, "Quit Orbit", "quit:");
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
      environmentChanged();
    });
    indicator(cfg.names[current]);
}
