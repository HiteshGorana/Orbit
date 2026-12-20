#include "onboarding/onboarding.h"
#include "shared/channel.h"
#include "shared/ui.h"
#include <dispatch/dispatch.h>
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;

const Binding *practiceBinding(const Config *config, const char *commandName, const char *name) {
    char commandText[160];
    int length = snprintf(commandText, sizeof commandText, "%s %s", commandName, name);
    if (length < 0 || (size_t)length >= sizeof commandText)
        return NULL;
    for (int i = 0; i < config->count; i++) {
        const Binding *b = &config->binds[i];
        if (!strcmp(b->mode, "main") && b->count == 1 && !strcmp(b->cmd[0], commandText))
            return b;
    }
    return NULL;
}

static id app;
enum SetupPage { Welcome, Configuration, Access, Practice, Ready };
enum SetupAction {
    InstallOrbit,
    Forward,
    Back,
    Starter,
    Existing,
    ApplyConfiguration,
    Settings,
    Demonstrate,
    Skip,
    Finish,
    Cancel,
    Login,
    Automatic,
    SaveClipboard
};
static struct {
    id window, target, view, timer, icons[3], cards[2], radios[2], tilingLabel, clipboardHint;
    enum SetupPage page;
    SetupRequest request;
    SetupResult result;
    bool granted, simulatedInstall, selectStarter, resumeReady, showAccessStep;
    int step, fileSpaces, fileBindings;
    const Binding *keys[3];
    const char *spaces[2];
} setup;

static bool isPreview(void) { return setup.request.mode == SetupPreview; }
static void setupPage(enum SetupPage page);

#include "onboarding/installation.h"
#include "onboarding/access.h"
#include "onboarding/controls.h"
#include "onboarding/previews.h"
#include "onboarding/practice.h"
#include "onboarding/pages.h"

static enum SetupPage afterWelcome(void) {
    if (setup.request.mode == SetupReplay)
        return Practice;
    return setup.request.configPath ? Configuration : Access;
}

static enum SetupPage previousPage(void) {
    switch (setup.page) {
    case Ready:
        if (setup.step == 3)
            setup.step--;
        return Practice;
    case Practice:
        if (setup.step > 0) {
            setup.step--;
            return Practice;
        }
        return setup.request.configPath ? Configuration : Welcome;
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
                setupPage(Practice);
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
            ONE(void, setup.cards[i], "setFillColor:", id, selected ? setupTint(.14) : uiInkColor(.035));
            ONE(void, setup.cards[i], "setBorderColor:", id,
                setupColor(selected ? "systemBlueColor" : "separatorColor"));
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
            setupPage(Access);
            break;
        }
        requestAccess();
        break;
    }
    case Skip:
        setupPage(Ready);
        break;
    case Demonstrate:
        advancePractice();
        break;
    case Login:
        setup.result.login = MSG(long, sender, "state") == 1;
        break;
    case Automatic:
        setup.result.automatic = MSG(long, sender, "state") == 1;
        updateTilingPreview();
        break;
    case SaveClipboard:
        setup.result.saveClipboard = MSG(long, sender, "state") == 1;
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
    setup.result = (SetupResult){
        .automatic = true, .login = request.loginEnabled, .saveClipboard = !request.sessionOnly};
    Class cls = CLS("OrbitWelcome");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSObject"), "OrbitWelcome", 0);
        class_addMethod(cls, sel_registerName("choose:"), (IMP)chooseSetup, "v@:@");
        class_addMethod(cls, sel_registerName("windowShouldClose:"), (IMP)setupShouldClose,
                        __OBJC_BOOL_IS_BOOL ? "B@:@" : "c@:@");
        objc_registerClassPair(cls);
    }
    setup.target = GET(cls, "new");
    setup.window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0, 0, SetupWidth, SetupHeight + TitleHeight), 3 | (1UL << 15), 2, NO); // Full-size content view
    setupGlass();
    ONE(void, setup.window, "setTitle:", id, STR(isPreview() ? ORBIT_NAME " — Preview" : ORBIT_NAME));
    ONE(void, setup.window, "setReleasedWhenClosed:", BOOL, NO);
    ONE(void, setup.window, "setDelegate:", id, setup.target);
    if (request.mode == SetupAfterInstall)
        setupPage(afterWelcome());
    else
        setupPage(request.mode == SetupAccessOnly ? Access : Welcome);
    MSG(void, setup.window, "center");
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    id monitor = monitorPracticeKeys();
    ONE(long, app, "runModalForWindow:", id, setup.window);
    ONE(void, CLS("NSEvent"), "removeMonitor:", id, monitor);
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
