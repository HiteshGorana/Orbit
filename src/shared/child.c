#include "shared/child.h"
#include <dispatch/dispatch.h>
#include <errno.h>
#include <sys/wait.h>

static void reap(pid_t pid) {
    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
    }
}

void observeChild(pid_t pid, void (^finished)(void)) {
    dispatch_source_t source =
        dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, pid, DISPATCH_PROC_EXIT, dispatch_get_main_queue());
    if (!source) {
        // Keep the worker usable even if the kernel cannot allocate an exit notification.
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
          reap(pid);
          dispatch_async(dispatch_get_main_queue(), finished);
        });
        return;
    }
    dispatch_source_set_event_handler(source, ^{
      dispatch_source_cancel(source);
      dispatch_release(source);
      reap(pid);
      finished();
    });
    dispatch_resume(source);
}
