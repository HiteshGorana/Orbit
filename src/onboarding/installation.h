#pragma once

static const char installPath[] = "/Applications/" ORBIT_NAME ".app";

static bool launchInstalledOrbit(void) {
    pid_t child;
    char *args[] = {"/usr/bin/open", "-n", (char *)installPath, "--args", "--continue-setup", NULL};
    int result = posix_spawn(&child, args[0], NULL, NULL, args, environ);
    int status = 0;
    if (!result) {
        while (waitpid(child, &status, 0) < 0) {
            if (errno != EINTR) {
                result = errno;
                break;
            }
        }
    }
    return !result && WIFEXITED(status) && !WEXITSTATUS(status);
}

bool matchingTranslocatedCopy(const char *sourcePath, const char *destinationPath) {
    if (!sourcePath || !strstr(sourcePath, "/AppTranslocation/"))
        return false;
    id files = GET(CLS("NSFileManager"), "defaultManager");
    // Compare the entire bundle, including the signature and embedded updater.
    return ((BOOL (*)(id, SEL, id, id))objc_msgSend)(files, sel_registerName("contentsEqualAtPath:andPath:"),
                                                     STR(sourcePath), STR(destinationPath));
}

bool reopenInstalledOrbit(void) {
    id source = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    return matchingTranslocatedCopy(MSG(const char *, source, "fileSystemRepresentation"), installPath) &&
           launchInstalledOrbit();
}

static bool offerInstall(void) {
    if ((!ORBIT_INSTALLABLE || setup.request.mode != SetupFirstLaunch) && !isPreview())
        return false;
    if (isPreview())
        return !setup.simulatedInstall;
    id source = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    id userApps = GET(STR("~/Applications"), "stringByExpandingTildeInPath");
    return ONE(BOOL, source, "hasSuffix:", id, STR(".app")) &&
           !ONE(BOOL, source, "hasPrefix:", id, STR("/Applications/")) &&
           !ONE(BOOL, source, "hasPrefix:", id, ONE(id, userApps, "stringByAppendingString:", id, STR("/")));
}

static void installError(id message, id detail) {
    id alert = GET(CLS("NSAlert"), "new");
    ONE(void, alert, "setMessageText:", id, message);
    ONE(void, alert, "setInformativeText:", id, detail);
    MSG(long, alert, "runModal");
    MSG(void, alert, "release");
}

static void installOrbit(void) {
    id files = GET(CLS("NSFileManager"), "defaultManager");
    id source = GET(GET(CLS("NSBundle"), "mainBundle"), "bundlePath");
    id destination = STR(installPath);
    if (ONE(BOOL, files, "fileExistsAtPath:", id, destination)) {
        installError(STR(ORBIT_NAME " is already in Applications"),
                     STR("The existing app hasn’t been replaced. Open it from Applications or choose Use Here."));
        return;
    }
    // Exclusive rename prevents replacing another installation. On a mounted image
    // or another volume, copy the bundle and leave the source intact.
    if (renamex_np(MSG(const char *, source, "fileSystemRepresentation"), installPath, RENAME_EXCL)) {
        id error = NULL;
        if (!((BOOL (*)(id, SEL, id, id, id *))objc_msgSend)(files, sel_registerName("copyItemAtPath:toPath:error:"),
                                                             source, destination, &error)) {
            installError(STR("Couldn’t install " ORBIT_NAME " in Applications"),
                         error ? GET(error, "localizedDescription") : STR("Choose Use Here to continue."));
            return;
        }
    }
    // Launch a distinct instance so its workers, login item and permission requests
    // all use the installed bundle. The current process has not taken the manager lock.
    if (!launchInstalledOrbit())
        installError(STR(ORBIT_NAME " is in Applications"),
                     STR("Open " ORBIT_NAME " from Applications to finish setup."));
    MSG(void, app, "abortModal");
}
