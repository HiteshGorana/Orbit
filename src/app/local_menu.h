#pragma once

#ifdef ORBIT_LOCAL
#include "shared/child.h"

static id buildStatus, autoRebuild, rebuildItem;
static id localBuildFile(const char *name) {
    id bundle = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    return ONE(id, GET(bundle, "stringByDeletingLastPathComponent"), "stringByAppendingPathComponent:", id, STR(name));
}
static bool localBusy(const char *name) {
    int fd = open(MSG(const char *, localBuildFile(name), "fileSystemRepresentation"), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    bool busy = flock(fd, LOCK_SH | LOCK_NB) && errno == EWOULDBLOCK;
    close(fd);
    return busy;
}
static void updateDeveloperMenu(id menu) {
    if (!buildStatus || menu != GET(buildStatus, "menu"))
        return;
    bool building = localBusy("local-build.lock");
    bool failed = !access(MSG(const char *, localBuildFile("local-build.failed"), "fileSystemRepresentation"), F_OK);
    ONE(void, buildStatus, "setTitle:", id, STR(building ? "Building…" : failed ? "Last Build Failed" : "Build Ready"));
    ONE(void, buildStatus, "setHidden:", BOOL, !building && !failed);
    ONE(void, rebuildItem, "setEnabled:", BOOL, !building);
    ONE(void, autoRebuild, "setState:", long, localBusy("local-watch.lock"));
}
static bool startLocalBuild(bool watch) {
    if (watch && localBusy("local-watch.lock")) {
        int fd = open(MSG(const char *, localBuildFile("local-watch.stop"), "fileSystemRepresentation"),
                      O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
        return fd >= 0 && !close(fd);
    }
    id log = localBuildFile("local-build.log");
    id root = GET(GET(log, "stringByDeletingLastPathComponent"), "stringByDeletingLastPathComponent");
    char *args[] = {
        "/usr/bin/make",      "-C", MSG(char *, root, "fileSystemRepresentation"), watch ? "watch" : "restart",
        "ORBIT_LOCAL_MENU=1", NULL};
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return false;
    pid_t pid;
    bool ok =
        !posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, MSG(const char *, log, "fileSystemRepresentation"),
                                          O_WRONLY | O_CREAT | O_APPEND, 0600) &&
        !posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO) &&
        !posix_spawn(&pid, args[0], &actions, NULL, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (ok)
        observeChild(pid, ^{
                     });
    return ok;
}

static void localAction(id self, SEL action, id sender) {
    (void)self;
    (void)sender;
    id bundle = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    bool watch = action == sel_registerName("watchLocal:");
    if (watch || action == sel_registerName("rebuildLocal:")) {
        if (!startLocalBuild(watch))
            MSG(void, CLS("NSSound"), "beep");
        return;
    }
    bool buildLog = action == sel_registerName("openBuildLog:");
    id log = localBuildFile(buildLog ? "local-build.log" : "local.log");
    if (buildLog || action == sel_registerName("openLocalConfig:") || action == sel_registerName("openLocalLog:")) {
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
static void developerMenu(id menu, id target, id revision) {
    id entry = menuEntry(menu, NULL, "Developer", NULL);
    id sub = GET(CLS("NSMenu"), "new");
    ONE(void, sub, "setDelegate:", id, target);
    ONE(void, sub, "setAutoenablesItems:", BOOL, NO);
    if (revision)
        ONE(void, menuEntry(sub, NULL, MSG(const char *, revision, "UTF8String"), NULL), "setEnabled:", BOOL, NO);
    buildStatus = menuEntry(sub, NULL, "Build Ready", NULL);
    ONE(void, buildStatus, "setEnabled:", BOOL, NO);
    rebuildItem = menuEntry(sub, target, "Rebuild & Restart", "rebuildLocal:");
    autoRebuild = menuEntry(sub, target, "Auto-rebuild on Changes", "watchLocal:");
    menuEntry(sub, target, "Show Build Log", "openBuildLog:");
    ONE(void, sub, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    menuEntry(sub, target, "Restart Orbit Local", "restartLocal:");
    menuEntry(sub, target, "Replay Onboarding…", "welcome:");
    menuEntry(sub, target, "Open Configuration", "openLocalConfig:");
    menuEntry(sub, target, "Open Runtime Log", "openLocalLog:");
    ONE(void, sub, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    if (stableInstalled())
        menuEntry(sub, target, "Switch to Stable", "switchToStable:");
    menuEntry(sub, target, "Reset Local Preferences…", "resetLocal:");
    ONE(void, entry, "setSubmenu:", id, sub);
    MSG(void, sub, "release");
}
#endif
