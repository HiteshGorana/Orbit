// Keep original frames in a separate process. EOF also arrives on SIGKILL.
// No polling, on-disk state, window titles or window matching by index.
#include "orbit.h"
#include "shared/child.h"
#include <errno.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <unistd.h>
extern char **environ;
typedef struct {
    pid_t pid;
    CGWindowID id;
    CGRect rect;
} Record;
// An app-specific timeout does not apply to the windows returned by AX.
static void configureAX(void) {
    AXUIElementRef system = AXUIElementCreateSystemWide();
    AXUIElementSetMessagingTimeout(system, 0.15);
    CFRelease(system);
}
static int channel = -1;
static uint64_t workerGeneration;
static void (*onFailure)(void);
static void failedChannel(void) {
    if (channel < 0)
        return;
    close(channel);
    channel = -1;
    fprintf(stderr, "Recovery channel failed. Restoring windows and stopping Orbit.\n");
    // A write may have failed mid-scan or during tree compaction.
    dispatch_async(dispatch_get_main_queue(), ^{
      onFailure();
    });
}
bool startRecovery(void (*failed)(void)) {
    char path[PATH_MAX];
    uint32_t len = sizeof path;
    int fds[2];
    if (_NSGetExecutablePath(path, &len) || pipe(fds))
        return false;
    posix_spawn_file_actions_t actions;
    if (fcntl(fds[1], F_SETFL, O_NONBLOCK) || fcntl(fds[1], F_SETFD, FD_CLOEXEC) ||
        posix_spawn_file_actions_init(&actions)) {
        close(fds[0]);
        close(fds[1]);
        return false;
    }
    pid_t child;
    int err = posix_spawn_file_actions_adddup2(&actions, fds[0], STDIN_FILENO) ||
              (fds[0] != STDIN_FILENO && posix_spawn_file_actions_addclose(&actions, fds[0])) ||
              posix_spawn(&child, path, &actions, NULL, (char *[]){path, "--recovery-worker", NULL}, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[0]);
    if (err) {
        close(fds[1]);
        return false;
    }
    signal(SIGPIPE, SIG_IGN);
    channel = fds[1];
    onFailure = failed;
    uint64_t generation = ++workerGeneration;
    observeChild(child, ^{
      if (generation == workerGeneration)
          failedChannel();
    });
    configureAX();
    return true;
}
bool remember(pid_t pid, CGWindowID id, CGRect rect) {
    Record r = {pid, id, rect};
    if (channel < 0)
        return false;
    _Static_assert(sizeof r <= PIPE_BUF, "recovery records must be atomic");
    // A queued user-space retry could lose the original frame on a crash.
    // Fail closed if the worker cannot accept the record immediately.
    ssize_t bytes;
    do {
        bytes = write(channel, &r, sizeof r);
    } while (bytes < 0 && errno == EINTR);
    if (bytes == sizeof r)
        return true;
    failedChannel();
    return false;
}
// A clean handoff retires all records atomically. EOF alone means a crash.
bool stopRecovery(void) {
    if (!remember(0, 0, CGRectZero))
        return false;
    workerGeneration++;
    close(channel);
    channel = -1;
    return true;
}
void discard(pid_t pid, CGWindowID id) {
    if (id)
        remember(pid, id, CGRectZero);
}
// Window IDs are nonzero. Reserve zero for a terminated application's records.
void discardProcess(pid_t pid) { remember(pid, 0, CGRectZero); }
// Resolve each application's window IDs once at EOF. Never reuse a manager
// reference or assume the provider returns windows in registration order.
static void recover(const Record *records, int count) {
    bool handled[WINDOWS] = {0};
    for (int i = 0; i < count; i++) {
        if (handled[i])
            continue;
        pid_t pid = records[i].pid;
        int remaining = 0;
        for (int k = i; k < count; k++)
            if (records[k].pid == pid) {
                handled[k] = true;
                remaining++;
            }
        AXUIElementRef app = AXUIElementCreateApplication(pid);
        CFArrayRef windows = NULL;
        AXError error = AXUIElementCopyAttributeValue(app, kAXWindowsAttribute, (CFTypeRef *)&windows);
        // Give even a single parked window one chance to survive a transient AX timeout.
        if (error == kAXErrorCannotComplete) {
            if (windows) {
                CFRelease(windows);
                windows = NULL;
            }
            error = AXUIElementCopyAttributeValue(app, kAXWindowsAttribute, (CFTypeRef *)&windows);
        }
        CFRelease(app);
        if (error || !windows) {
            if (windows)
                CFRelease(windows);
            continue;
        }
        AXUIElementRef matches[WINDOWS] = {0};
        for (CFIndex j = 0; remaining && j < CFArrayGetCount(windows); j++) {
            AXUIElementRef ax = CFArrayGetValueAtIndex(windows, j);
            CGWindowID id;
            if (_AXUIElementGetWindow(ax, &id))
                continue;
            for (int k = i; k < count; k++)
                if (!matches[k] && records[k].pid == pid && records[k].id == id) {
                    remaining--;
                    matches[k] = ax;
                    break;
                }
        }
        for (int k = i; k < count; k++) {
            if (!matches[k])
                continue;
            AXValueRef p = AXValueCreate(kAXValueCGPointType, &records[k].rect.origin),
                       s = AXValueCreate(kAXValueCGSizeType, &records[k].rect.size);
            AXUIElementSetAttributeValue(matches[k], kAXSizeAttribute, s);
            AXUIElementSetAttributeValue(matches[k], kAXPositionAttribute, p);
            CFRelease(p);
            CFRelease(s);
        }
        CFRelease(windows);
    }
}
int recoveryWorker(void) {
    Record records[WINDOWS], r;
    int count = 0;
    while (fread(&r, sizeof r, 1, stdin) == 1) {
        if (!r.id && !r.pid)
            return 0;
        if (!r.id) {
            for (int j = count - 1; j >= 0; j--)
                if (records[j].pid == r.pid)
                    records[j] = records[--count];
            continue;
        }
        int i = 0;
        while (i < count && (records[i].id != r.id || records[i].pid != r.pid))
            i++;
        if (CGRectIsEmpty(r.rect)) {
            if (i < count)
                records[i] = records[--count];
        } else if (i < WINDOWS) {
            records[i] = r;
            if (i == count)
                count++;
        }
    }
    if (count)
        configureAX();
    recover(records, count);
    return 0;
}
