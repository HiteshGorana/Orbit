// Real-world screenshot, scrolling capture, and Screenshot History memory/resource audit.
// Uses controlled synthetic 2x Retina fixtures, isolated temp storage, and a private pasteboard.
// Never touches the running Orbit instance, user windows, clipboard, or configuration.
#include "screenshots/capture.c"
#include <assert.h>
#include <libproc.h>
#include <mach/mach.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

typedef struct {
    double phys_mib;
    double rss_mib;
    double peak_phys_mib;
    double peak_rss_mib;
    double cpu_ms;
    uint64_t wakeups;
    int threads;
    int fds;
    int mach_ports;
} ProcStats;

static double nowMs(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static bool samplePid(pid_t pid, ProcStats *out) {
    memset(out, 0, sizeof *out);
    struct rusage_info_v4 ru;
    if (proc_pid_rusage(pid, RUSAGE_INFO_V4, (rusage_info_t *)&ru) != 0)
        return false;
    out->phys_mib = ru.ri_phys_footprint / (1024.0 * 1024.0);
    out->rss_mib = ru.ri_resident_size / (1024.0 * 1024.0);
    out->peak_phys_mib = ru.ri_lifetime_max_phys_footprint / (1024.0 * 1024.0);
    out->cpu_ms = (ru.ri_user_time + ru.ri_system_time) / 1e6;
    out->wakeups = ru.ri_pkg_idle_wkups + ru.ri_interrupt_wkups;

    struct proc_taskinfo ti;
    if (proc_pidinfo(pid, PROC_PIDTASKINFO, 0, &ti, sizeof ti) == (int)sizeof ti)
        out->threads = ti.pti_threadnum;

    int fdBytes = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, NULL, 0);
    if (fdBytes > 0)
        out->fds = fdBytes / (int)sizeof(struct proc_fdinfo);

    if (pid == getpid()) {
        struct rusage r;
        if (getrusage(RUSAGE_SELF, &r) == 0)
            out->peak_rss_mib = r.ru_maxrss / (1024.0 * 1024.0);
        mach_port_name_array_t names = NULL;
        mach_msg_type_number_t ncount = 0, tcount = 0;
        mach_port_type_array_t types = NULL;
        if (mach_port_names(mach_task_self(), &names, &ncount, &types, &tcount) == KERN_SUCCESS) {
            out->mach_ports = (int)ncount;
            vm_deallocate(mach_task_self(), (vm_address_t)names, ncount * sizeof *names);
            vm_deallocate(mach_task_self(), (vm_address_t)types, tcount * sizeof *types);
        }
    }
    return true;
}

static void pumpRunLoop(double seconds) {
    id date = ONE(id, CLS("NSDate"), "dateWithTimeIntervalSinceNow:", double, seconds);
    ONE(void, GET(CLS("NSRunLoop"), "mainRunLoop"), "runUntilDate:", id, date);
}

static void drainShotQueue(void) {
    dispatch_sync(shotQueue(), ^{
                  });
    pumpRunLoop(0.02);
}

static CGImageRef makeRetinaFixture(size_t w, size_t h, int seed) {
    CGContextRef ctx = bitmap(w, h);
    assert(ctx);
    unsigned char *px = CGBitmapContextGetData(ctx);
    size_t stride = CGBitmapContextGetBytesPerRow(ctx);
    for (size_t y = 0; y < h; y++) {
        uint32_t *row = (uint32_t *)(px + y * stride);
        uint32_t band = (uint32_t)(((y / 32 + (size_t)seed * 7) * 53) & 255);
        for (size_t x = 0; x < w; x++) {
            uint32_t r = (band + (uint32_t)((x * 3) & 127)) & 255;
            uint32_t g = ((uint32_t)(y & 255) ^ (uint32_t)(seed * 31)) & 255;
            uint32_t b = ((uint32_t)((x / 16 + y / 16) * 29)) & 255;
            row[x] = 0xff000000u | (b << 16) | (g << 8) | r;
        }
    }
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return img;
}

static void printStats(const char *label, const ProcStats *s) {
    printf("  %-28s phys=%6.2f MiB  rss=%6.2f MiB  peak_phys=%6.2f MiB  cpu=%7.1f ms  thr=%2d  fds=%3d  ports=%3d\n",
           label, s->phys_mib, s->rss_mib, s->peak_phys_mib, s->cpu_ms, s->threads, s->fds, s->mach_ports);
}

static int finishedCalls;
static void auditFinished(void) { finishedCalls++; }

static void openSyntheticSession(CGImageRef img, CGRect bounds, id board) {
    Surface *s = calloc(1, sizeof *s);
    assert(s);
    s->frame = bounds;
    s->bounds = bounds;
    s->scale = CGImageGetWidth(img) / bounds.size.width;
    editor.screens = s;
    editor.count = 1;
    editor.active = s;
    editor.finished = auditFinished;
    prepareEditor();
    startSelection();
    received(++generation, 0, img);
    assert(s->window && s->view && GET(s->window, "contentView") == s->view);
    assert(MSG(BOOL, s->window, "isVisible"));
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    pumpRunLoop(0.02);
}

static void auditNormalScreenshot(id board, const char *tmpDir, bool doLongWait) {
    printf("\n=== 1. Normal Screenshot Usage (2880x1800 Retina 2x) ===\n");
    strlcpy(shotFolder, tmpDir, sizeof shotFolder);

    ProcStats base, afterOpen, afterAnnotate, afterCopy, afterClose, after1s, after5s, after30s;
    samplePid(getpid(), &base);
    printStats("baseline", &base);

    CGRect bounds = CGRectMake(0, 0, 1440, 900);
    CGImageRef screenImg = makeRetinaFixture(2880, 1800, 1);

    openSyntheticSession(screenImg, bounds, board);
    samplePid(getpid(), &afterOpen);
    printStats("overlay open", &afterOpen);

    // Select region
    pressAt(editor.active, CGPointMake(120, 120), false);
    drag(CGPointMake(1120, 760), false);
    finishDrag(false);

    // Draw (Pencil)
    perform(Pencil);
    pressAt(editor.active, CGPointMake(200, 200), false);
    drag(CGPointMake(500, 400), false);
    finishDrag(false);

    // Highlight
    perform(Highlight);
    pressAt(editor.active, CGPointMake(220, 450), false);
    drag(CGPointMake(620, 480), false);
    finishDrag(false);

    // Text
    perform(Text);
    pressAt(editor.active, CGPointMake(300, 550), false);
    if (editor.draft) {
        insertDraft(CFSTR("Audit annotation text"));
        finishText();
    }

    // Pixelate (Mosaic)
    perform(Pixelate);
    pressAt(editor.active, CGPointMake(700, 250), false);
    drag(CGPointMake(980, 450), false);
    finishDrag(false);

    // Crop + Undo/Redo
    perform(Crop);
    pressAt(editor.active, CGPointMake(1120, 760), false);
    drag(CGPointMake(1060, 720), false);
    finishDrag(false);
    perform(Undo);
    perform(Redo);
    perform(Undo);
    MSG(void, editor.active->view, "display");
    pumpRunLoop(0.02);

    samplePid(getpid(), &afterAnnotate);
    printStats("annotated + crop + undo/redo", &afterAnnotate);

    // Copy to private pasteboard + isolated history
    assert(copyImage(board));
    samplePid(getpid(), &afterCopy);
    printStats("after copy (PNG + board)", &afterCopy);

    // Dismiss
    double t0 = nowMs();
    cancelCapture();
    CGImageRelease(screenImg);
    pumpRunLoop(0.02);
    double closeMs = nowMs() - t0;
    samplePid(getpid(), &afterClose);
    printStats("immediately after close", &afterClose);
    printf("  dismissal time: %.2f ms\n", closeMs);

    pumpRunLoop(1.0);
    samplePid(getpid(), &after1s);
    printStats("+1s after close", &after1s);

    pumpRunLoop(4.0);
    samplePid(getpid(), &after5s);
    printStats("+5s after close", &after5s);

    if (doLongWait) {
        pumpRunLoop(25.0);
        samplePid(getpid(), &after30s);
        printStats("+30s after close", &after30s);
    }

    // 100x repeated capture + annotate + copy/cancel + dismiss
    printf("\n=== 1b. Repeated Capture & Dismissal (100 cycles) ===\n");
    ProcStats repBefore, repPeak = {0}, repAfter;
    samplePid(getpid(), &repBefore);
    double repStart = nowMs();
    for (int i = 0; i < 100; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        CGImageRef img = makeRetinaFixture(2880, 1800, i + 10);
        openSyntheticSession(img, bounds, board);
        pressAt(editor.active, CGPointMake(100, 100), false);
        drag(CGPointMake(900, 600), false);
        finishDrag(false);
        perform(Pencil);
        pressAt(editor.active, CGPointMake(150, 150), false);
        drag(CGPointMake(400, 350), false);
        finishDrag(false);
        if (i % 2 == 0)
            assert(copyImage(board));
        if (i == 0 || i == 49 || i == 99) {
            ProcStats cur;
            samplePid(getpid(), &cur);
            if (cur.phys_mib > repPeak.phys_mib)
                repPeak = cur;
        }
        cancelCapture();
        CGImageRelease(img);
        MSG(void, pool, "drain");
        if (i % 10 == 9)
            pumpRunLoop(0.01);
    }
    pumpRunLoop(0.1);
    double repElapsed = nowMs() - repStart;
    samplePid(getpid(), &repAfter);
    printStats("before 100 cycles", &repBefore);
    printStats("peak during 100 cycles", &repPeak);
    printStats("after 100 cycles", &repAfter);
    printf("  100 cycles elapsed=%.1f ms  delta_phys=%+.2f MiB (%.3f MiB/cycle)  delta_fds=%+d  delta_ports=%+d\n",
           repElapsed, repAfter.phys_mib - repBefore.phys_mib, (repAfter.phys_mib - repBefore.phys_mib) / 100.0,
           repAfter.fds - repBefore.fds, repAfter.mach_ports - repBefore.mach_ports);
}

static void fillScrollFrame(CGContextRef vp, size_t w, size_t h, size_t yOffset) {
    uint32_t *px = CGBitmapContextGetData(vp);
    for (size_t y = 0; y < h; y++) {
        size_t gy = y + yOffset;
        uint32_t *row = px + y * w;
        for (size_t x = 0; x < w; x++) {
            uint32_t v = (uint32_t)((gy * 2654435761u) ^ (x * 40503u));
            uint32_t r = (v >> 16) & 255;
            uint32_t g = (v >> 8) & 255;
            uint32_t b = v & 255;
            row[x] = 0xff000000u | (b << 16) | (g << 8) | r;
        }
    }
}

static void auditScrollLength(id board, size_t width, size_t targetHeight, const char *label) {
    ProcStats before, afterStitch, afterExport, afterClose;
    samplePid(getpid(), &before);
    double t0 = nowMs();

    size_t vpH = targetHeight < 800 ? targetHeight : 800;
    ScrollPixels sp = {.width = width, .height = vpH};
    assert(prepareScroll(&sp));

    size_t pos = 0;
    fillScrollFrame(sp.viewport, width, vpH, pos);
    assert(matchScrollFrame(&sp));

    size_t step = vpH / 2;
    while (sp.length < targetHeight) {
        size_t rem = targetHeight - sp.length;
        size_t delta = rem < step ? rem : step;
        pos += delta;
        fillScrollFrame(sp.viewport, width, vpH, pos);
        assert(matchScrollFrame(&sp));
    }
    samplePid(getpid(), &afterStitch);

    CGImageRef image = takeScrollImage(&sp);
    assert(image && !sp.pixels && !sp.capacity);
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    assert(w == width && h == targetHeight);
    CFDataRef png = encodePNG(image);
    CGImageRelease(image);
    assert(png);
    assert(putPNG(board, png));
    size_t pngBytes = (size_t)CFDataGetLength(png);
    samplePid(getpid(), &afterExport);

    // Cleanup
    CFRelease(png);
    CGContextRelease(sp.viewport);
    free(sp.pixels);
    MSG(long, board, "clearContents");
    pumpRunLoop(0.05);
    samplePid(getpid(), &afterClose);
    double elapsed = nowMs() - t0;

    printf("  %-18s %zux%zu (%.2f MP)  png=%.2f MiB  stitch_phys=%6.2f  export_phys=%6.2f  after=%6.2f MiB "
           "(delta=%+.2f)  %.0f ms\n",
           label, w, h, (w * h) / 1e6, pngBytes / (1024.0 * 1024.0), afterStitch.phys_mib, afterExport.phys_mib,
           afterClose.phys_mib, afterClose.phys_mib - before.phys_mib, elapsed);
}

static void auditScrolling(id board) {
    printf("\n=== 2. Scrolling Capture (Stitching + PNG Export + Copy + Dismiss) ===\n");
    auditScrollLength(board, 1200, 1000, "1,000 px");
    auditScrollLength(board, 1200, 5000, "5,000 px");
    auditScrollLength(board, 1200, 10000, "10,000 px");
    auditScrollLength(board, 1200, 25000, "25,000 px");
    auditScrollLength(board, 640, 50000, "50,000 px (32MP)");
    auditScrollLength(board, 488, 65535, "Max 65535 (32MP)");
}

static void populateHistory(const char *dir, int count) {
    strlcpy(shotFolder, dir, sizeof shotFolder);
    for (int i = 0; i < ShotLimit; i++)
        deleteShot(i);
    for (int i = 0; i < count; i++) {
        CGImageRef img = makeRetinaFixture(2880, 1800, 100 + i);
        CFDataRef png = encodePNG(img);
        CGImageRelease(img);
        assert(png);
        storeShot(png);
        CFRelease(png);
    }
}

static void auditHistory(id board, const char *tmpDir) {
    printf("\n=== 3. Screenshot History ===\n");
    strlcpy(shotFolder, tmpDir, sizeof shotFolder);

    int counts[] = {1, 5, 10};
    for (int c = 0; c < 3; c++) {
        populateHistory(tmpDir, counts[c]);
        ProcStats before, loaded, afterClose;
        samplePid(getpid(), &before);
        beginHistory(auditFinished);
        MSG(void, editor.board, "release");
        editor.board = GET(board, "retain");
        drainShotQueue();
        pumpRunLoop(0.05);
        samplePid(getpid(), &loaded);
        cancelCapture();
        pumpRunLoop(0.05);
        samplePid(getpid(), &afterClose);
        printf("  History %2d shots: before=%6.2f  loaded=%6.2f  after_close=%6.2f MiB (delta=%+.2f)  fds=%d->%d  "
               "ports=%d->%d\n",
               counts[c], before.phys_mib, loaded.phys_mib, afterClose.phys_mib, afterClose.phys_mib - before.phys_mib,
               before.fds, afterClose.fds, before.mach_ports, afterClose.mach_ports);
    }

    // With 10 shots: peek preview, rapid preview switching, compositions (Stack, Side, Grid), close while loading
    populateHistory(tmpDir, 10);
    ProcStats before, afterPeek, afterCompose, afterClose;
    samplePid(getpid(), &before);

    beginHistory(auditFinished);
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    drainShotQueue();

    // Rapid Space preview switching across all 10 shots
    for (int i = 0; i < 10; i++) {
        beginPeek(i);
        drainShotQueue();
        dismissPeek();
    }
    samplePid(getpid(), &afterPeek);
    printStats("after 10x peek previews", &afterPeek);

    // Select all and compose Vertical, Horizontal, Grid
    historyAction(SelectAllShots);
    int layouts[] = {StackShots, SideShots, GridShots};
    const char *lnames[] = {"Vertical (Stack)", "Horizontal (Side)", "Grid"};
    for (int l = 0; l < 3; l++) {
        historyAction(layouts[l]);
        Montage m = montage();
        assert(m.count == 10);
        ProcStats cBefore, cAfter;
        samplePid(getpid(), &cBefore);
        CFDataRef png = combinedPNG(m, generation);
        assert(png);
        size_t sz = (size_t)CFDataGetLength(png);
        samplePid(getpid(), &cAfter);
        CFRelease(png);
        printf("  Compose %-18s %dx%d  png=%.2f MiB  phys=%6.2f -> %6.2f MiB\n", lnames[l], (int)m.size.width,
               (int)m.size.height, sz / (1024.0 * 1024.0), cBefore.phys_mib, cAfter.phys_mib);
    }
    samplePid(getpid(), &afterCompose);
    cancelCapture();
    pumpRunLoop(0.05);
    samplePid(getpid(), &afterClose);
    printStats("after compose + close", &afterClose);

    // Repeated open & dismissal (20 cycles) + close while background loading
    ProcStats repB, repA;
    samplePid(getpid(), &repB);
    for (int i = 0; i < 20; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        beginHistory(auditFinished);
        MSG(void, editor.board, "release");
        editor.board = GET(board, "retain");
        if (i % 2 == 0)
            drainShotQueue(); // Full load
        // Odd cycles: close immediately while background thumbnail loading is active
        cancelCapture();
        MSG(void, pool, "drain");
    }
    drainShotQueue();
    pumpRunLoop(0.1);
    samplePid(getpid(), &repA);
    printf("  History 20x open/close (incl. mid-load cancel): before=%6.2f  after=%6.2f MiB (delta=%+.2f)  fds=%+d  "
           "ports=%+d\n",
           repB.phys_mib, repA.phys_mib, repA.phys_mib - repB.phys_mib, repA.fds - repB.fds,
           repA.mach_ports - repB.mach_ports);
}

static void auditWorkerProcess(const char *workerBin, const char *arg, const char *label) {
    pid_t pid = 0;
    char *argv[] = {(char *)workerBin, (char *)arg, NULL};
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    double t0 = nowMs();
    int rc = posix_spawn(&pid, workerBin, &actions, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    assert(rc == 0 && pid > 0);
    ProcStats peak = {0}, cur = {0};
    int status = 0;
    while (waitpid(pid, &status, WNOHANG) == 0) {
        if (samplePid(pid, &cur) && cur.phys_mib > peak.phys_mib)
            peak = cur;
        usleep(5000);
    }
    double lifeMs = nowMs() - t0;
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    printf("  %-22s pid=%d  exited=%d  lifetime=%.1f ms  peak_phys=%.2f MiB  rss=%.2f MiB  thr=%d  fds=%d\n", label,
           pid, WEXITSTATUS(status), lifeMs, peak.phys_mib, peak.rss_mib, peak.threads, peak.fds);
}

int main(void) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    id app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);

    id board = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    assert(board);

    char tmpDir[] = "/tmp/orbit-shot-audit.XXXXXX";
    assert(mkdtemp(tmpDir));

    bool longWait = getenv("ORBIT_AUDIT_SHORT") == NULL;

    auditNormalScreenshot(board, tmpDir, longWait);
    auditScrolling(board);
    auditHistory(board, tmpDir);

    printf("\n=== 4. Disposable Worker Process Lifecycle ===\n");
    if (access("build/worker-test", X_OK) == 0) {
        auditWorkerProcess("build/worker-test", "--history", "worker --history");
        auditWorkerProcess("build/worker-test", "--capture", "worker --capture");
    } else {
        printf("  (build/worker-test not found; run make capture-test first)\n");
    }

    // Cleanup temp directory
    for (int i = 0; i < ShotLimit; i++) {
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%d.png", tmpDir, i);
        unlink(p);
    }
    rmdir(tmpDir);
    MSG(void, board, "releaseGlobally");
    MSG(void, pool, "drain");
    return 0;
}
