// Exercise real worker event loops without capturing a screen or loading user history.
#define discard discardChanges
#include "screenshots/capture.c"
#undef discard
#include <assert.h>
#include <signal.h>

static void failedCapture(void (*finished)(void), id icon) {
    (void)icon;
    editor.finished = finished;
    dispatch_async(dispatch_get_main_queue(), ^{
      CFRunLoopPerformBlock(CFRunLoopGetMain(), CFSTR("NSModalPanelRunLoopMode"), ^{
        assert(GET(GET(CLS("NSApplication"), "sharedApplication"), "modalWindow"));
        assert(!kill(getpid(), SIGTERM));
      });
      failure("Simulated capture error");
    });
}
#define beginCapture failedCapture
#define main managerMain
#include "main.c"
#undef main

static void checkLock(void) {
    char file[] = "/tmp/orbit-lock.XXXXXX";
    int tmp = mkstemp(file);
    assert(tmp >= 0);
    close(tmp);
    int fd = acquireManagerLock(file);
    assert(fd >= 0 && fcntl(fd, F_GETFD) == FD_CLOEXEC);
    assert(acquireManagerLock(file) < 0);
    close(fd);
    fd = acquireManagerLock(file);
    assert(fd >= 0);
    close(fd);
    assert(!unlink(file));
}

static void checkStylePipe(void) {
    int fds[2];
    assert(!pipe(fds));
    const unsigned char styles[] = {0, 255, 42, 0};
    unsigned char received[sizeof savedStyles];
    sendStyles(fds[1], styles, sizeof styles);
    close(fds[1]);
    assert(readStyles(fds[0], received, sizeof received) == (ssize_t)sizeof styles);
    assert(!memcmp(received, styles, sizeof styles));
    assert(readStyles(fds[0], received, sizeof received) == 0);
    close(fds[0]);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    alarm(8);
    if (!strcmp(argv[1], "--history")) {
        checkLock();
        checkStylePipe();
        strlcpy(shotFolder, "/dev/null", sizeof shotFolder);
        CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopDefaultMode, ^{
          assert(gallery.open && captureActive());
          assert(!kill(getpid(), SIGTERM));
        });
    } else {
        assert(!strcmp(argv[1], "--capture"));
        int fds[2];
        assert(!pipe(fds));
        close(fds[0]);
        assert(dup2(fds[1], STDOUT_FILENO) == STDOUT_FILENO);
        close(fds[1]);
    }
    return managerMain(argc, argv);
}
