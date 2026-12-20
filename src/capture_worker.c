#include "capture_worker.h"
#include "screenshots/capture.h"
#include "shared/child.h"
#include "shared/ui.h"
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <unistd.h>
extern char **environ;

static pid_t capturePid;
static unsigned char savedStyles[256];
static size_t savedStyleSize;
_Static_assert(sizeof savedStyles <= PIPE_BUF, "style messages must be atomic");

bool captureRunning(void) { return capturePid > 0 || captureActive(); }
void stopCaptureWorker(void) {
    if (capturePid > 0)
        kill(capturePid, SIGTERM);
    cancelCapture();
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
bool spawnCaptureWorker(bool history, void (*finished)(void)) {
    if (captureRunning())
        return false;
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
             !fcntl(outPipe[0], F_SETFD, FD_CLOEXEC) && !fcntl(outPipe[0], F_SETFL, O_NONBLOCK) &&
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
    capturePid = pid;
    int output = outPipe[0];
    observeChild(pid, ^{
      if (output >= 0) {
          ssize_t got = readStyles(output, savedStyles, sizeof savedStyles);
          if (got > 0)
              savedStyleSize = (size_t)got;
          close(output);
      }
      capturePid = 0;
      finished();
    });
    return true;
}

static void workerFinished(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
      ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "terminate:", id, NULL);
    });
}

static void captureCompleted(void) {
    unsigned char buf[sizeof savedStyles];
    size_t len = captureStyles(buf, sizeof buf);
    if (len)
        sendStyles(STDOUT_FILENO, buf, len);
    workerFinished();
}

int runCaptureWorker(bool history) {
    signal(SIGPIPE, SIG_IGN);
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    id app = GET(CLS("NSApplication"), "sharedApplication");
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
        unsigned char buf[sizeof savedStyles];
        ssize_t got = readStyles(STDIN_FILENO, buf, sizeof buf);
        if (got > 0)
            restoreCaptureStyles(buf, (size_t)got);
        id icon = GET(indicatorImage(), "retain");
        beginCapture(captureCompleted, icon);
    }
    MSG(void, pool, "drain");
    MSG(void, app, "run");
    return 0;
}
