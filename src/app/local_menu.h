#pragma once

#ifdef ORBIT_LOCAL
static void localAction(id self, SEL action, id sender) {
    (void)self;
    (void)sender;
    id bundle = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    id log = ONE(id, GET(bundle, "stringByDeletingLastPathComponent"), "stringByAppendingPathComponent:", id,
                 STR("local.log"));
    if (action == sel_registerName("openLocalConfig:") || action == sel_registerName("openLocalLog:")) {
        bool config = action == sel_registerName("openLocalConfig:");
        id file = config ? STR(path) : log;
        const char *target = MSG(const char *, file, "fileSystemRepresentation");
        int error = mkpath_np(
            MSG(const char *, GET(file, "stringByDeletingLastPathComponent"), "fileSystemRepresentation"), 0700);
        if (error && error != EEXIST) {
            MSG(void, CLS("NSSound"), "beep");
            return;
        }
        FILE *stream = fopen(target, "wx");
        if (stream) {
            if (config)
                fputs(starterConfig(), stream);
            if (fclose(stream)) {
                MSG(void, CLS("NSSound"), "beep");
                return;
            }
        }
        if (!ONE(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "openFile:", id, file))
            MSG(void, CLS("NSSound"), "beep");
        return;
    }
    bool reset = action == sel_registerName("resetLocal:");
    if (reset) {
        id alert = GET(CLS("NSAlert"), "new");
        ONE(void, alert, "setMessageText:", id, STR("Reset Orbit Local preferences and restart?"));
        ONE(void, alert, "setInformativeText:", id, STR("Your notes and configuration file will be kept."));
        ONE(id, alert, "addButtonWithTitle:", id, STR("Cancel"));
        ONE(id, alert, "addButtonWithTitle:", id, STR("Reset"));
        long answer = MSG(long, alert, "runModal");
        MSG(void, alert, "release");
        if (answer != 1001)
            return;
    }
    launchAfterExit(MSG(char *, bundle, "fileSystemRepresentation"), MSG(char *, log, "fileSystemRepresentation"),
                    reset);
}
static void developerMenu(id menu, id target) {
    id entry = menuEntry(menu, NULL, "Developer", NULL);
    id sub = GET(CLS("NSMenu"), "new");
    menuEntry(sub, target, "Restart Orbit Local", "restartLocal:");
    menuEntry(sub, target, "Replay Onboarding…", "welcome:");
    menuEntry(sub, target, "Open Configuration", "openLocalConfig:");
    menuEntry(sub, target, "Open Log", "openLocalLog:");
    menuEntry(sub, target, "Reset Local Preferences…", "resetLocal:");
    ONE(void, entry, "setSubmenu:", id, sub);
    MSG(void, sub, "release");
}
#endif
