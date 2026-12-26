#pragma once
#include "app/window_controls.h"

static void beginSession(void) {
    CFPropertyListRef data = CFPreferencesCopyAppValue(CFSTR("DesktopSessionV1"), kCFPreferencesCurrentApplication);
    if (!data)
        data = CFPreferencesCopyAppValue(CFSTR("WorkspaceSessionV2"), kCFPreferencesCurrentApplication);
    if (!data)
        data = CFPreferencesCopyAppValue(CFSTR("WorkspaceSessionV1"), kCFPreferencesCurrentApplication);
    loadSession(data);
    CFPreferencesSetAppValue(CFSTR("DesktopSessionV1"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV2"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV1"), NULL, kCFPreferencesCurrentApplication);
}
static void finishSession(void) {
    if (history.queue)
        dispatch_sync(history.queue, ^{
                      });
    if (managementDisabled) {
        closeSnapAssist();
        closeStashSettings();
        closeThrowSettings();
        finishThrow(false);
        restoreStashes(false);
        stopTileMonitor();
        return;
    }
    CFPropertyListRef data = saveDesktops();
    CFPreferencesSetAppValue(CFSTR("DesktopSessionV1"), data, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV2"), NULL, kCFPreferencesCurrentApplication);
    CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV1"), NULL, kCFPreferencesCurrentApplication);
    if (data)
        CFRelease(data);
    stopTileMonitor();
    restore();
    CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
}
static void stop(void) {
    if (quitting)
        return;
    quitting = true;
    forgetLayoutSession();
    closeSnapAreas();
    closeSnapAssist();
    clearSavedKeys();
    stopClipboard();
    clipClosePanel(false);
    closeLayoutPicker(false);
    pmClosePanel(false);
    taskClose();
    closeRules();
    scratchpadClose();
    stopMenuKeyTap();
    stopVoice();
    stopCaptureWorker();
    finishSession();
    ONE(void, app, "terminate:", id, NULL);
}
static void quitAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    stop();
}
static void quitNotice(id self, SEL action, id note) {
    (void)self;
    (void)action;
    (void)note;
    closePomodoro();
    clipClosePanel(false);
    closeLayoutPicker(false);
    pmClosePanel(false);
    taskClose();
    closeRules();
    scratchpadClose();
    stopClipboard();
    stopMenuKeyTap();
    stopVoice();
    dismissHUD();
    if (!quitting) {
        quitting = true;
        forgetLayoutSession();
        clearSavedKeys();
        stopCaptureWorker();
        finishSession();
    }
}

static bool isCompetingManager(id running) {
    id name = GET(running, "bundleIdentifier");
    return name && ONE(BOOL, name, "hasPrefix:", id, STR("bobko.aerospace"));
}
static void track(id running) {
    if (managementDisabled || quitting)
        return;
    if (isCompetingManager(running)) {
        fprintf(stderr, "Quit the other window manager before starting Orbit.\n");
        stop();
        return;
    }
    if (MSG(long, running, "activationPolicy") == 0)
        observe(MSG(pid_t, running, "processIdentifier"));
}
static id listenNotification(id center, const char *name, void (^cb)(id)) {
    return ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, sel_registerName("addObserverForName:object:queue:usingBlock:"), STR(name), NULL,
        GET(CLS("NSOperationQueue"), "mainQueue"), cb);
}

enum { ScreenLocked = 1, SessionInactive = 2, SystemAsleep = 4 };
static unsigned sessionHolds;
static uint64_t wakeGeneration;
static bool wakePending;

// Displays and native Spaces can finish reconnecting after the wake notification.
static void scheduleWakeRefresh(void (^refreshWindows)(void)) {
    uint64_t generation = ++wakeGeneration;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      if (generation == wakeGeneration && !sessionLocked && !quitting)
          refreshWindows();
    });
}

static bool updateSessionHold(unsigned reason, bool held) {
    bool wasLocked = sessionLocked;
    if (held) {
        wakeGeneration++;
        sessionHolds |= reason;
    } else {
        if (reason == SystemAsleep)
            wakePending = true;
        sessionHolds &= ~reason;
    }
    sessionLocked = sessionHolds != 0;
    if (wasLocked == sessionLocked)
        return false;
    if (!managementDisabled)
        suspendWindowChecks(sessionLocked);
    if (sessionLocked) {
        forgetLayoutSession();
        closeSnapAreas();
        closeSnapAssist();
        closeStashSettings();
        closeThrowSettings();
        finishThrow(false);
        cancelStashDelay();
        cancelSnapDrag();
        hideWindowMap();
    }
    if (sessionLocked)
        updateTileOverlay(CGRectZero, false);
    return true;
}

static void listenSession(id center, const char *begin, const char *end, unsigned reason, void (^pause)(void),
                          void (^resume)(void)) {
    listenNotification(center, begin, ^(id note) {
      (void)note;
      if (!quitting && updateSessionHold(reason, true))
          pause();
    });
    listenNotification(center, end, ^(id note) {
      (void)note;
      if (quitting)
          return;
      if (updateSessionHold(reason, false))
          resume();
      else if (!managementDisabled && reason == SystemAsleep && !sessionLocked)
          environmentChanged();
      if (wakePending && !sessionLocked && !quitting) {
          wakePending = false;
          if (layoutsActive())
              scheduleLayout(LayoutWake, NULL);
          if (!managementDisabled)
              scheduleWakeRefresh(^{
                desktopChanged();
                environmentChanged();
              });
      }
    });
}

static dispatch_source_t signalSources[2];
static int signalCount;
static void trapSignal(int sig) {
    signal(sig, SIG_IGN);
    dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, sig, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(source, ^{
      stop();
    });
    dispatch_resume(source);
    if (signalCount < 2)
        signalSources[signalCount++] = source;
}

static int acquireManagerLock(const char *file) {
    int fd = open(file, O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB)) {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    return fd;
}

static void managerError(const char *title, const char *reason) {
    fprintf(stderr, "%s\n", reason);
    id alert = GET(CLS("NSAlert"), "new");
    ONE(void, alert, "setMessageText:", id, STR(title));
    ONE(void, alert, "setInformativeText:", id, STR(reason));
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    MSG(long, alert, "runModal");
    MSG(void, alert, "release");
}

static void startupError(const char *reason) { managerError(ORBIT_NAME " couldn’t start", reason); }

static void saveSetup(SetupResult result) {
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), result.preferStarter,
                                                STR("PreferStarter"));
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), YES,
                                                STR("SetupComplete"));
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), !result.automatic,
                                                STR("StartPaused"));
    if (loginItem && result.login != (MSG(long, GET(CLS("SMAppService"), "mainAppService"), "status") == LoginEnabled))
        toggleLogin(NULL, NULL, loginItem);
}

#include "app/channel_switch.h"

static id launchObserver;
static void startManagement(id apps) {
    if (apps) {
        id center = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
        uint64_t generation = windowGeneration;
        launchObserver = listenNotification(center, "NSWorkspaceDidLaunchApplicationNotification", ^(id note) {
          if (generation == windowGeneration)
              track(ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey));
        });
    }
    loadStarterRules(&cfg);
    suspendWindowChecks(false);
    startDesktops();
    startTileMonitor();
    beginSession();
    unsigned long count = MSG(unsigned long, apps, "count");
    for (unsigned long i = 0; i < count; i++)
        track(ONE(id, apps, "objectAtIndex:", unsigned long, i));
    schedule();
}

static bool hasCompetingManager(id apps) {
    unsigned long count = MSG(unsigned long, apps, "count");
    for (unsigned long i = 0; i < count; i++)
        if (isCompetingManager(ONE(id, apps, "objectAtIndex:", unsigned long, i)))
            return true;
    return false;
}

static void snappingPermissionError(void) {
    managerError("Window Snapping needs Accessibility access",
                 "Allow Accessibility access for " ORBIT_NAME " in System Settings and try again.");
}
static void setSnapping(bool enabled) {
    if ((enabled && !managementDisabled) || enabled == snappingEnabled)
        return;
    if (!enabled) {
        if (!restoreStashes(false)) {
            managerError("Window Snapping is still on",
                         "Couldn’t restore all stashed windows. Try again when the application responds.");
            return;
        }
        closeStashSettings();
        closeThrowSettings();
        finishThrow(false);
        forgetLayoutSession();
        closeSnapAreas();
        closeSnapAssist();
    }
    snappingEnabled = enabled;
    updateLayoutDisplays(false);
    if (!enabled)
        resetSnapping();
    updatePointerMonitor();
    if (!enabled || canRetryShortcuts()) {
        bindManualKeys(&cfg);
        bindSavedKeys();
    }
    updateManagementMenu();
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), enabled,
                                                STR("WindowSnapping"));
}
static const char *changeManagement(id apps, bool trusted) {
    if (managementDisabled) {
        if (!trusted)
            return "Allow Accessibility access for " ORBIT_NAME " in System Settings and try again.";
        if (hasCompetingManager(apps))
            return "Quit the other window manager and try again.";
        if (!restoreStashes(false))
            return "Couldn’t restore all stashed windows.";
        if (!startRecovery(stop))
            return "Couldn’t start window recovery. No windows were moved.";
        setSnapping(false);
        managementDisabled = false;
        startManagement(apps);
    } else {
        closeLayoutPicker(false);
        closeRules();
        dismissHUD();
        CFPropertyListRef data = saveDesktops();
        if (!data || !restoreForDisable() || !stopRecovery()) {
            if (data)
                CFRelease(data);
            environmentChanged();
            return "Orbit couldn’t save the layout or restore all windows. Check Accessibility access and try again.";
        }
        CFPreferencesSetAppValue(CFSTR("DesktopSessionV1"), data, kCFPreferencesCurrentApplication);
        CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV2"), NULL, kCFPreferencesCurrentApplication);
        CFPreferencesSetAppValue(CFSTR("WorkspaceSessionV1"), NULL, kCFPreferencesCurrentApplication);
        CFRelease(data);
        // Clear a legacy dual-enabled value before committing Off.
        ONE(void, preferences, "removeObjectForKey:", id, STR("WindowSnapping"));
        managementDisabled = true;
        if (launchObserver) {
            id center = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
            ONE(void, center, "removeObserver:", id, launchObserver);
            launchObserver = NULL;
        }
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), tilingPaused,
                                                    STR("StartPaused"));
        wakeGeneration++;
        pending = false;
        releaseTracking();
        stopTileMonitor();
        updatePointerMonitor();
        trimMemory();
    }
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), managementDisabled,
                                                STR("DisableWindowManagement"));
    CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication);
    mode("main");
    if (!canRetryShortcuts())
        clearKeysFrom(0);
    updateManagementMenu();
    return NULL;
}

static void toggleManagement(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    if (quitting || sessionLocked)
        return;
    bool automatic = sender == managementItem, snap = sender == snappingItem;
    if (snap && !AXIsProcessTrusted()) {
        snappingPermissionError();
        return;
    }
    if (automatic == managementDisabled) {
        bool trusted = automatic && AXIsProcessTrusted();
        id apps = trusted ? GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "runningApplications") : NULL;
        const char *error = changeManagement(apps, trusted);
        if (error) {
            managerError(automatic ? "Automatic Tiling is off" : "Automatic Tiling is still on", error);
            return;
        }
    }
    setSnapping(snap);
}

static int runManager(const char *home, id pool, const SetupResult *choices) {
    id workspace = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id apps = managementDisabled ? NULL : GET(workspace, "runningApplications");
    if (hasCompetingManager(apps)) {
        startupError("Quit the other window manager before starting Orbit.");
        return 2;
    }
    // Hold both descriptors until exit. Older releases only honor the second lock.
    const char *locks[] = {"local.orbit.lock", "local.aeroc.lock"};
    for (size_t i = 0; i < sizeof locks / sizeof *locks; i++) {
        char lock[PATH_MAX];
        if (snprintf(lock, sizeof lock, "%s/Library/Caches/%s", home, locks[i]) >= PATH_MAX)
            return 2;
        int fd = acquireManagerLock(lock);
        if (fd < 0 && errno == EWOULDBLOCK) {
            enum Handoff result = confirmHandoff();
            if (result == HandoffCancelled)
                return 0;
            if (result == HandoffReady)
                fd = acquireManagerLock(lock);
        }
        if (fd < 0) {
            startupError("Orbit couldn’t lock the window manager. Check whether another window manager is running.");
            return 2;
        }
    }
    tilingPaused = choices ? !choices->automatic : ONE(BOOL, preferences, "boolForKey:", id, STR("StartPaused"));
    EventTypeSpec spec[] = {{kEventClassKeyboard, kEventHotKeyPressed}, {kEventClassKeyboard, kEventHotKeyReleased}};
    if (InstallApplicationEventHandler(hotkey, 2, spec, NULL, NULL)) {
        startupError("Orbit couldn’t listen for keyboard shortcuts. Quit and reopen Orbit.");
        return 4;
    }
    if (!bindMode(&cfg, "main")) {
        char reason[384] = "Add at least one shortcut to [mode.main.binding] and reopen Orbit.";
        for (int i = 0; i < cfg.count; i++) {
            if (!shortcutFailures[i].error || shortcutFailures[i].error == eventHotKeyExistsErr)
                continue;
            char key[96];
            shortcutName(i, key, sizeof key);
            snprintf(reason, sizeof reason,
                     "macOS rejected %s (error %d). Check Keyboard Shortcuts in System "
                     "Settings or change the binding and reopen Orbit.",
                     key, (int)shortcutFailures[i].error);
            break;
        }
        startupError(reason);
        return 4;
    }
    if (!managementDisabled && !startRecovery(stop)) {
        startupError("Orbit couldn’t start window recovery. No windows were moved. Reopen Orbit to try again.");
        return 5;
    }
    // The menu reads this preference to initialize its checkmark and the history worker.
    if (choices)
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"),
                                                    choices->saveClipboard, STR("ClipboardPersistence"));
    menu();
    if (choices) {
        saveSetup(*choices);
        dispatch_async(dispatch_get_main_queue(), ^{
          showMenuHint();
        });
    }
    historyStart();
    startClipboard();
    loadVoicePreference(preferences);
    startVoice();
    scratchpadSetSnippetHandler(snippetOpen);
    char library[PATH_MAX];
    if (promptsStorePath(home, library, sizeof library) && !access(library, F_OK))
        pmEnsureLoaded();
    expansion.started = true;
    expansionRebuild();
    if (!managementDisabled)
        startManagement(apps);
    else if (snappingEnabled)
        updatePointerMonitor();
    trapSignal(SIGTERM);
    trapSignal(SIGINT);
    id center = GET(workspace, "notificationCenter");
    updateLayoutDisplays(false);
    scheduleLayout(LayoutStartup, NULL);
    listenNotification(center, "NSWorkspaceDidLaunchApplicationNotification", ^(id note) {
      if (!layoutsActive())
          return;
      id running = ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey);
      if (!MSG(long, running, "activationPolicy") && GET(running, "bundleIdentifier"))
          scheduleLayout(LayoutOpened, GET(running, "bundleIdentifier"));
    });
    listenNotification(center, "NSWorkspaceDidTerminateApplicationNotification", ^(id note) {
      if (!stash.count)
          return;
      id running = ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey);
      pid_t pid = MSG(pid_t, running, "processIdentifier");
      for (int i = stash.count - 1; i >= 0; i--)
          if (stash.windows[i].pid == pid)
              removeStash(i);
    });
    listenNotification(center, "NSWorkspaceActiveSpaceDidChangeNotification", ^(id note) {
      (void)note;
      stopCaptureWorker();
      finishThrow(false);
      closeSnapAssist();
      dismissHUD();
      if (managementDisabled || sessionLocked)
          return;
      if (layoutPicker.visible)
          closeLayoutPicker(false);
      desktopChanged();
      restoreServiceHUD();
    });
    void (^onLock)(void) = ^{
      expansionDetach();
      expansionForget();
      clipCancelPaste();
      clipClosePanel(false);
      closeLayoutPicker(false);
      pmClosePanel(false);
      taskClose();
      closeRules();
      scratchpadClose();
      stopClipboard();
      voiceCancelNow();
      stopCaptureWorker();
      finishThrow(false);
      dismissHUD();
      trimMemory();
    };
    void (^onUnlock)(void) = ^{
      expansionActivate();
      clipResetBaseline();
      startClipboard();
      stopCaptureWorker();
      if (managementDisabled)
          return;
      desktopChanged();
      id currentApps = GET(workspace, "runningApplications");
      unsigned long nApps = MSG(unsigned long, currentApps, "count");
      for (unsigned long i = 0; i < nApps; i++)
          track(ONE(id, currentApps, "objectAtIndex:", unsigned long, i));
      environmentChanged();
    };
    id dist = GET(CLS("NSDistributedNotificationCenter"), "defaultCenter");
    listenSession(center, "NSWorkspaceSessionDidResignActiveNotification",
                  "NSWorkspaceSessionDidBecomeActiveNotification", SessionInactive, onLock, onUnlock);
    listenNotification(dist, MSG(const char *, (id)kTISNotifySelectedKeyboardInputSourceChanged, "UTF8String"),
                       ^(id note) {
                         (void)note;
                         if (expansion.tap)
                             expansionLayout();
                       });
    listenSession(dist, "com.apple.screenIsLocked", "com.apple.screenIsUnlocked", ScreenLocked, onLock, onUnlock);
    listenSession(center, "NSWorkspaceWillSleepNotification", "NSWorkspaceDidWakeNotification", SystemAsleep, onLock,
                  onUnlock);
    void (^activate)(id) = ^(id note) {
      id running = ONE(id, GET(note, "userInfo"), "objectForKey:", id, NSWorkspaceApplicationKey);
      expansionActivate();
      if (stash.count && !sessionLocked && !quitting)
          stashActivated(MSG(pid_t, running, "processIdentifier"));
      clipAppActivated(MSG(pid_t, running, "processIdentifier"));
      if (managementDisabled)
          return;
      schedule();
      track(running);
    };
    listenNotification(center, "NSWorkspaceDidActivateApplicationNotification", activate);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      if (!quitting)
          trimMemory();
    });
    MSG(void, pool, "drain");
    MSG(void, app, "run");
    return 0;
}
