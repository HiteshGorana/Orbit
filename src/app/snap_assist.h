#pragma once

enum {
    SnapAssistMaxCandidates = 64,
    SnapAssistMaxThumbs = 16,
    SnapAssistMaxThumbW = 480,
    SnapAssistMaxThumbH = 320,
};

typedef struct {
    CGWindowID wid;
    pid_t pid;
    CGRect bounds;
    char title[128];
    char appName[64];
    id icon;
    CGImageRef thumb;
    bool thumbRequested;
    bool minimized;
} SnapAssistCandidate;

static struct {
    OrbitPanel chrome;
    id target, gridView, titleLabel, logoView, headerPipe, headerSep;
    id localMonitor, globalMonitor;
    SnapAssistRegions regions;
    int regionIdx;
    CGRect display;
    CGWindowID placed[SnapAssistMaxRegions + 1];
    int placedCount;
    SnapAssistCandidate candidates[SnapAssistMaxCandidates];
    int count, selected, hovered, scrollRow;
    bool previewMode;
    bool scLoaded, scFailed;
    uint64_t gen, captureGen;
    int activeThumbs;
    id titleAttrs, titleSelAttrs, footAttrs, keyAttrs;
} assist = {.selected = -1, .hovered = -1};

// Optional test hooks (NULL in production).
static bool (*assistCaptureAllowedHook)(void);
static bool (*assistPlaceWindowHook)(CGWindowID wid, pid_t pid, CGRect target, CGRect display);
static int (*assistDiscoverHook)(SnapAssistCandidate *out, int cap, const CGWindowID *placed, int placedCount,
                                 CGRect *existing, int *existingCount, int maxExisting, CGRect display);

static bool assistCapturePermitted(void) {
    if (assistCaptureAllowedHook)
        return assistCaptureAllowedHook();
    if (__builtin_available(macOS 14.0, *))
        return CGPreflightScreenCaptureAccess();
    return false;
}

static bool assistIsDark(id view) {
    id appearance = view ? GET(view, "effectiveAppearance") : NULL;
    id name = appearance ? GET(appearance, "name") : NULL;
    return name && ONE(BOOL, name, "containsString:", id, STR("Dark"));
}

static void assistReleaseCandidateMedia(void) {
    for (int i = 0; i < assist.count; i++) {
        if (assist.candidates[i].thumb) {
            CGImageRelease(assist.candidates[i].thumb);
            assist.candidates[i].thumb = NULL;
        }
        if (assist.candidates[i].icon) {
            MSG(void, assist.candidates[i].icon, "release");
            assist.candidates[i].icon = NULL;
        }
        assist.candidates[i].thumbRequested = false;
    }
    assist.count = 0;
    assist.activeThumbs = 0;
}

static void closeSnapAssist(void) {
    assist.gen++;
    bool hadSurface = assist.chrome.panel || assist.activeThumbs > 0;
    assistReleaseCandidateMedia();
    if (assist.localMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, assist.localMonitor);
        assist.localMonitor = NULL;
    }
    if (assist.globalMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, assist.globalMonitor);
        assist.globalMonitor = NULL;
    }
    if (assist.chrome.panel) {
        ONE(void, assist.chrome.panel, "orderOut:", id, NULL);
        MSG(void, assist.chrome.panel, "autorelease");
        assist.chrome.panel = NULL;
        assist.chrome.fxView = NULL;
        assist.chrome.closeBtn = NULL;
    }
    if (assist.target) {
        MSG(void, assist.target, "autorelease");
        assist.target = NULL;
    }
    if (assist.titleAttrs) {
        MSG(void, assist.titleAttrs, "release");
        assist.titleAttrs = NULL;
    }
    if (assist.titleSelAttrs) {
        MSG(void, assist.titleSelAttrs, "release");
        assist.titleSelAttrs = NULL;
    }
    if (assist.footAttrs) {
        MSG(void, assist.footAttrs, "release");
        assist.footAttrs = NULL;
    }
    if (assist.keyAttrs) {
        MSG(void, assist.keyAttrs, "release");
        assist.keyAttrs = NULL;
    }
    assist.gridView = NULL;
    assist.titleLabel = NULL;
    assist.logoView = NULL;
    assist.headerPipe = NULL;
    assist.headerSep = NULL;
    assist.regions.count = 0;
    assist.regionIdx = 0;
    assist.placedCount = 0;
    assist.selected = -1;
    assist.hovered = -1;
    assist.scrollRow = 0;
    assist.previewMode = false;
    if (hadSurface)
        scheduleTrimMemory();
}

static bool assistIsPlaced(CGWindowID wid) {
    for (int i = 0; i < assist.placedCount; i++)
        if (assist.placed[i] == wid)
            return true;
    return false;
}

static bool assistIsStashed(CGWindowID wid) {
    for (int i = 0; i < stash.count; i++)
        if (stash.windows[i].wid == wid)
            return true;
    return false;
}

static bool assistIsFullscreenBounds(CGRect bounds, const CGRect *fullDisplays, int count) {
    for (int i = 0; i < count; i++) {
        CGRect d = fullDisplays[i];
        if (fabs(bounds.size.width - d.size.width) <= 2. && fabs(bounds.size.height - d.size.height) <= 2. &&
            fabs(bounds.origin.x - d.origin.x) <= 2. && fabs(bounds.origin.y - d.origin.y) <= 2.)
            return true;
    }
    return false;
}

static int discoverAssistCandidates(SnapAssistCandidate *out, int cap, CGRect *existing, int *existingCount,
                                    int maxExisting, CGRect display) {
    if (existingCount)
        *existingCount = 0;
    if (assistDiscoverHook)
        return assistDiscoverHook(out, cap, assist.placed, assist.placedCount, existing, existingCount, maxExisting,
                                  display);

    // Query all normal windows so minimized windows are discoverable alongside on-screen windows.
    CFArrayRef info =
        CGWindowListCopyWindowInfo(kCGWindowListOptionAll | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!info)
        return 0;

    CGRect visibleDisplays[SPACES];
    int dispCount = screens(visibleDisplays);
    CGRect fullDisplays[SPACES];
    CGDirectDisplayID activeIDs[SPACES];
    uint32_t activeCount = 0;
    if (CGGetActiveDisplayList(SPACES, activeIDs, &activeCount) != kCGErrorSuccess)
        activeCount = 0;
    for (uint32_t i = 0; i < activeCount; i++)
        fullDisplays[i] = CGDisplayBounds(activeIDs[i]);

    // Cache NSRunningApplication lookups by PID for this single scan.
    struct {
        pid_t pid;
        bool eligible;
        id app;
    } pidCache[64];
    int pidCacheCount = 0;

    // Collect off-screen PIDs to check only truly minimized windows via AX (excluding other Spaces).
    struct {
        pid_t pid;
        id app;
    } offscreenPids[64];
    int offscreenPidCount = 0;

    pid_t selfPid = getpid();
    int found = 0;
    CFIndex total = CFArrayGetCount(info);
    for (CFIndex i = 0; i < total && found < cap; i++) {
        CFDictionaryRef win = CFArrayGetValueAtIndex(info, i);
        CFNumberRef layerRef = CFDictionaryGetValue(win, kCGWindowLayer);
        int layer = 0;
        if (!layerRef || !CFNumberGetValue(layerRef, kCFNumberIntType, &layer) || layer != 0)
            continue;
        CFNumberRef alphaRef = CFDictionaryGetValue(win, kCGWindowAlpha);
        double alpha = 1.;
        if (alphaRef && CFNumberGetValue(alphaRef, kCFNumberDoubleType, &alpha) && alpha <= 0.01)
            continue;
        CFNumberRef pidRef = CFDictionaryGetValue(win, kCGWindowOwnerPID);
        CFNumberRef widRef = CFDictionaryGetValue(win, kCGWindowNumber);
        pid_t pid = 0;
        CGWindowID wid = 0;
        if (!pidRef || !widRef || !CFNumberGetValue(pidRef, kCFNumberIntType, &pid) ||
            !CFNumberGetValue(widRef, kCFNumberSInt32Type, &wid) || pid == selfPid || !wid)
            continue;
        CGRect bounds = CGRectZero;
        CFDictionaryRef boundsDict = CFDictionaryGetValue(win, kCGWindowBounds);
        if (!boundsDict || !CGRectMakeWithDictionaryRepresentation(boundsDict, &bounds))
            continue;
        if (bounds.size.width < 120. || bounds.size.height < 80.)
            continue;
        if (assistIsStashed(wid))
            continue;
        if (assistIsFullscreenBounds(bounds, fullDisplays, (int)activeCount))
            continue;

        bool eligible = false;
        id running = NULL;
        int cached = -1;
        for (int c = 0; c < pidCacheCount; c++) {
            if (pidCache[c].pid == pid) {
                cached = c;
                break;
            }
        }
        if (cached >= 0) {
            eligible = pidCache[cached].eligible;
            running = pidCache[cached].app;
        } else {
            running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
            eligible = running && MSG(long, running, "activationPolicy") == 0 && !MSG(BOOL, running, "isHidden") &&
                       !MSG(BOOL, running, "isTerminated");
            if (pidCacheCount < 64) {
                pidCache[pidCacheCount].pid = pid;
                pidCache[pidCacheCount].eligible = eligible;
                pidCache[pidCacheCount].app = running;
                pidCacheCount++;
            }
        }
        if (!eligible)
            continue;

        CFBooleanRef onscreenRef = CFDictionaryGetValue(win, kCGWindowIsOnscreen);
        bool onscreen = onscreenRef && CFBooleanGetValue(onscreenRef);
        if (!onscreen) {
            if (!assistIsPlaced(wid) && offscreenPidCount < 64) {
                bool seen = false;
                for (int o = 0; o < offscreenPidCount; o++)
                    if (offscreenPids[o].pid == pid) {
                        seen = true;
                        break;
                    }
                if (!seen) {
                    offscreenPids[offscreenPidCount].pid = pid;
                    offscreenPids[offscreenPidCount].app = running;
                    offscreenPidCount++;
                }
            }
            continue;
        }

        int disp = displayForFrame(bounds, visibleDisplays, dispCount);
        if (disp < 0)
            continue;

        if (existing && existingCount && *existingCount < maxExisting && !assistIsPlaced(wid)) {
            CGRect inter = CGRectIntersection(bounds, display);
            if (!CGRectIsNull(inter) &&
                inter.size.width * inter.size.height >= bounds.size.width * bounds.size.height * 0.5)
                existing[(*existingCount)++] = bounds;
        }
        if (assistIsPlaced(wid))
            continue;

        SnapAssistCandidate *cand = &out[found++];
        memset(cand, 0, sizeof *cand);
        cand->wid = wid;
        cand->pid = pid;
        cand->bounds = bounds;

        id localized = GET(running, "localizedName");
        const char *appStr = localized ? MSG(const char *, localized, "UTF8String") : NULL;
        if (!appStr || !*appStr) {
            CFStringRef owner = CFDictionaryGetValue(win, kCGWindowOwnerName);
            if (owner)
                CFStringGetCString(owner, cand->appName, sizeof cand->appName, kCFStringEncodingUTF8);
        } else {
            strlcpy(cand->appName, appStr, sizeof cand->appName);
        }

        CFStringRef wname = CFDictionaryGetValue(win, kCGWindowName);
        if (wname && CFStringGetLength(wname) > 0)
            CFStringGetCString(wname, cand->title, sizeof cand->title, kCFStringEncodingUTF8);
        if (!cand->title[0])
            strlcpy(cand->title, cand->appName, sizeof cand->title);

        id icon = GET(running, "icon");
        if (icon)
            cand->icon = MSG(id, icon, "retain");
    }
    CFRelease(info);

    // Append truly minimized windows (verified via AX so windows on other Spaces stay excluded).
    for (int o = 0; o < offscreenPidCount && found < cap; o++) {
        pid_t pid = offscreenPids[o].pid;
        id running = offscreenPids[o].app;
        AXUIElementRef appRef = AXUIElementCreateApplication(pid);
        if (!appRef)
            continue;
        CFTypeRef axWins = NULL;
        if (!AXUIElementCopyAttributeValue(appRef, kAXWindowsAttribute, &axWins) && axWins) {
            CFIndex cnt = CFArrayGetCount(axWins);
            for (CFIndex j = 0; j < cnt && found < cap; j++) {
                AXUIElementRef w = (AXUIElementRef)CFArrayGetValueAtIndex(axWins, j);
                CGRect actual = CGRectZero;
                CGWindowID wid = 0;
                CFStringRef wtitle = NULL;
                bool minimized = false;
                if (!snapshotFrame(w, &actual, &wid, &wtitle, &minimized) || !minimized || !wid ||
                    assistIsPlaced(wid) || assistIsStashed(wid)) {
                    if (wtitle)
                        CFRelease(wtitle);
                    continue;
                }
                bool dup = false;
                for (int k = 0; k < found; k++)
                    if (out[k].wid == wid) {
                        dup = true;
                        break;
                    }
                if (dup) {
                    if (wtitle)
                        CFRelease(wtitle);
                    continue;
                }
                SnapAssistCandidate *cand = &out[found++];
                memset(cand, 0, sizeof *cand);
                cand->wid = wid;
                cand->pid = pid;
                cand->bounds = CGRectIsEmpty(actual) ? CGRectMake(0, 0, 960, 600) : actual;
                cand->minimized = true;
                id localized = GET(running, "localizedName");
                const char *appStr = localized ? MSG(const char *, localized, "UTF8String") : NULL;
                if (appStr && *appStr)
                    strlcpy(cand->appName, appStr, sizeof cand->appName);
                if (wtitle && CFStringGetLength(wtitle) > 0)
                    CFStringGetCString(wtitle, cand->title, sizeof cand->title, kCFStringEncodingUTF8);
                if (wtitle)
                    CFRelease(wtitle);
                if (!cand->title[0])
                    strlcpy(cand->title, cand->appName, sizeof cand->title);
                id icon = GET(running, "icon");
                if (icon)
                    cand->icon = MSG(id, icon, "retain");
            }
            CFRelease(axWins);
        }
        CFRelease(appRef);
    }
    return found;
}

static bool assistEnsureSCKit(void) {
    if (assist.scFailed)
        return false;
    if (assist.scLoaded)
        return true;
    if (__builtin_available(macOS 14.0, *)) {
        id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id,
                        STR("/System/Library/Frameworks/ScreenCaptureKit.framework"));
        if (!bundle || !MSG(BOOL, bundle, "load") || !CLS("SCScreenshotManager") || !CLS("SCShareableContent")) {
            assist.scFailed = true;
            return false;
        }
        assist.scLoaded = true;
        return true;
    }
    assist.scFailed = true;
    return false;
}

typedef struct {
    id content;
    CGWindowID *ids;
    CGSize *sizes;
    int count, next;
    uint64_t token;
} AssistCaptureBatch;

static void assistRequestVisibleThumbnails(void);

static void assistFinishBatch(AssistCaptureBatch *batch) {
    if (batch->content)
        MSG(void, batch->content, "release");
    free(batch->ids);
    free(batch->sizes);
    if (assist.captureGen == batch->token)
        assist.captureGen = 0;
    free(batch);
    scheduleTrimMemory();
}

static void assistCaptureNext(AssistCaptureBatch *batch) {
    if (batch->token != assist.gen || !assist.chrome.panel || quitting || sessionLocked || !batch->content) {
        assistFinishBatch(batch);
        return;
    }
    id scWindows = GET(batch->content, "windows");
    unsigned long scCount = scWindows ? MSG(unsigned long, scWindows, "count") : 0;
    while (batch->next < batch->count) {
        int k = batch->next++;
        CGWindowID wid = batch->ids[k];
        CGSize sz = batch->sizes[k];
        id match = NULL;
        for (unsigned long j = 0; j < scCount; j++) {
            id w = ONE(id, scWindows, "objectAtIndex:", unsigned long, j);
            if (MSG(unsigned int, w, "windowID") == (unsigned int)wid) {
                match = w;
                break;
            }
        }
        if (!match)
            continue;
        id filter = ONE(id, GET(CLS("SCContentFilter"), "alloc"), "initWithDesktopIndependentWindow:", id, match);
        if (!filter)
            continue;
        id scCfg = GET(CLS("SCStreamConfiguration"), "new");
        ONE(void, scCfg, "setWidth:", size_t, (size_t)llround(sz.width));
        ONE(void, scCfg, "setHeight:", size_t, (size_t)llround(sz.height));
        ONE(void, scCfg, "setShowsCursor:", BOOL, NO);
        if (ONE(BOOL, scCfg, "respondsToSelector:", SEL, sel_registerName("setIgnoreShadowsSingleWindow:")))
            ONE(void, scCfg, "setIgnoreShadowsSingleWindow:", BOOL, YES);
        // Serialize captures one at a time so ScreenCaptureKit never allocates 16 parallel capture buffers.
        ((void (*)(id, SEL, id, id, void (^)(CGImageRef, id)))objc_msgSend)(
            (id)CLS("SCScreenshotManager"), sel_registerName("captureImageWithFilter:configuration:completionHandler:"),
            filter, scCfg, ^(CGImageRef image, id capErr) {
              (void)capErr;
              if (image)
                  CGImageRetain(image);
              dispatch_async(dispatch_get_main_queue(), ^{
                if (image) {
                    bool stored = false;
                    if (batch->token == assist.gen && assist.chrome.panel && !quitting && !sessionLocked) {
                        for (int c = 0; c < assist.count; c++) {
                            if (assist.candidates[c].wid == wid) {
                                if (assist.candidates[c].thumb)
                                    CGImageRelease(assist.candidates[c].thumb);
                                else
                                    assist.activeThumbs++;
                                assist.candidates[c].thumb = image;
                                ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
                                stored = true;
                                break;
                            }
                        }
                    }
                    if (!stored)
                        CGImageRelease(image);
                }
                assistCaptureNext(batch);
              });
            });
        MSG(void, scCfg, "release");
        MSG(void, filter, "release");
        return;
    }
    assistFinishBatch(batch);
    if (assist.chrome.panel && !quitting && !sessionLocked)
        assistRequestVisibleThumbnails();
}

static void assistRequestVisibleThumbnails(void) {
    if (!assist.chrome.panel || !assist.count || !assistCapturePermitted() || !assistEnsureSCKit())
        return;
    if (assist.captureGen == assist.gen)
        return;

    CGRect bounds = rect(assist.gridView, "bounds");
    SnapAssistGrid grid = snapAssistGridLayout(bounds, assist.count);
    int start = assist.scrollRow * grid.cols;
    int end = start + grid.visibleRows * grid.cols;
    if (end > assist.count)
        end = assist.count;

    // Keep thumbnail memory strictly bounded by evicting off-screen thumbnails.
    if (assist.activeThumbs >= SnapAssistMaxThumbs) {
        for (int i = 0; i < assist.count; i++) {
            if ((i < start || i >= end) && assist.candidates[i].thumb) {
                CGImageRelease(assist.candidates[i].thumb);
                assist.candidates[i].thumb = NULL;
                assist.candidates[i].thumbRequested = false;
                assist.activeThumbs--;
            }
        }
    }

    CGWindowID needed[SnapAssistMaxThumbs];
    CGSize targetSizes[SnapAssistMaxThumbs];
    int needCount = 0;
    double scale = fmax(1., MSG(double, assist.chrome.panel, "backingScaleFactor"));
    for (int i = start; i < end && needCount < SnapAssistMaxThumbs; i++) {
        if (assist.candidates[i].thumb || assist.candidates[i].thumbRequested)
            continue;
        assist.candidates[i].thumbRequested = true;
        needed[needCount] = assist.candidates[i].wid;
        CGSize src = assist.candidates[i].bounds.size;
        double maxW = fmin((double)SnapAssistMaxThumbW, grid.cellW * scale);
        double maxH = fmin((double)SnapAssistMaxThumbH, grid.thumbH * scale);
        double ratio = fmin(maxW / fmax(1., src.width), maxH / fmax(1., src.height));
        targetSizes[needCount] = CGSizeMake(fmax(64., round(src.width * ratio)), fmax(48., round(src.height * ratio)));
        needCount++;
    }
    if (!needCount)
        return;

    uint64_t token = assist.gen;
    AssistCaptureBatch *batch = calloc(1, sizeof *batch);
    CGWindowID *idsCopy = malloc((size_t)needCount * sizeof *idsCopy);
    CGSize *sizesCopy = malloc((size_t)needCount * sizeof *sizesCopy);
    if (!batch || !idsCopy || !sizesCopy) {
        free(batch);
        free(idsCopy);
        free(sizesCopy);
        return;
    }
    memcpy(idsCopy, needed, (size_t)needCount * sizeof *idsCopy);
    memcpy(sizesCopy, targetSizes, (size_t)needCount * sizeof *sizesCopy);
    *batch = (AssistCaptureBatch){.ids = idsCopy, .sizes = sizesCopy, .count = needCount, .token = token};
    assist.captureGen = token;

    if (__builtin_available(macOS 14.0, *)) {
        ((void (*)(id, SEL, BOOL, BOOL, void (^)(id, id)))objc_msgSend)(
            (id)CLS("SCShareableContent"),
            sel_registerName("getShareableContentExcludingDesktopWindows:onScreenWindowsOnly:completionHandler:"), YES,
            NO, ^(id content, id error) {
              (void)error;
              if (content)
                  MSG(void, content, "retain");
              dispatch_async(dispatch_get_main_queue(), ^{
                batch->content = content;
                assistCaptureNext(batch);
              });
            });
    } else {
        assistFinishBatch(batch);
    }
}

static void assistEnsureAttrs(void) {
    if (assist.titleAttrs)
        MSG(void, assist.titleAttrs, "release");
    if (assist.titleSelAttrs)
        MSG(void, assist.titleSelAttrs, "release");
    if (assist.footAttrs)
        MSG(void, assist.footAttrs, "release");
    if (assist.keyAttrs)
        MSG(void, assist.keyAttrs, "release");
    assist.titleAttrs = clipAttrsRetained(12.5, 0.05, uiInkColor(.86), false);
    assist.titleSelAttrs = clipAttrsRetained(12.5, 0.20, uiInkColor(.98), false);
    assist.footAttrs = clipAttrsRetained(11.5, 0.0, uiInkColor(.72), false);
    assist.keyAttrs = clipAttrsRetained(11., 0.15, uiInkColor(.82), false);
}

static void refreshSnapAssistAppearance(void) {
    if (!assist.chrome.panel)
        return;
    id appearance = GET(assist.chrome.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(assist.chrome.fxView, "layer"), "setBorderColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(.10), "CGColor"));
      if (assist.headerPipe)
          ONE(void, GET(assist.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(.14), "CGColor"));
      if (assist.headerSep)
          ONE(void, GET(assist.headerSep, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(.07), "CGColor"));
      ONE(void, assist.titleLabel, "setTextColor:", id, uiInkColor(.92));
      ONE(void, assist.chrome.closeBtn, "setContentTintColor:", id, uiInkColor(.60));
      assistEnsureAttrs();
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
    ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
}

static double drawAssistKeycap(const char *key, double x, double cy, bool dark, bool contrast) {
    CGSize sz = ONE(CGSize, STR(key), "sizeWithAttributes:", id, assist.keyAttrs);
    double pw = ceil(sz.width) + 12.;
    double ph = 20.;
    CGRect pill = CGRectMake(round(x), round(cy - ph * 0.5), pw, ph);
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pill, 5., 5.);
    MSG(void, uiInkColor(dark ? .08 : .06), "setFill");
    MSG(void, path, "fill");
    ONE(void, path, "setLineWidth:", double, contrast ? 1. : 0.75);
    MSG(void, uiInkColor(contrast ? .32 : .18), "setStroke");
    MSG(void, path, "stroke");
    clipDrawText(key, CGRectMake(pill.origin.x + 6., round(cy - sz.height * 0.5), sz.width + 2., sz.height + 1.),
                 assist.keyAttrs, false);
    return pw;
}

static void drawAssistFooter(CGRect bounds, bool dark, bool contrast) {
    double footerH = 38.;
    double cy = round(footerH * 0.5);
    orbitPanelFill(CGRectMake(0, footerH, bounds.size.width, 1.), uiInkColor(.07), 0.);

    const char *selText = "↩  Select";
    CGSize selSz = ONE(CGSize, STR(selText), "sizeWithAttributes:", id, assist.footAttrs);
    clipDrawText(selText, CGRectMake(20., round(cy - selSz.height * 0.5), selSz.width + 2., selSz.height + 1.),
                 assist.footAttrs, false);

    const char *midLabel = assist.previewMode ? "Back" : "Preview";
    CGSize spKeySz = ONE(CGSize, STR("Space"), "sizeWithAttributes:", id, assist.keyAttrs);
    CGSize midSz = ONE(CGSize, STR(midLabel), "sizeWithAttributes:", id, assist.footAttrs);
    double spPillW = ceil(spKeySz.width) + 12.;
    double midTotalW = spPillW + 7. + midSz.width;
    double midX = round((bounds.size.width - midTotalW) * 0.5);
    if (midX > 20. + selSz.width + 14.) {
        drawAssistKeycap("Space", midX, cy, dark, contrast);
        clipDrawText(
            midLabel,
            CGRectMake(midX + spPillW + 7., round(cy - midSz.height * 0.5), midSz.width + 2., midSz.height + 1.),
            assist.footAttrs, false);
    }

    CGSize escKeySz = ONE(CGSize, STR("Esc"), "sizeWithAttributes:", id, assist.keyAttrs);
    CGSize skipSz = ONE(CGSize, STR("Skip"), "sizeWithAttributes:", id, assist.footAttrs);
    double escPillW = ceil(escKeySz.width) + 12.;
    double rightTotalW = escPillW + 7. + skipSz.width;
    double rightX = round(bounds.size.width - 20. - rightTotalW);
    if (rightX > 20. + selSz.width + 14.) {
        drawAssistKeycap("Esc", rightX, cy, dark, contrast);
        clipDrawText(
            "Skip",
            CGRectMake(rightX + escPillW + 7., round(cy - skipSz.height * 0.5), skipSz.width + 2., skipSz.height + 1.),
            assist.footAttrs, false);
    }
}

static void drawAssistCard(const SnapAssistCandidate *cand, CGRect thumbBox, CGRect labelRow, bool selected,
                           bool hovered, bool dark, bool contrast, double radius) {
    id slotPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), thumbBox, radius,
        radius);
    MSG(void, uiInkColor(dark ? .05 : .04), "setFill");
    MSG(void, slotPath, "fill");

    if (cand->thumb) {
        CGSize src = CGSizeMake((double)CGImageGetWidth(cand->thumb), (double)CGImageGetHeight(cand->thumb));
        CGRect imgRect = snapAssistAspectFit(CGRectInset(thumbBox, 2., 2.), src);
        double imgRadius = fmax(4., radius - 2.);
        id clipPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), imgRect, imgRadius,
            imgRadius);
        MSG(void, CLS("NSGraphicsContext"), "saveGraphicsState");
        MSG(void, clipPath, "addClip");
        CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
        CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
        CGContextDrawImage(ctx, imgRect, cand->thumb);
        MSG(void, CLS("NSGraphicsContext"), "restoreGraphicsState");
    } else if (cand->icon) {
        double side = fmin(56., fmin(thumbBox.size.width, thumbBox.size.height) * 0.44);
        CGRect iconRect = CGRectMake(round(CGRectGetMidX(thumbBox) - side * 0.5),
                                     round(CGRectGetMidY(thumbBox) - side * 0.5), side, side);
        ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
            cand->icon, sel_registerName("drawInRect:fromRect:operation:fraction:"), iconRect, CGRectZero, 2UL, 0.94);
    }

    if (selected) {
        id accent = GET(CLS("NSColor"), "controlAccentColor");
        id glow = ONE(id, accent, "colorWithAlphaComponent:", double, contrast ? .18 : .10);
        id outer = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"),
            CGRectInset(thumbBox, -1.5, -1.5), radius + 1.5, radius + 1.5);
        ONE(void, outer, "setLineWidth:", double, 2.5);
        MSG(void, glow, "setStroke");
        MSG(void, outer, "stroke");

        ONE(void, slotPath, "setLineWidth:", double, contrast ? 2.5 : 2.0);
        MSG(void, accent, "setStroke");
        MSG(void, slotPath, "stroke");
    } else {
        id stroke = hovered ? uiInkColor(contrast ? .42 : .24) : uiInkColor(contrast ? .22 : .10);
        ONE(void, slotPath, "setLineWidth:", double, hovered ? 1.25 : 0.75);
        MSG(void, stroke, "setStroke");
        MSG(void, slotPath, "stroke");
    }

    if (!CGRectIsEmpty(labelRow)) {
        const char *label = cand->title[0] ? cand->title : cand->appName;
        id attrs = selected ? assist.titleSelAttrs : assist.titleAttrs;
        CGSize tsz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, attrs);
        double iconSide = cand->icon ? 16. : 0.;
        double iconGap = cand->icon ? 6. : 0.;
        double maxTextW = fmax(1., labelRow.size.width - iconSide - iconGap - 4.);
        double drawTextW = fmin(ceil(tsz.width) + 2., maxTextW);
        double groupW = iconSide + iconGap + drawTextW;
        double startX = round(labelRow.origin.x + (labelRow.size.width - groupW) * 0.5);
        if (cand->icon) {
            CGRect ir = CGRectMake(startX, round(labelRow.origin.y + (labelRow.size.height - iconSide) * 0.5), iconSide,
                                   iconSide);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                cand->icon, sel_registerName("drawInRect:fromRect:operation:fraction:"), ir, CGRectZero, 2UL, 1.);
        }
        double ty = round(labelRow.origin.y + (labelRow.size.height - tsz.height) * 0.5);
        CGRect tr = CGRectMake(startX + iconSide + iconGap, ty, drawTextW, tsz.height + 1.);
        clipDrawText(label, tr, attrs, false);
    }
}

static void snapAssistDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    if (!assist.count)
        return;
    if (!assist.titleAttrs)
        assistEnsureAttrs();
    CGRect bounds = rect(self, "bounds");
    bool dark = assistIsDark(self);
    bool contrast = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
    SnapAssistGrid grid = snapAssistGridLayout(bounds, assist.count);

    drawAssistFooter(bounds, dark, contrast);

    if (assist.previewMode && assist.selected >= 0 && assist.selected < assist.count) {
        const SnapAssistCandidate *cand = &assist.candidates[assist.selected];
        CGRect box = grid.content;
        CGRect thumbBox =
            CGRectMake(box.origin.x, box.origin.y + 30., box.size.width, fmax(60., box.size.height - 30.));
        CGRect labelRow = CGRectMake(box.origin.x, box.origin.y, box.size.width, 24.);
        drawAssistCard(cand, thumbBox, labelRow, true, false, dark, contrast, 10.);
        return;
    }

    int start = assist.scrollRow * grid.cols;
    int end = start + grid.visibleRows * grid.cols;
    if (end > assist.count)
        end = assist.count;
    for (int i = start; i < end; i++) {
        CGRect card = snapAssistCardRect(grid, i, assist.scrollRow);
        if (CGRectIsEmpty(card))
            continue;
        CGRect thumbBox = CGRectMake(card.origin.x, card.origin.y + grid.labelH, card.size.width, grid.thumbH);
        CGRect labelRow = CGRectMake(card.origin.x, card.origin.y, card.size.width, grid.labelH - 4.);
        drawAssistCard(&assist.candidates[i], thumbBox, labelRow, i == assist.selected, i == assist.hovered, dark,
                       contrast, 10.);
    }

    if (grid.totalRows > grid.visibleRows) {
        double trackH = grid.gridOrigin.size.height;
        double thumbH = fmax(24., trackH * ((double)grid.visibleRows / (double)grid.totalRows));
        double maxScroll = (double)(grid.totalRows - grid.visibleRows);
        double frac = maxScroll > 0 ? (double)assist.scrollRow / maxScroll : 0.;
        double ty = CGRectGetMaxY(grid.gridOrigin) - thumbH - frac * (trackH - thumbH);
        CGRect pill = CGRectMake(bounds.size.width - 8., round(ty), 4., round(thumbH));
        orbitPanelFill(pill, uiInkColor(.26), 2.);
    }
}

static int assistHitIndex(CGPoint pt) {
    if (!assist.count || !assist.gridView)
        return -1;
    CGRect bounds = rect(assist.gridView, "bounds");
    SnapAssistGrid grid = snapAssistGridLayout(bounds, assist.count);
    if (assist.previewMode)
        return CGRectContainsPoint(grid.content, pt) ? assist.selected : -1;
    int start = assist.scrollRow * grid.cols;
    int end = start + grid.visibleRows * grid.cols;
    if (end > assist.count)
        end = assist.count;
    for (int i = start; i < end; i++) {
        CGRect card = snapAssistCardRect(grid, i, assist.scrollRow);
        if (CGRectContainsPoint(card, pt))
            return i;
    }
    return -1;
}

static bool assistEnsureSelectionVisible(void) {
    if (!assist.gridView || assist.selected < 0)
        return false;
    SnapAssistGrid grid = snapAssistGridLayout(rect(assist.gridView, "bounds"), assist.count);
    if (grid.cols <= 0)
        return false;
    int row = assist.selected / grid.cols;
    int prev = assist.scrollRow;
    if (row < assist.scrollRow)
        assist.scrollRow = row;
    else if (row >= assist.scrollRow + grid.visibleRows)
        assist.scrollRow = row - grid.visibleRows + 1;
    int maxRow = grid.totalRows - grid.visibleRows;
    if (maxRow < 0)
        maxRow = 0;
    if (assist.scrollRow > maxRow)
        assist.scrollRow = maxRow;
    if (assist.scrollRow < 0)
        assist.scrollRow = 0;
    return assist.scrollRow != prev;
}

static bool assistPlaceWindow(CGWindowID wid, pid_t pid, bool minimized, CGRect target, CGRect display) {
    if (assistPlaceWindowHook)
        return assistPlaceWindowHook(wid, pid, target, display);
    AXUIElementRef appRef = AXUIElementCreateApplication(pid);
    if (!appRef)
        return false;
    CFTypeRef list = NULL;
    bool placed = false;
    if (!AXUIElementCopyAttributeValue(appRef, kAXWindowsAttribute, &list) && list) {
        CFIndex count = CFArrayGetCount(list);
        for (CFIndex i = 0; i < count; i++) {
            AXUIElementRef win = (AXUIElementRef)CFArrayGetValueAtIndex(list, i);
            CGWindowID found = 0;
            if (!_AXUIElementGetWindow(win, &found) && found == wid) {
                if (minimized)
                    AXUIElementSetAttributeValue(win, kAXMinimizedAttribute, kCFBooleanFalse);
                id running =
                    ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
                if (running)
                    ONE(BOOL, running, "activateWithOptions:", unsigned long, 1UL << 1);
                placed = snapWindowToRect(win, target, display);
                if (placed) {
                    AXUIElementPerformAction(win, kAXRaiseAction);
                    if (minimized) {
                        // Re-apply once after the Dock unminimize animation settles.
                        AXUIElementRef retained = (AXUIElementRef)CFRetain(win);
                        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 160 * NSEC_PER_MSEC), dispatch_get_main_queue(),
                                       ^{
                                         if (!quitting && !sessionLocked) {
                                             snapWindowToRect(retained, target, display);
                                             AXUIElementPerformAction(retained, kAXRaiseAction);
                                         }
                                         CFRelease(retained);
                                       });
                    }
                }
                break;
            }
        }
        CFRelease(list);
    }
    CFRelease(appRef);
    return placed;
}

static void showAssistForCurrentRegion(void);

static bool commitSnapAssistSelection(int index) {
    if (index < 0 || index >= assist.count || assist.regionIdx >= assist.regions.count)
        return false;
    CGWindowID wid = assist.candidates[index].wid;
    pid_t pid = assist.candidates[index].pid;
    bool minimized = assist.candidates[index].minimized;
    CGRect target = assist.regions.rects[assist.regionIdx];
    CGRect display = assist.display;

    bool placed = assistPlaceWindow(wid, pid, minimized, target, display);
    if (!placed) {
        // Window disappeared or is unsupported; remove it and keep suggesting if others remain.
        if (assist.candidates[index].thumb) {
            CGImageRelease(assist.candidates[index].thumb);
            assist.activeThumbs--;
        }
        if (assist.candidates[index].icon)
            MSG(void, assist.candidates[index].icon, "release");
        memmove(&assist.candidates[index], &assist.candidates[index + 1],
                (size_t)(assist.count - index - 1) * sizeof assist.candidates[0]);
        assist.count--;
        if (!assist.count) {
            closeSnapAssist();
            return false;
        }
        if (assist.selected >= assist.count)
            assist.selected = assist.count - 1;
        assist.previewMode = false;
        ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
        return false;
    }

    if (assist.placedCount < SnapAssistMaxRegions + 1)
        assist.placed[assist.placedCount++] = wid;
    assist.regionIdx++;
    assist.previewMode = false;
    if (assist.regionIdx >= assist.regions.count) {
        closeSnapAssist();
        return true;
    }

    // Advance to the next remaining region in the layout.
    assist.gen++;
    assistReleaseCandidateMedia();
    assist.count = discoverAssistCandidates(assist.candidates, SnapAssistMaxCandidates, NULL, NULL, 0, display);
    if (!assist.count) {
        closeSnapAssist();
        return true;
    }
    showAssistForCurrentRegion();
    return true;
}

static void snapAssistCloseClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    closeSnapAssist();
}

static int assistDigitKey(unsigned code) {
    switch (code) {
    case kVK_ANSI_1:
    case kVK_ANSI_Keypad1:
        return 0;
    case kVK_ANSI_2:
    case kVK_ANSI_Keypad2:
        return 1;
    case kVK_ANSI_3:
    case kVK_ANSI_Keypad3:
        return 2;
    case kVK_ANSI_4:
    case kVK_ANSI_Keypad4:
        return 3;
    case kVK_ANSI_5:
    case kVK_ANSI_Keypad5:
        return 4;
    case kVK_ANSI_6:
    case kVK_ANSI_Keypad6:
        return 5;
    case kVK_ANSI_7:
    case kVK_ANSI_Keypad7:
        return 6;
    case kVK_ANSI_8:
    case kVK_ANSI_Keypad8:
        return 7;
    case kVK_ANSI_9:
    case kVK_ANSI_Keypad9:
        return 8;
    default:
        return -1;
    }
}

static bool snapAssistKey(unsigned code, unsigned long flags) {
    if (!assist.chrome.panel || !assist.count)
        return false;
    if (code == kVK_Escape) {
        if (assist.previewMode) {
            assist.previewMode = false;
            refreshSnapAssistAppearance();
            return true;
        }
        closeSnapAssist();
        return true;
    }
    if (code == kVK_Space) {
        assist.previewMode = !assist.previewMode;
        refreshSnapAssistAppearance();
        return true;
    }
    if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        commitSnapAssistSelection(assist.selected);
        return true;
    }
    int digit = assistDigitKey(code);
    if (digit >= 0 && !(flags & ((1UL << 20) | (1UL << 18) | (1UL << 19)))) {
        if (digit < assist.count)
            commitSnapAssistSelection(digit);
        return true;
    }
    SnapAssistGrid grid = snapAssistGridLayout(rect(assist.gridView, "bounds"), assist.count);
    int next = assist.selected;
    if (code == kVK_Tab) {
        bool rev = (flags & (1UL << 17)) != 0;
        next = snapAssistMoveSelection(assist.selected, assist.count, grid.cols, rev ? -1 : 1, 0);
    } else if (code == kVK_LeftArrow) {
        next = snapAssistMoveSelection(assist.selected, assist.count, grid.cols, -1, 0);
    } else if (code == kVK_RightArrow) {
        next = snapAssistMoveSelection(assist.selected, assist.count, grid.cols, 1, 0);
    } else if (code == kVK_UpArrow) {
        next = snapAssistMoveSelection(assist.selected, assist.count, grid.cols, 0, -1);
    } else if (code == kVK_DownArrow) {
        next = snapAssistMoveSelection(assist.selected, assist.count, grid.cols, 0, 1);
    } else {
        return false;
    }
    if (next != assist.selected) {
        assist.selected = next;
        if (assistEnsureSelectionVisible())
            assistRequestVisibleThumbnails();
        ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
    }
    return true;
}

static void showAssistForCurrentRegion(void) {
    if (assist.regionIdx >= assist.regions.count || !assist.count) {
        closeSnapAssist();
        return;
    }
    CGRect region = assist.regions.rects[assist.regionIdx];
    CGRect box = stashFlip(region);
    double w = box.size.width, h = box.size.height;

    if (!assist.chrome.panel) {
        Class actCls = CLS("OrbitSnapAssistActions");
        if (!actCls) {
            actCls = objc_allocateClassPair(CLS("NSObject"), "OrbitSnapAssistActions", 0);
            class_addMethod(actCls, sel_registerName("snapAssistClose:"), (IMP)snapAssistCloseClick, "v@:@");
            objc_registerClassPair(actCls);
        }
        Class viewCls = CLS("OrbitSnapAssistView");
        if (!viewCls) {
            viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitSnapAssistView", 0);
            class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)snapAssistDraw,
                            "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
            objc_registerClassPair(viewCls);
        }
        assist.target = GET(actCls, "new");
        assist.chrome = makeOrbitSurface(CGRectMake(0, 0, w, h));
        ONE(void, assist.chrome.panel, "setAccessibilityLabel:", id, STR("Snap Assist"));
        id fx = assist.chrome.fxView;

        assist.gridView = ONE(id, GET((id)viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, w, h));
        ONE(void, fx, "addSubview:", id, assist.gridView);
        MSG(void, assist.gridView, "release");

        assist.logoView = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImageAtSize(18.));
        ONE(void, assist.logoView, "setImageScaling:", long, 3);
        ONE(void, assist.logoView, "setFrame:", CGRect, CGRectMake(18, h - 32, 18, 18));
        ONE(void, fx, "addSubview:", id, assist.logoView);

        assist.headerPipe =
            ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(46, h - 32, 1, 18));
        ONE(void, assist.headerPipe, "setWantsLayer:", BOOL, YES);
        ONE(void, fx, "addSubview:", id, assist.headerPipe);
        MSG(void, assist.headerPipe, "release");

        assist.titleLabel = panelLabel(fx, STR("Choose a window"), CGRectMake(58, h - 33, fmax(40., w - 102), 20),
                                       uiInkColor(.92), 14.5);
        ONE(void, assist.titleLabel, "setFont:", id,
            ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"),
                                                            sel_registerName("systemFontOfSize:weight:"), 14.5, .15));

        id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
            (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
            clipSymbol("xmark", "Close", 12., .25), assist.target, sel_registerName("snapAssistClose:"));
        ONE(void, closeBtn, "setBordered:", BOOL, NO);
        ONE(void, closeBtn, "setFrame:", CGRect, CGRectMake(w - 36, h - 35, 24, 24));
        ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
        ONE(void, fx, "addSubview:", id, closeBtn);
        assist.chrome.closeBtn = closeBtn;

        assist.headerSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, h - 46, w, 1));
        ONE(void, assist.headerSep, "setWantsLayer:", BOOL, YES);
        ONE(void, fx, "addSubview:", id, assist.headerSep);
        MSG(void, assist.headerSep, "release");

        assist.localMonitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"),
            (1ULL << 10) | (1ULL << 5) | (1ULL << 1) | (1ULL << 22), ^id(id ev) {
              if (!assist.chrome.panel || GET(ev, "window") != assist.chrome.panel)
                  return ev;
              unsigned long type = MSG(unsigned long, ev, "type");
              if (type == 10) // NSKeyDown
                  return snapAssistKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags"))
                             ? NULL
                             : ev;
              if (type == 5) { // NSMouseMoved
                  CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
                      assist.gridView, sel_registerName("convertPoint:fromView:"), MSG(CGPoint, ev, "locationInWindow"),
                      NULL);
                  int hit = assistHitIndex(pt);
                  if (hit != assist.hovered) {
                      assist.hovered = hit;
                      ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
                  }
                  return ev;
              }
              if (type == 1) { // NSLeftMouseDown
                  CGPoint winPt = MSG(CGPoint, ev, "locationInWindow");
                  if (CGRectContainsPoint(rect(assist.chrome.closeBtn, "frame"), winPt))
                      return ev;
                  CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
                      assist.gridView, sel_registerName("convertPoint:fromView:"), winPt, NULL);
                  int hit = assistHitIndex(pt);
                  if (hit >= 0) {
                      commitSnapAssistSelection(hit);
                      return NULL;
                  }
                  return ev;
              }
              if (type == 22 && !assist.previewMode) { // NSScrollWheel
                  double dy = MSG(double, ev, "scrollingDeltaY");
                  if (fabs(dy) >= 2.) {
                      SnapAssistGrid g = snapAssistGridLayout(rect(assist.gridView, "bounds"), assist.count);
                      int maxRow = g.totalRows - g.visibleRows;
                      if (maxRow > 0) {
                          int nextRow = assist.scrollRow + (dy < 0 ? 1 : -1);
                          if (nextRow < 0)
                              nextRow = 0;
                          if (nextRow > maxRow)
                              nextRow = maxRow;
                          if (nextRow != assist.scrollRow) {
                              assist.scrollRow = nextRow;
                              assistRequestVisibleThumbnails();
                              ONE(void, assist.gridView, "setNeedsDisplay:", BOOL, YES);
                          }
                      }
                  }
                  return NULL;
              }
              return ev;
            });

        assist.globalMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
            (1ULL << 1) | (1ULL << 3), ^(id ev) {
              (void)ev;
              closeSnapAssist();
            });
    } else {
        ONE(void, assist.chrome.fxView, "setFrame:", CGRect, CGRectMake(0, 0, w, h));
        ONE(void, assist.gridView, "setFrame:", CGRect, CGRectMake(0, 0, w, h));
        ONE(void, assist.logoView, "setFrame:", CGRect, CGRectMake(18, h - 32, 18, 18));
        ONE(void, assist.headerPipe, "setFrame:", CGRect, CGRectMake(46, h - 32, 1, 18));
        ONE(void, assist.titleLabel, "setFrame:", CGRect, CGRectMake(58, h - 33, fmax(40., w - 102), 20));
        ONE(void, assist.chrome.closeBtn, "setFrame:", CGRect, CGRectMake(w - 36, h - 35, 24, 24));
        ONE(void, assist.headerSep, "setFrame:", CGRect, CGRectMake(0, h - 46, w, 1));
    }

    assist.selected = 0;
    assist.hovered = -1;
    assist.scrollRow = 0;
    assist.previewMode = false;
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(assist.chrome.panel, sel_registerName("setFrame:display:"), box,
                                                    YES);
    refreshSnapAssistAppearance();
    uiReveal(assist.chrome.fxView, .12);
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, assist.chrome.panel, "makeKeyAndOrderFront:", id, NULL);
    assistRequestVisibleThumbnails();
}

static void openSnapAssistNow(SnapEvent event) {
    if (!snappingEnabled || !snapAreas.assist || sessionLocked || quitting || captureRunning())
        return;
    closeSnapAssist();

    assist.placed[0] = event.wid;
    assist.placedCount = 1;
    assist.display = event.display;

    CGRect existing[SnapAssistMaxCandidates];
    int existingCount = 0;
    assist.count = discoverAssistCandidates(assist.candidates, SnapAssistMaxCandidates, existing, &existingCount,
                                            SnapAssistMaxCandidates, event.display);
    if (!assist.count) {
        assist.placedCount = 0;
        return;
    }

    SnapAssistGaps gaps = {cfg.left, cfg.right, cfg.top, cfg.bottom, cfg.x, cfg.y};
    assist.regions = snapAssistRegions(event.action, event.target, event.display, gaps, existing, existingCount);
    if (!assist.regions.count) {
        assistReleaseCandidateMedia();
        assist.placedCount = 0;
        return;
    }

    // Filter out candidates already occupying sibling regions of this layout.
    SnapAssistRegions all = snapAssistRegions(event.action, event.target, event.display, gaps, NULL, 0);
    int kept = 0;
    for (int i = 0; i < assist.count; i++) {
        bool occupiedSibling = false;
        if (!assist.candidates[i].minimized) {
            for (int r = 0; r < all.count; r++) {
                if (snapAssistWindowOccupies(assist.candidates[i].bounds, all.rects[r])) {
                    occupiedSibling = true;
                    break;
                }
            }
        }
        if (occupiedSibling) {
            if (assist.placedCount < SnapAssistMaxRegions + 1)
                assist.placed[assist.placedCount++] = assist.candidates[i].wid;
            if (assist.candidates[i].icon)
                MSG(void, assist.candidates[i].icon, "release");
            continue;
        }
        if (kept != i)
            assist.candidates[kept] = assist.candidates[i];
        kept++;
    }
    assist.count = kept;
    if (!assist.count) {
        assist.placedCount = 0;
        assist.regions.count = 0;
        return;
    }

    assist.regionIdx = 0;
    showAssistForCurrentRegion();
}

static void handleSnapAssist(SnapEvent event) {
    if (!snappingEnabled || !snapAreas.assist || sessionLocked || quitting || captureRunning())
        return;
    if (assistDiscoverHook) {
        openSnapAssistNow(event);
        return;
    }
    // Defer past the drag mouse-up / hotkey event so WindowServer settles and activation sticks.
    uint64_t token = ++assist.gen;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 45 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (token == assist.gen)
          openSnapAssistNow(event);
    });
}
