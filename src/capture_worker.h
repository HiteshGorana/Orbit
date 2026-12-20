#pragma once

static pid_t capturePid;
static dispatch_source_t captureExit;
static int captureOut = -1;
static unsigned char savedStyles[256];
static size_t savedStyleSize;
static bool captureRunning(void) { return capturePid > 0 || captureActive(); }
static void stopCaptureWorker(void) {
    if (capturePid > 0)
        kill(capturePid, SIGTERM);
    cancelCapture();
}

static void captureFinished(void) {
    if (quitting)
        return;
    char name[sizeof boundMode];
    strlcpy(name, boundMode, sizeof name);
    mode(name);
    restoreServiceHUD();
}
// Each direction carries one small, atomic pipe write (below PIPE_BUF).
static void sendStyles(int fd, const void *data, size_t size) {
    while (write(fd, data, size) < 0 && errno == EINTR) {
    }
}
static ssize_t readStyles(int fd, void *data, size_t capacity) {
    ssize_t got;
    do {
        got = read(fd, data, capacity);
    } while (got < 0 && errno == EINTR);
    return got;
}
// Run capture and history in a disposable child so ScreenCaptureKit, Swift,
// Metal and full-screen backing stores never remain in the long-running manager.
static bool spawnCaptureWorker(bool history) {
    char exe[PATH_MAX];
    uint32_t len = sizeof exe;
    if (_NSGetExecutablePath(exe, &len))
        return false;
    int inPipe[2] = {-1, -1}, outPipe[2] = {-1, -1};
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return false;
    bool ok = true;
    if (!history) {
        ok = !pipe(inPipe) && !pipe(outPipe) && !fcntl(inPipe[1], F_SETFD, FD_CLOEXEC) &&
             !fcntl(outPipe[0], F_SETFD, FD_CLOEXEC) &&
             !posix_spawn_file_actions_adddup2(&actions, inPipe[0], STDIN_FILENO) &&
             !posix_spawn_file_actions_adddup2(&actions, outPipe[1], STDOUT_FILENO) &&
             (inPipe[0] == STDIN_FILENO || !posix_spawn_file_actions_addclose(&actions, inPipe[0])) &&
             (outPipe[1] == STDOUT_FILENO || !posix_spawn_file_actions_addclose(&actions, outPipe[1]));
        if (ok && savedStyleSize)
            sendStyles(inPipe[1], savedStyles, savedStyleSize);
    }
    pid_t pid = 0;
    if (ok)
        ok = !posix_spawn(&pid, exe, &actions, NULL, (char *[]){exe, history ? "--history" : "--capture", NULL},
                          environ);
    posix_spawn_file_actions_destroy(&actions);
    if (inPipe[0] >= 0)
        close(inPipe[0]);
    if (inPipe[1] >= 0)
        close(inPipe[1]);
    if (outPipe[1] >= 0)
        close(outPipe[1]);
    if (!ok) {
        if (outPipe[0] >= 0)
            close(outPipe[0]);
        return false;
    }
    dispatch_source_t src =
        dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, pid, DISPATCH_PROC_EXIT, dispatch_get_main_queue());
    if (!src) {
        kill(pid, SIGTERM);
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
        }
        if (outPipe[0] >= 0)
            close(outPipe[0]);
        return false;
    }
    capturePid = pid;
    captureExit = src;
    captureOut = outPipe[0];
    dispatch_source_set_event_handler(src, ^{
      while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
      }
      if (captureOut >= 0) {
          ssize_t got = readStyles(captureOut, savedStyles, sizeof savedStyles);
          if (got > 0)
              savedStyleSize = (size_t)got;
          close(captureOut);
          captureOut = -1;
      }
      dispatch_source_cancel(src);
      dispatch_release(src);
      if (captureExit == src) {
          captureExit = NULL;
          capturePid = 0;
      }
      captureFinished();
    });
    dispatch_resume(src);
    return true;
}
static void captureAction(id self, SEL action, id sender) {
    (void)self;
    (void)sender;
    if (quitting || captureRunning())
        return;
    dismissHUD();
    // Let the editor receive Escape and typing even in a custom binding mode.
    clearKeysFrom(0);
    if (!spawnCaptureWorker(action == sel_registerName("history:")))
        captureFinished();
}

static bool workerHistory;
static void workerFinished(void) {
    if (!workerHistory) {
        unsigned char buf[256];
        size_t len = captureStyles(buf, sizeof buf);
        if (len)
            sendStyles(STDOUT_FILENO, buf, len);
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      ONE(void, app, "terminate:", id, NULL);
    });
}
static int runCaptureWorker(bool history) {
    workerHistory = history;
    signal(SIGPIPE, SIG_IGN);
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    signal(SIGTERM, SIG_IGN);
    signal(SIGINT, SIG_IGN);
    dispatch_source_t term = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0,
                                                    dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0));
    dispatch_source_set_event_handler(term, ^{
      // A failure alert may be running a nested event loop inside a main-queue callback.
      CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
        if (GET(app, "modalWindow"))
            MSG(void, app, "abortModal");
        else if (captureActive())
            cancelCapture();
        else
            ONE(void, app, "terminate:", id, NULL);
      });
      CFRunLoopWakeUp(CFRunLoopGetMain());
    });
    dispatch_resume(term);
    if (history) {
        beginHistory(workerFinished);
    } else {
        unsigned char buf[256];
        ssize_t got = readStyles(STDIN_FILENO, buf, sizeof buf);
        if (got > 0)
            restoreCaptureStyles(buf, (size_t)got);
        id icon = GET(indicatorImage(), "retain");
        beginCapture(workerFinished, icon);
    }
    MSG(void, pool, "drain");
    MSG(void, app, "run");
    return 0;
}
