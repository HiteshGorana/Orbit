// Configurable long-running soak test for Orbit window management, drawing,
// scroll stitching and PNG export. Records footprint, RSS, CPU, wakeups,
// threads, file descriptors and Mach ports across warmup, active and idle phases.
#include "orbit.h"
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <sys/resource.h>
#include <unistd.h>

static bool axFail, axDenied;
static AXError soakWrite(AXUIElementRef ax, CFStringRef key, CFTypeRef value) {
    (void)ax;
    (void)key;
    (void)value;
    if (axDenied)
        return kAXErrorAPIDisabled;
    if (axFail)
        return kAXErrorCannotComplete;
    return kAXErrorSuccess;
}
static AXError soakAction(AXUIElementRef ax, CFStringRef key) {
    (void)ax;
    (void)key;
    return axDenied ? kAXErrorAPIDisabled : kAXErrorSuccess;
}
static AXError soakRead(AXUIElementRef ax, CFStringRef key, CFTypeRef *value) {
    (void)ax;
    if (axDenied)
        return kAXErrorAPIDisabled;
    if (axFail)
        return kAXErrorCannotComplete;
    if (CFEqual(key, CFSTR("AXFrame"))) {
        CGRect r = CGRectMake(0, 0, 500, 400);
        *value = AXValueCreate(kAXValueCGRectType, &r);
        return kAXErrorSuccess;
    }
    if (CFEqual(key, kAXMinimizedAttribute) || CFEqual(key, CFSTR("AXFullScreen"))) {
        *value = CFRetain(kCFBooleanFalse);
        return kAXErrorSuccess;
    }
    return kAXErrorAttributeUnsupported;
}
#define AXUIElementCopyAttributeValue soakRead
#define AXUIElementSetAttributeValue soakWrite
#define AXUIElementPerformAction soakAction
#include "tiling/windows.c"

#include "screenshots/export/image_export.h"
#include "screenshots/scrolling/scroll_stitch.h"

static int soakScreens = 2;
int screens(CGRect *out) {
    if (soakScreens >= 1)
        out[0] = CGRectMake(0, 0, 1440, 900);
    if (soakScreens >= 2)
        out[1] = CGRectMake(1440, 0, 1920, 1080);
    if (soakScreens >= 3)
        out[2] = CGRectMake(-1280, 0, 1280, 800);
    return soakScreens;
}
const char *windowBundle(pid_t pid) {
    (void)pid;
    return NULL;
}
void updateTileOverlay(CGRect bounds, bool preview) {
    (void)bounds;
    (void)preview;
}
void indicator(const char *s) { (void)s; }
void schedule(void) {}
void reload(void) {}
void mode(const char *s) { (void)s; }

typedef struct {
    double elapsedSec;
    uint64_t ops;
    uint64_t footprintBytes;
    uint64_t peakRssBytes;
    double cpuMs;
    uint64_t intrWakeups;
    uint64_t pkgIdleWakeups;
    int threads;
    int fds;
    int machPorts;
} Sample;

static double secPerTick;
static uint64_t startAbs;

static int countFds(void) {
    int bytes = proc_pidinfo(getpid(), PROC_PIDLISTFDS, 0, NULL, 0);
    if (bytes <= 0)
        return -1;
    return bytes / (int)sizeof(struct proc_fdinfo);
}
static int countThreads(void) {
    thread_act_array_t list = NULL;
    mach_msg_type_number_t count = 0;
    if (task_threads(mach_task_self(), &list, &count) != KERN_SUCCESS)
        return -1;
    for (mach_msg_type_number_t i = 0; i < count; i++)
        mach_port_deallocate(mach_task_self(), list[i]);
    vm_deallocate(mach_task_self(), (vm_address_t)list, count * sizeof *list);
    return (int)count;
}
static int countMachPorts(void) {
    mach_port_name_array_t names = NULL;
    mach_port_type_array_t types = NULL;
    mach_msg_type_number_t nCount = 0, tCount = 0;
    if (mach_port_names(mach_task_self(), &names, &nCount, &types, &tCount) != KERN_SUCCESS)
        return -1;
    vm_deallocate(mach_task_self(), (vm_address_t)names, nCount * sizeof *names);
    vm_deallocate(mach_task_self(), (vm_address_t)types, tCount * sizeof *types);
    return (int)nCount;
}
static Sample takeSample(uint64_t ops) {
    Sample s = {
        .elapsedSec = (mach_absolute_time() - startAbs) * secPerTick,
        .ops = ops,
        .threads = countThreads(),
        .fds = countFds(),
        .machPorts = countMachPorts(),
    };
    struct rusage_info_v2 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V2, (rusage_info_t *)&ri)) {
        s.footprintBytes = ri.ri_phys_footprint;
        s.cpuMs = (ri.ri_user_time + ri.ri_system_time) * secPerTick * 1000.0;
        s.intrWakeups = ri.ri_interrupt_wkups;
        s.pkgIdleWakeups = ri.ri_pkg_idle_wkups;
    }
    struct rusage ru;
    if (!getrusage(RUSAGE_SELF, &ru))
        s.peakRssBytes = (uint64_t)ru.ru_maxrss;
    return s;
}

static uint64_t rngState;
static uint32_t nextRand(void) {
    rngState = rngState * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(rngState >> 32);
}

static uint32_t nextWinId = 1;
static void spawnWindow(pid_t pid, int ws) {
    if (n >= 48)
        return;
    AXUIElementRef ax = AXUIElementCreateApplication(pid);
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    wins[n++] = (Window){
        .ax = ax,
        .application = app,
        .pid = pid,
        .ws = ws,
        .desktop = activeDesktop,
        .id = nextWinId++,
        .original = CGRectMake(20, 40, 600, 400),
        .floatingFrame = CGRectMake(20, 40, 600, 400),
    };
}

static void checkTreeNode(Node *node, int depth, int *seen) {
    assert(depth <= WINDOWS);
    if (node->index >= 0) {
        assert(node->index < n);
        assert(wins[node->index].leaf == node);
        (*seen)++;
        return;
    }
    Node *prev = NULL;
    for (Node *c = node->first; c; c = c->next) {
        assert(c->parent == node);
        assert(c->prev == prev);
        prev = c;
        checkTreeNode(c, depth + 1, seen);
    }
    assert(node->last == prev);
}

static void verifyInvariants(void) {
    int totalLeaves = 0;
    for (int d = 0; d < SPACES; d++) {
        if (!desktops[d].id && d > 0)
            continue;
        for (int ws = 0; ws < cfg.n; ws++) {
            if (!desktops[d].workspaces[ws].initialized)
                continue;
            int count = 0;
            checkTreeNode(&desktops[d].workspaces[ws].root, 0, &count);
            totalLeaves += count;
        }
    }
    int attached = 0;
    for (int i = 0; i < n; i++) {
        assert(wins[i].ax && wins[i].application);
        assert(wins[i].ws >= 0 && wins[i].ws < cfg.n);
        assert(wins[i].desktop >= 0 && wins[i].desktop < SPACES);
        if (wins[i].leaf) {
            assert(wins[i].leaf->index == i);
            assert(!wins[i].spare);
            attached++;
        }
    }
    assert(attached == totalLeaves);
}

static void exerciseExportAndScroll(uint32_t seed) {
    // 1. Offscreen bitmap + PNG encode round-trip
    CGContextRef ctx = bitmap(128, 96);
    assert(ctx);
    CGContextSetRGBFillColor(ctx, (seed & 255) / 255.0, 0.4, 0.7, 1.0);
    CGContextFillRect(ctx, CGRectMake(0, 0, 128, 96));
    CGImageRef img = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    assert(img);
    CFDataRef png = encodePNG(img);
    CGImageRelease(img);
    assert(png && CFDataGetLength(png) > 0);
    CFRelease(png);

    // 2. Scroll stitching growth + reversal + cleanup
    ScrollPixels sp = {.width = 64, .height = 64};
    uint32_t frameA[64 * 64], frameB[64 * 64];
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            uint32_t v = ((uint32_t)((y * 17 + x * 7 + (int)(seed & 31)) & 255) << 16) |
                         ((uint32_t)((y * 11 + x * 13) & 255) << 8) | (uint32_t)((y * 5 + x * 19) & 255) | 0xff000000u;
            frameA[y * 64 + x] = v;
        }
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++)
            frameB[y * 64 + x] = y < 48 ? frameA[(y + 16) * 64 + x] : (0xff102030u + (uint32_t)(x * 9 + y * 3));
    assert(extendScroll(&sp, frameA, 64, false, false));
    bool horiz = false, rev = false;
    size_t off = scrollOffset(&sp, frameB, &horiz, &rev);
    if (off != SIZE_MAX && off > 0)
        extendScroll(&sp, frameB, off, horiz, rev);
    CGContextRelease(sp.viewport);
    free(sp.pixels);
}

static void stepWorkload(uint64_t step) {
    uint32_t r = nextRand();
    axFail = (r % 29) == 0;
    axDenied = (r % 53) == 0;

    switch (r % 16) {
    case 0:
    case 1: {
        char cmd[32];
        snprintf(cmd, sizeof cmd, "workspace %u", (r % 4) + 1);
        command(cmd);
        break;
    }
    case 2:
    case 3: {
        const char *burst[] = {"resize smart +12", "resize smart +12", "resize smart -12", "resize smart -12"};
        runResizes(burst, (int)(1 + (r % 4)));
        endResize();
        break;
    }
    case 4: {
        char cmd[48];
        snprintf(cmd, sizeof cmd, "move-node-to-workspace %u", (r % 4) + 1);
        command(cmd);
        break;
    }
    case 5:
        command((r & 1) ? "split opposite" : "swap --wrap-around dfs-next");
        break;
    case 6:
        command((r & 1) ? "layout v_accordion" : "layout h_tiles");
        break;
    case 7:
        command((r & 1) ? "layout floating tiling" : "fullscreen");
        break;
    case 8:
        command((r & 1) ? "undo" : "redo");
        break;
    case 9:
        setTilingPaused(!tilingPaused);
        if (tilingPaused)
            manualTile((ManualAction)(r % ManualCount));
        break;
    case 10:
        spawnWindow(1000 + (pid_t)(r % 12), (int)(r % (uint32_t)cfg.n));
        layout();
        break;
    case 11:
        if (n > 4) {
            drop((int)(r % (uint32_t)n));
            layout();
        }
        break;
    case 12:
        if (n > 8) {
            pid_t p = wins[r % (uint32_t)n].pid;
            forget(p);
            layout();
        }
        break;
    case 13:
        soakScreens = 1 + (int)(r % 3);
        environmentChanged();
        layout();
        break;
    case 14: {
        CFDictionaryRef saved = saveDesktops();
        if (saved)
            CFRelease(saved);
        break;
    }
    case 15:
        if ((step & 7) == 0)
            exerciseExportAndScroll(r);
        else
            command("balance-sizes");
        break;
    }
    axFail = false;
    axDenied = false;
    if ((step & 63) == 0)
        verifyInvariants();
}

static double parseDuration(const char *val) {
    if (!val || !*val || !strcmp(val, "short"))
        return 15.0;
    if (!strcmp(val, "30m"))
        return 1800.0;
    if (!strcmp(val, "2h"))
        return 7200.0;
    if (!strcmp(val, "overnight"))
        return 28800.0;
    double secs = atof(val);
    return secs > 0 ? secs : 15.0;
}

int main(void) {
    mach_timebase_info_data_t tb;
    mach_timebase_info(&tb);
    secPerTick = 1e-9 * tb.numer / tb.denom;
    startAbs = mach_absolute_time();

    const char *durEnv = getenv("ORBIT_SOAK_DURATION");
    const char *seedEnv = getenv("ORBIT_SOAK_SEED");
    const char *outPath = getenv("ORBIT_SOAK_OUT");
    if (!outPath || !*outPath)
        outPath = "build/soak-report.json";

    double targetSec = parseDuration(durEnv);
    uint64_t seed = seedEnv && *seedEnv ? strtoull(seedEnv, NULL, 10) : 418ULL;
    rngState = seed;

    assert(load("tests/fixtures/latency.toml", &cfg));
    desktops[0].id = 1;
    activeDesktop = 0;
    current = 0;
    for (int i = 0; i < 6; i++)
        spawnWindow(1000 + (i % 3), i % 2);
    layout();

    // Warmup phase
    uint64_t ops = 0;
    for (int i = 0; i < 300; i++)
        stepWorkload(ops++);
    verifyInvariants();
    Sample warmup = takeSample(ops);

    // Active + periodic idle phases
    double activeStart = (mach_absolute_time() - startAbs) * secPerTick;
    double nextSampleAt = activeStart + (targetSec >= 60.0 ? 15.0 : 3.0);
    Sample samples[256];
    int sampleCount = 0;
    uint64_t activeOpsStart = ops;

    while (((mach_absolute_time() - startAbs) * secPerTick) - activeStart < targetSec) {
        for (int i = 0; i < 200; i++)
            stepWorkload(ops++);
        // Periodic brief idle window to simulate realistic mixed usage
        usleep(20000);
        double now = (mach_absolute_time() - startAbs) * secPerTick;
        if (now >= nextSampleAt && sampleCount < 256) {
            verifyInvariants();
            samples[sampleCount++] = takeSample(ops);
            nextSampleAt = now + (targetSec >= 60.0 ? 15.0 : 3.0);
        }
    }

    // Return to idle
    setTilingPaused(false);
    while (n > 6)
        drop(n - 1);
    layout();
    verifyInvariants();
    usleep(500000);
    Sample postIdle = takeSample(ops);

    uint64_t deltaOps = ops - activeOpsStart;
    double fpGrowthKiB = ((double)postIdle.footprintBytes - (double)warmup.footprintBytes) / 1024.0;
    double fpPer1kOps = deltaOps ? fpGrowthKiB * 1000.0 / (double)deltaOps : 0.0;
    int fdDelta = postIdle.fds - warmup.fds;
    int portDelta = postIdle.machPorts - warmup.machPorts;
    int threadDelta = postIdle.threads - warmup.threads;

    FILE *f = fopen(outPath, "w");
    if (f) {
        fprintf(f, "{\n");
        fprintf(f, "  \"seed\": %llu,\n", (unsigned long long)seed);
        fprintf(f, "  \"duration_sec\": %.2f,\n", postIdle.elapsedSec);
        fprintf(f, "  \"total_ops\": %llu,\n", (unsigned long long)ops);
        fprintf(f, "  \"active_ops\": %llu,\n", (unsigned long long)deltaOps);
        fprintf(f,
                "  \"warmup\": {\"footprint_kib\": %.1f, \"peak_rss_kib\": %.1f, \"cpu_ms\": %.2f, \"fds\": %d, "
                "\"mach_ports\": %d, \"threads\": %d, \"intr_wkups\": %llu, \"pkg_idle_wkups\": %llu},\n",
                warmup.footprintBytes / 1024.0, warmup.peakRssBytes / 1024.0, warmup.cpuMs, warmup.fds,
                warmup.machPorts, warmup.threads, (unsigned long long)warmup.intrWakeups,
                (unsigned long long)warmup.pkgIdleWakeups);
        fprintf(f,
                "  \"post_idle\": {\"footprint_kib\": %.1f, \"peak_rss_kib\": %.1f, \"cpu_ms\": %.2f, \"fds\": %d, "
                "\"mach_ports\": %d, \"threads\": %d, \"intr_wkups\": %llu, \"pkg_idle_wkups\": %llu},\n",
                postIdle.footprintBytes / 1024.0, postIdle.peakRssBytes / 1024.0, postIdle.cpuMs, postIdle.fds,
                postIdle.machPorts, postIdle.threads, (unsigned long long)postIdle.intrWakeups,
                (unsigned long long)postIdle.pkgIdleWakeups);
        fprintf(f,
                "  \"growth\": {\"footprint_kib\": %.1f, \"footprint_kib_per_1k_ops\": %.4f, \"fds\": %d, "
                "\"mach_ports\": %d, \"threads\": %d},\n",
                fpGrowthKiB, fpPer1kOps, fdDelta, portDelta, threadDelta);
        fprintf(f, "  \"samples\": [\n");
        for (int i = 0; i < sampleCount; i++) {
            Sample *s = &samples[i];
            fprintf(f,
                    "    {\"t\": %.2f, \"ops\": %llu, \"footprint_kib\": %.1f, \"fds\": %d, \"mach_ports\": %d, "
                    "\"threads\": %d}%s\n",
                    s->elapsedSec, (unsigned long long)s->ops, s->footprintBytes / 1024.0, s->fds, s->machPorts,
                    s->threads, i + 1 < sampleCount ? "," : "");
        }
        fprintf(f, "  ]\n}\n");
        fclose(f);
    }

    printf("Soak seed=%llu duration=%.2fs ops=%llu (active=%llu)\n", (unsigned long long)seed, postIdle.elapsedSec,
           (unsigned long long)ops, (unsigned long long)deltaOps);
    printf("Warmup:    footprint=%.1f KiB peak_rss=%.1f KiB fds=%d ports=%d threads=%d cpu=%.1f ms\n",
           warmup.footprintBytes / 1024.0, warmup.peakRssBytes / 1024.0, warmup.fds, warmup.machPorts, warmup.threads,
           warmup.cpuMs);
    printf("Post-idle: footprint=%.1f KiB peak_rss=%.1f KiB fds=%d ports=%d threads=%d cpu=%.1f ms\n",
           postIdle.footprintBytes / 1024.0, postIdle.peakRssBytes / 1024.0, postIdle.fds, postIdle.machPorts,
           postIdle.threads, postIdle.cpuMs);
    printf("Growth:    footprint=%+.1f KiB (%.4f KiB/1k ops) fds=%+d ports=%+d threads=%+d\n", fpGrowthKiB, fpPer1kOps,
           fdDelta, portDelta, threadDelta);

    // Clean up all windows before exit so `leaks --atExit` can verify zero leaks.
    while (n)
        drop(n - 1);

    // Fail on clear resource leaks (FD, Mach port, thread or runaway footprint growth).
    assert(fdDelta <= 2);
    assert(portDelta <= 8);
    assert(threadDelta <= 2);
    assert(fpGrowthKiB < 16384.0);
    return 0;
}
