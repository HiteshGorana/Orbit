#pragma once

// SMAppServiceStatus values from the Objective-C ServiceManagement header.
enum { LoginEnabled = 1, LoginRequiresApproval = 2 };
static void updateLoginItem(id entry, long status) {
    ONE(void, entry, "setState:", long, status == LoginEnabled);
    ONE(void, entry, "setTitle:", id,
        STR(status == LoginRequiresApproval ? "Approve Start at Login…" : "Start at Login"));
}
static void changeLogin(id service, id sender, void (^approve)(void), void (^failed)(id)) {
    long status = MSG(long, service, "status");
    if (status != LoginRequiresApproval) {
        id error = NULL;
        const char *operation = status == LoginEnabled ? "unregisterAndReturnError:" : "registerAndReturnError:";
        BOOL ok = ONE(BOOL, service, operation, id *, &error);
        status = MSG(long, service, "status");
        updateLoginItem(sender, status);
        if (!ok && status != LoginRequiresApproval) {
            failed(error);
            return;
        }
    }
    if (status == LoginRequiresApproval)
        approve();
}
static void toggleLogin(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    changeLogin(
        GET(CLS("SMAppService"), "mainAppService"), sender,
        ^{
          MSG(void, CLS("SMAppService"), "openSystemSettingsLoginItems");
        },
        ^(id error) {
          id alert = ONE(id, CLS("NSAlert"), "alertWithError:", id, error);
          ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
          MSG(long, alert, "runModal");
        });
}
