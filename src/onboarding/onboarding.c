#include "onboarding/onboarding.h"
#include "shared/channel.h"
#include "shared/ui.h"
#include <dispatch/dispatch.h>
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;

static id app;
enum SetupPage { Welcome, Configuration, Access, Ready };
enum SetupAction {
    InstallOrbit,
    Forward,
    Back,
    Starter,
    Existing,
    ApplyConfiguration,
    Settings,
    Finish,
    Cancel,
    Login,
    Automatic,
    SaveClipboard
};
static struct {
    id window, target, view, timer, icons[3], cards[2], radios[2], tracks[3], tilingLabel, clipboardHint;
    enum SetupPage page;
    SetupRequest request;
    SetupResult result;
    bool granted, simulatedInstall, selectStarter, resumeReady, showAccessStep;
    int fileSpaces, fileBindings;
} setup;

static bool isPreview(void) { return setup.request.mode == SetupPreview; }
static void setupPage(enum SetupPage page);

bool onboardingHandlesKey(const Binding *binding) {
    (void)binding;
    return setup.window != NULL;
}

#include "onboarding/installation.h"
#include "onboarding/access.h"
#include "onboarding/controls.h"
#include "onboarding/previews.h"
#include "onboarding/pages.h"

static enum SetupPage afterWelcome(void) {
    if (setup.request.mode == SetupReplay)
        return Ready;
    return setup.request.configPath ? Configuration : Access;
}

static enum SetupPage previousPage(void) {
    switch (setup.page) {
    case Ready:
        if (setup.request.configPath && setup.request.mode != SetupReplay)
            return Configuration;
        return Welcome;
    case Access:
        return setup.request.configPath ? Configuration : Welcome;
    default:
        return Welcome;
    }
}

static void chooseSetup(id self, SEL selector, id sender) {
    (void)self;
    (void)selector;
    switch (MSG(long, sender, "tag")) {
    case InstallOrbit:
        if (isPreview()) {
            setup.simulatedInstall = true;
            setupPage(afterWelcome());
        } else
            installOrbit();
        break;
    case Forward:
        if (setup.page == Welcome)
            setupPage(afterWelcome());
        else if (setupHasAccess()) {
            if (setup.request.mode != SetupAccessOnly)
                setupPage(Ready);
            else {
                setup.result.accepted = true;
                MSG(void, app, "stopModal");
            }
        } else
            checkAccess();
        break;
    case Back:
        setup.resumeReady = false;
        setupPage(previousPage());
        break;
    case Starter:
    case Existing:
        setup.selectStarter = MSG(long, sender, "tag") == Starter;
        for (int i = 0; i < 2; i++) {
            bool selected = i == setup.selectStarter;
            ONE(void, setup.radios[i], "setState:", long, selected);
            ONE(void, setup.cards[i], "setFillColor:", id, selected ? setupTint(0.18) : uiInkColor(0.045));
            ONE(void, setup.cards[i], "setBorderColor:", id, selected ? setupTint(0.40) : uiInkColor(0.08));
        }
        break;
    case ApplyConfiguration:
        setup.result.preferStarter = setup.selectStarter;
        if (!load(setup.result.preferStarter ? NULL : setup.request.configPath, setup.request.config)) {
            setup.request.validFile = false;
            setup.selectStarter = true;
            setupPage(Configuration);
        } else
            setupPage(Access);
        break;
    case Settings: {
        if (isPreview()) {
            setup.granted = true;
            setupPage(Ready);
            break;
        }
        requestAccess();
        break;
    }
    case Login:
        setup.result.login = MSG(long, sender, "state") == 1;
        if (setup.tracks[0])
            ONE(void, setup.tracks[0], "setFillColor:", id,
                setupColor(setup.result.login ? "systemBlueColor" : "systemGrayColor"));
        break;
    case Automatic:
        setup.result.automatic = MSG(long, sender, "state") == 1;
        if (setup.tracks[1])
            ONE(void, setup.tracks[1], "setFillColor:", id,
                setupColor(setup.result.automatic ? "systemBlueColor" : "systemGrayColor"));
        updateTilingPreview();
        break;
    case SaveClipboard:
        setup.result.saveClipboard = MSG(long, sender, "state") == 1;
        if (setup.tracks[2])
            ONE(void, setup.tracks[2], "setFillColor:", id,
                setupColor(setup.result.saveClipboard ? "systemBlueColor" : "systemGrayColor"));
        updateClipboardHint();
        break;
    case Finish:
        if (setup.request.mode != SetupReplay && !setupHasAccess()) {
            setup.resumeReady = true;
            setupPage(Access);
            break;
        }
        setup.result.accepted = true;
        MSG(void, app, "stopModal");
        break;
    case Cancel:
        MSG(void, app, "abortModal");
        break;
    }
}
static BOOL setupShouldClose(id self, SEL selector, id sender) {
    (void)self;
    (void)selector;
    (void)sender;
    MSG(void, app, "abortModal");
    return NO;
}
static void setupPerformClose(id self, SEL selector, id sender) {
    (void)self;
    (void)selector;
    (void)sender;
    MSG(void, app, "abortModal");
}
SetupResult runOnboarding(SetupRequest request) {
    if (setup.window)
        return (SetupResult){0};
    app = GET(CLS("NSApplication"), "sharedApplication");
    memset(&setup, 0, sizeof setup);
    setup.request = request;
    setup.showAccessStep = request.mode != SetupReplay && !setupHasAccess();
    setup.selectStarter = !request.validFile;
    setup.fileSpaces = request.config->n;
    setup.fileBindings = request.config->count;
    setup.result =
        (SetupResult){.automatic = true, .login = request.loginEnabled, .saveClipboard = !request.sessionOnly};
    Class cls = CLS("OrbitWelcome");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSObject"), "OrbitWelcome", 0);
        class_addMethod(cls, sel_registerName("choose:"), (IMP)chooseSetup, "v@:@");
        class_addMethod(cls, sel_registerName("windowShouldClose:"), (IMP)setupShouldClose,
                        __OBJC_BOOL_IS_BOOL ? "B@:@" : "c@:@");
        objc_registerClassPair(cls);
    }
    Class panelCls = CLS("OrbitSetupPanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitSetupPanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)setupCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)setupCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("performClose:"), (IMP)setupPerformClose, "v@:@");
        objc_registerClassPair(panelCls);
    }
    setup.target = GET(cls, "new");
    setup.window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0, 0, SetupWidth, SetupHeight + TitleHeight), 1UL << 7, 2, NO);
    const char *winTitle = isPreview() ? ORBIT_NAME " — Preview" : ORBIT_NAME;
    setupGlass(winTitle);
    ONE(void, setup.window, "setTitle:", id, STR(winTitle));
    ONE(void, setup.window, "setReleasedWhenClosed:", BOOL, NO);
    ONE(void, setup.window, "setDelegate:", id, setup.target);
    if (request.mode == SetupAfterInstall)
        setupPage(afterWelcome());
    else
        setupPage(request.mode == SetupAccessOnly ? Access : Welcome);
    MSG(void, setup.window, "center");
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(long, app, "runModalForWindow:", id, setup.window);
    stopAccessTimer();
    ONE(void, setup.window, "setDelegate:", id, NULL);
    MSG(void, setup.window, "close");
    MSG(void, setup.window, "release");
    MSG(void, setup.target, "release");
    for (int i = 0; i < 3; i++)
        MSG(void, setup.icons[i], "release");
    setup.window = NULL;
    return setup.result;
}
