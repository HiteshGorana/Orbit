#pragma once

// Ask only after setup succeeds and the shared lock is already held.
enum Handoff { HandoffFailed, HandoffCancelled, HandoffReady };
static enum Handoff confirmHandoff(void) {
    id apps = ONE(id, CLS("NSRunningApplication"), "runningApplicationsWithBundleIdentifier:", id, STR(OTHER_ID));
    id other = GET(apps, "firstObject");
    const char *name = OTHER_NAME;
    if (!other) {
#ifdef ORBIT_LOCAL
        name = "Orbit Dev";
        apps = ONE(id, CLS("NSRunningApplication"), "runningApplicationsWithBundleIdentifier:", id,
                   STR("local.orbit.dev"));
#else
        name = "Orbit Local";
        apps = ONE(id, CLS("NSRunningApplication"), "runningApplicationsWithBundleIdentifier:", id,
                   STR("local.orbit.local"));
#endif
        other = GET(apps, "firstObject");
    }
    if (!other)
        return HandoffFailed;
    char detail[192];
    snprintf(detail, sizeof detail,
             "%s is running. Switching will quit it and restore your windows. Each app keeps its own settings.", name);
    id alert = GET(CLS("NSAlert"), "new");
    ONE(void, alert, "setMessageText:", id, STR("Switch to " ORBIT_NAME "?"));
    ONE(void, alert, "setInformativeText:", id, STR(detail));
    ONE(id, alert, "addButtonWithTitle:", id, STR("Switch"));
    ONE(id, alert, "addButtonWithTitle:", id, STR("Cancel"));
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    long answer = MSG(long, alert, "runModal");
    MSG(void, alert, "release");
    if (answer != 1000)
        return HandoffCancelled;
    if (!MSG(BOOL, other, "terminate"))
        return HandoffFailed;
    // Keep AppKit responsive while the other manager saves its session.
    id deadline = ONE(id, CLS("NSDate"), "dateWithTimeIntervalSinceNow:", double, 5.);
    while (!MSG(BOOL, other, "isTerminated") && MSG(double, deadline, "timeIntervalSinceNow") > 0) {
        id tick = ONE(id, CLS("NSDate"), "dateWithTimeIntervalSinceNow:", double, .05);
        ONE(void, GET(CLS("NSRunLoop"), "currentRunLoop"), "runUntilDate:", id, tick);
    }
    return MSG(BOOL, other, "isTerminated") ? HandoffReady : HandoffFailed;
}
