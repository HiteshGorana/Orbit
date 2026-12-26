#include "app/config_path.h"
#include "orbit.h"
#include "onboarding/onboarding.h"
#include <ctype.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <malloc/malloc.h>
#include <stdatomic.h>
#include "shared/channel.h"
#include "shared/ui.h"
#include "capture_worker.h"
#include <signal.h>
#include <strings.h>
#include <sys/file.h>
#include <unistd.h>
extern id const NSWorkspaceApplicationKey, NSEventTrackingRunLoopMode;

static id app, item;
static char path[PATH_MAX];
static bool useStarter, managementDisabled, snappingEnabled;
static id preferences;
static void closeLibrary(void);
static void closeSnapAreas(void);
static void closeSnapAssist(void);
static void handleSnapAssist(SnapEvent event);
static void closeStashSettings(void);
static void closeThrowSettings(void);
static void finishThrow(bool commit);
static void updatePointerMonitor(void);
static bool recordingLayoutKey(void);
static void snappingPermissionError(void);
static void toggleManagement(id, SEL, id);
static char boundMode[32];
static bool pending, quitting, sessionLocked;

static void stop(void);
static _Atomic bool trimPending;
static void scheduleTrimMemory(void) {
    if (atomic_exchange(&trimPending, true))
        return;
    dispatch_async(dispatch_get_main_queue(), ^{
      atomic_store(&trimPending, false);
      malloc_zone_pressure_relief(NULL, 0);
    });
}
static void trimMemory(void) {
    malloc_zone_pressure_relief(NULL, 0);
    scheduleTrimMemory();
}
static void captureAction(id self, SEL action, id sender);
static void quitAction(id self, SEL action, id sender);
static void quitNotice(id self, SEL action, id note);
static id listenNotification(id center, const char *name, void (^cb)(id));

#include "scratchpad/scratchpad.h"
#include "app/hud.h"

void schedule(void) {
    if (managementDisabled || pending || quitting || sessionLocked)
        return;
    pending = true;
    uint64_t generation = windowGeneration;
    dispatch_async(dispatch_get_main_queue(), ^{
      if (generation != windowGeneration)
          return;
      pending = false;
      if (!quitting && !sessionLocked)
          refresh();
    });
}

int screens(CGRect *out) {
    id list = GET(CLS("NSScreen"), "screens");
    int count = (int)MSG(unsigned long, list, "count");
    if (count > SPACES)
        count = SPACES;
    double height = CGDisplayBounds(CGMainDisplayID()).size.height;
    for (int i = 0; i < count; i++) {
        id screen = ONE(id, list, "objectAtIndex:", unsigned long, i);
        out[i] = rect(screen, "visibleFrame");
        out[i].origin.y = height - CGRectGetMaxY(out[i]);
    }
    return count;
}

static bool utilityBinding(const Binding *binding);
static void taskClose(void);
static bool taskVoiceInsert(id value);
static void closeLayoutPicker(bool restoreApp);
static void pmClosePanel(bool restoreApp);
static void closeRules(void);
static bool rulesVisible(void);
static void snippetOpen(const char *content);
static void promptOpenNewWithContent(const char *initialTitle, const char *initialContent);
#include "clipboard.h"
#include "voice/voice.h"
#include "app/orbit_panel.h"
#include "app/layout_picker.h"
#include "prompts.h"
static void refreshScratchpadBadge(void) { setTimerTitle(GET(item, "button")); }

static void scratchpadAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    if (!quitting && !sessionLocked)
        scratchpadToggle(GET(item, "button"), refreshScratchpadBadge);
}

static void openRules(bool focused);
static void refreshRules(int select);
static const char *rulesPath(void) {
    if (!useStarter ||
        !ONE(BOOL, GET(CLS("NSUserDefaults"), "standardUserDefaults"), "boolForKey:", id, STR("PreferStarter")))
        return path;
    id dir = GET(STR(path), "stringByDeletingLastPathComponent");
    return MSG(const char *, ONE(id, dir, "stringByAppendingPathComponent:", id, STR("starter-rules.toml")),
               "fileSystemRepresentation");
}
// Starter mode deliberately ignores the user's imported configuration.
static void loadStarterRules(Config *config) {
    if (!useStarter)
        return;
    const char *source = rulesPath();
    if (access(source, F_OK))
        return;
    Config *saved = calloc(1, sizeof *saved);
    if (!saved)
        return;
    if (load(source, saved)) {
        memcpy(config->rules, saved->rules, sizeof saved->rules);
        config->ruleCount = saved->ruleCount;
        config->skippedRuleCount = saved->skippedRuleCount;
    }
    free(saved);
}
#include "app/layout_store.h"
#include "hotkeys.h"

static void captureFinished(void) {
    if (quitting)
        return;
    char name[sizeof boundMode];
    strlcpy(name, boundMode, sizeof name);
    mode(name);
    restoreServiceHUD();
}

static void captureAction(id self, SEL action, id sender) {
    (void)self;
    (void)sender;
    (void)action;
    if (quitting || captureRunning())
        return;
    // Keep the system prompt with the long-lived manager. A false result can
    // mean macOS is still showing it, so don't activate a second dialog over it.
    if (__builtin_available(macOS 14.0, *)) {
        id defaults = GET(CLS("NSUserDefaults"), "standardUserDefaults");
        id key = STR("RequestedScreenCaptureAccess");
        if (!ONE(BOOL, defaults, "boolForKey:", id, key) && !CGPreflightScreenCaptureAccess()) {
            ((void (*)(id, SEL, BOOL, id))objc_msgSend)(defaults, sel_registerName("setBool:forKey:"), YES, key);
            if (!CGRequestScreenCaptureAccess())
                return;
        }
    }
    dismissHUD();
    closeLibrary();
    closeSnapAreas();
    closeSnapAssist();
    closeStashSettings();
    closeThrowSettings();
    finishThrow(false);
    taskClose();
    closeLayoutPicker(false);
    clipClosePanel(false);
    pmClosePanel(false);
    closeRules();
    // Let the editor receive Escape and typing even in a custom binding mode.
    clearKeysFrom(0);
    if (!spawnCaptureWorker(captureFinished))
        captureFinished();
}

#include "status_menu.h"
#include "manager_lifecycle.h"
#include "app/diagnostics.h"

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--recovery-worker"))
        return recoveryWorker();
    if (argc == 2 && !strcmp(argv[1], "--capture"))
        return runCaptureWorker();
    bool smoke = argc == 2 && !strcmp(argv[1], "--check-menu");
    bool check = argc >= 2 && !strcmp(argv[1], "--check-config");
    bool resumeSetup = argc == 2 && !strcmp(argv[1], "--continue-setup");
    bool previewSetup = argc == 2 && !strcmp(argv[1], "--preview-onboarding");
    if (argc > 1 && !check && !smoke && !resumeSetup && !previewSetup) {
        fprintf(stderr,
                "Usage: Orbit [--check-config [file] | --check-menu | --preview-onboarding | --continue-setup]\n");
        return 1;
    }
    const char *home = getenv("HOME");
    if (!home)
        return 1;
    id pool = GET(CLS("NSAutoreleasePool"), "new");
#if defined(ORBIT_RELEASE) && ORBIT_INSTALLABLE
    // Only a normal launch can redirect. The child uses --continue-setup to prevent loops.
    if (argc == 1 && reopenInstalledOrbit()) {
        MSG(void, pool, "drain");
        return 0;
    }
#endif
    preferences = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    bool migrate = ORBIT_INSTALLABLE && !check && !smoke && !previewSetup &&
                   !ONE(BOOL, preferences, "boolForKey:", id, STR("ConfigPathMigrated"));
    if (!resolveConfigPath(path, home, migrate)) {
        if (migrate) {
            app = GET(CLS("NSApplication"), "sharedApplication");
            startupError("Couldn’t prepare your Orbit configuration. Check file permissions in ~/.config.");
        }
        MSG(void, pool, "drain");
        return 1;
    }
    if (migrate)
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), YES,
                                                    STR("ConfigPathMigrated"));
    if (check && argc == 3)
        strlcpy(path, argv[2], sizeof path);
    bool missing = access(path, F_OK) && errno == ENOENT && !(check && argc == 3);
    bool first = previewSetup || (!check && !smoke && !ONE(BOOL, preferences, "boolForKey:", id, STR("SetupComplete")));
    useStarter = missing || (!check && !first && ONE(BOOL, preferences, "boolForKey:", id, STR("PreferStarter")));
    bool validFile = load(useStarter ? NULL : path, &cfg);
    if (!validFile && !(first && !useStarter && load(NULL, &cfg))) {
        if (!check && !smoke) {
            app = GET(CLS("NSApplication"), "sharedApplication");
            char reason[PATH_MAX + 192];
            snprintf(reason, sizeof reason,
                     "Orbit couldn’t read %s. Check the file permissions and shortcut "
                     "bindings, or rename the file and reopen Orbit to use the defaults.",
                     path);
            startupError(reason);
        }
        MSG(void, pool, "drain");
        return 1;
    }
    if (check) {
        printConfiguration();
        MSG(void, pool, "drain");
        return 0;
    }
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    uiInstallEditMenu();
    loadClipboardPreference(preferences);
    SetupRequest request = {.mode = resumeSetup ? SetupAfterInstall : SetupFirstLaunch,
                            .sessionOnly = !history.enabled,
                            .retentionDays = history.days,
                            .config = &cfg,
                            .configPath = missing ? NULL : path,
                            .validFile = validFile};
    if (previewSetup) {
        // Never enter runManager or commit the choices made in this process.
        request.mode = SetupPreview;
        runOnboarding(request);
        MSG(void, pool, "drain");
        return 0;
    }
    if (smoke) {
        bool ok = checkMenu();
        MSG(void, pool, "drain");
        return !ok;
    }
    SetupResult choices = {0};
    loadWindowPreferences();
    if (first || (!managementDisabled && !AXIsProcessTrusted())) {
        if (!first)
            request.mode = SetupAccessOnly;
        request.loginEnabled =
            ORBIT_INSTALLABLE && MSG(long, GET(CLS("SMAppService"), "mainAppService"), "status") == LoginEnabled;
        choices = runOnboarding(request);
        if (!choices.accepted) {
            MSG(void, pool, "drain");
            return 0;
        }
        if (first)
            useStarter = missing || choices.preferStarter;
    }
    return runManager(home, pool, first ? &choices : NULL);
}
