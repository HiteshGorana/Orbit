// Exercise real worker event loops without capturing a screen or loading user history.
#define beginCapture fixtureOriginalCapture
#define discard discardChanges
#include "screenshots/capture.c"
#undef discard
#undef beginCapture
#include <assert.h>
#include <signal.h>

void beginCapture(void (*finished)(void), id icon) {
    (void)icon;
    assert(styles[Highlight].opacity == 42);
    editor.finished = finished;
    dispatch_async(dispatch_get_main_queue(), ^{
      CFRunLoopPerformBlock(CFRunLoopGetMain(), CFSTR("NSModalPanelRunLoopMode"), ^{
        assert(GET(GET(CLS("NSApplication"), "sharedApplication"), "modalWindow"));
        assert(!kill(getpid(), SIGTERM));
      });
      failure("Simulated capture error");
    });
}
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

int main(int argc, char **argv) {
    assert(argc == 2);
    alarm(8);
    if (!strcmp(argv[1], "--history")) {
        checkLock();
        strlcpy(shotFolder, "/dev/null", sizeof shotFolder);
        CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopDefaultMode, ^{
          assert(gallery.open && captureActive());
          assert(!kill(getpid(), SIGTERM));
        });
    } else {
        assert(!strcmp(argv[1], "--capture"));
        int fds[2];
        assert(!pipe(fds));
        unsigned char buf[256];
        styles[Highlight].opacity = 42;
        size_t length = captureStyles(buf, sizeof buf);
        styles[Highlight].opacity = 0;
        assert(length && write(fds[1], buf, length) == (ssize_t)length);
        close(fds[1]);
        assert(dup2(fds[0], STDIN_FILENO) == STDIN_FILENO);
        close(fds[0]);
        assert(!pipe(fds));
        close(fds[0]);
        assert(dup2(fds[1], STDOUT_FILENO) == STDOUT_FILENO);
        close(fds[1]);
    }
    return managerMain(argc, argv);
}
