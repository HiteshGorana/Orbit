#pragma once

static bool transitionsDisabled;

static struct {
    uint64_t gen;
    id panel;
    bool loaded;
    bool loadFailed;
} tr;

static void transitionClearOverlay(void) {
    if (tr.panel) {
        ONE(void, tr.panel, "orderOut:", id, NULL);
        MSG(void, tr.panel, "release");
        tr.panel = NULL;
    }
}

static void transitionCancel(void) {
    tr.gen++;
    transitionClearOverlay();
}

static bool transitionAllowed(void) {
    if (transitionsDisabled || tr.loadFailed || quitting || sessionLocked || captureRunning() || !uiMotionEnabled())
        return false;
    if (__builtin_available(macOS 14.0, *)) {
        if (!CGPreflightScreenCaptureAccess())
            return false;
        if (!tr.loaded) {
            id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id,
                            STR("/System/Library/Frameworks/ScreenCaptureKit.framework"));
            if (!bundle || !MSG(BOOL, bundle, "load") || !CLS("SCScreenshotManager") || !CLS("SCShareableContent")) {
                tr.loadFailed = true;
                return false;
            }
            tr.loaded = true;
        }
        return true;
    }
    return false;
}

static void transitionPlaySlide(CGImageRef image, CGRect screenFrame, long belowWindow, int direction, int target,
                                uint64_t token) {
    if (token != tr.gen || !image || quitting || sessionLocked)
        return;
    transitionClearOverlay();
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), screenFrame,
        1UL << 7, 2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2); // NSWindowAnimationBehaviorNone
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setIgnoresMouseEvents:", BOOL, YES);
    ONE(void, panel, "setHasShadow:", BOOL, NO);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGStatusWindowLevelKey) - 1);
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));

    id root = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                  CGRectMake(0, 0, screenFrame.size.width, screenFrame.size.height));
    ONE(void, root, "setWantsLayer:", BOOL, YES);
    id rootLayer = GET(root, "layer");
    ONE(void, rootLayer, "setMasksToBounds:", BOOL, YES);
    ONE(void, panel, "setContentView:", id, root);
    MSG(void, root, "release");

    id imgLayer = GET(CLS("CALayer"), "layer");
    MSG(void, CLS("CATransaction"), "begin");
    ONE(void, CLS("CATransaction"), "setDisableActions:", BOOL, YES);
    ONE(void, imgLayer, "setFrame:", CGRect, CGRectMake(0, 0, screenFrame.size.width, screenFrame.size.height));
    ONE(void, imgLayer, "setContents:", id, (id)image);
    ONE(void, rootLayer, "addSublayer:", id, imgLayer);
    MSG(void, CLS("CATransaction"), "commit");

    if (belowWindow > 0)
        ((void (*)(id, SEL, long, long))objc_msgSend)(panel, sel_registerName("orderWindow:relativeTo:"), -1L,
                                                      belowWindow);
    else
        MSG(void, panel, "orderFrontRegardless");
    tr.panel = panel;
    MSG(void, CLS("CATransaction"), "flush");

    // Swap real windows behind the flushed snapshot before sliding it away.
    workspacePreviewTo(target);
    id slide = ONE(id, CLS("CABasicAnimation"), "animationWithKeyPath:", id, STR("transform.translation.x"));
    ONE(void, slide, "setFromValue:", id, ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0));
    ONE(void, slide, "setToValue:", id,
        ONE(id, CLS("NSNumber"), "numberWithDouble:", double,
            direction >= 0 ? -screenFrame.size.width : screenFrame.size.width));
    ONE(void, slide, "setDuration:", double, 0.18);
    ONE(void, slide, "setTimingFunction:", id,
        ONE(id, CLS("CAMediaTimingFunction"), "functionWithName:", id, STR("easeOut")));
    ONE(void, slide, "setFillMode:", id, STR("forwards"));
    ONE(void, slide, "setRemovedOnCompletion:", BOOL, NO);
    ((void (*)(id, SEL, id, id))objc_msgSend)(imgLayer, sel_registerName("addAnimation:forKey:"), slide, STR("slide"));

    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 210 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (token == tr.gen)
          transitionClearOverlay();
    });
}

static void transitionPreviewTo(int target, int direction, id excludePanel) {
    transitionCancel();
    if (target < 0 || target >= cfg.n || target == current)
        return;
    if (!transitionAllowed()) {
        workspacePreviewTo(target);
        return;
    }
    id screen = excludePanel ? GET(excludePanel, "screen") : NULL;
    if (!screen)
        screen = GET(CLS("NSScreen"), "mainScreen");
    if (!screen) {
        workspacePreviewTo(target);
        return;
    }
    id desc = GET(screen, "deviceDescription");
    id num = desc ? ONE(id, desc, "objectForKey:", id, STR("NSScreenNumber")) : NULL;
    if (!num) {
        workspacePreviewTo(target);
        return;
    }
    CGDirectDisplayID displayID = MSG(unsigned int, num, "unsignedIntValue");
    CGRect screenFrame = rect(screen, "frame");
    double scale = fmax(1., MSG(double, screen, "backingScaleFactor"));
    long panelNum = excludePanel ? MSG(long, excludePanel, "windowNumber") : 0;
    uint64_t token = tr.gen;

    ((void (*)(id, SEL, BOOL, BOOL, void (^)(id, id)))objc_msgSend)(
        (id)CLS("SCShareableContent"),
        sel_registerName("getShareableContentExcludingDesktopWindows:onScreenWindowsOnly:completionHandler:"), NO, YES,
        ^(id content, id error) {
          (void)error;
          if (content)
              MSG(void, content, "retain");
          dispatch_async(dispatch_get_main_queue(), ^{
            if (token != tr.gen || quitting || sessionLocked) {
                if (content)
                    MSG(void, content, "release");
                return;
            }
            if (!content) {
                workspacePreviewTo(target);
                return;
            }
            id scDisplay = NULL;
            id displays = GET(content, "displays");
            for (unsigned long i = 0; displays && i < MSG(unsigned long, displays, "count"); i++) {
                id d = ONE(id, displays, "objectAtIndex:", unsigned long, i);
                if (MSG(CGDirectDisplayID, d, "displayID") == displayID) {
                    scDisplay = d;
                    break;
                }
            }
            if (!scDisplay) {
                MSG(void, content, "release");
                workspacePreviewTo(target);
                return;
            }
            id excluded = GET(CLS("NSArray"), "array");
            if (panelNum > 0) {
                id windows = GET(content, "windows");
                for (unsigned long i = 0; windows && i < MSG(unsigned long, windows, "count"); i++) {
                    id w = ONE(id, windows, "objectAtIndex:", unsigned long, i);
                    if (MSG(unsigned int, w, "windowID") == (unsigned int)panelNum) {
                        excluded = ONE(id, CLS("NSArray"), "arrayWithObject:", id, w);
                        break;
                    }
                }
            }
            id filter = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("SCContentFilter"), "alloc"),
                                                                sel_registerName("initWithDisplay:excludingWindows:"),
                                                                scDisplay, excluded);
            id config = GET(CLS("SCStreamConfiguration"), "new");
            ONE(void, config, "setWidth:", size_t, (size_t)llround(screenFrame.size.width * scale));
            ONE(void, config, "setHeight:", size_t, (size_t)llround(screenFrame.size.height * scale));
            ONE(void, config, "setPixelFormat:", unsigned int, 0x42475241u); // kCVPixelFormatType_32BGRA
            ONE(void, config, "setShowsCursor:", BOOL, NO);
            ((void (*)(id, SEL, id, id, void (^)(CGImageRef, id)))objc_msgSend)(
                (id)CLS("SCScreenshotManager"),
                sel_registerName("captureImageWithFilter:configuration:completionHandler:"), filter, config,
                ^(CGImageRef image, id capErr) {
                  (void)capErr;
                  if (image)
                      CGImageRetain(image);
                  dispatch_async(dispatch_get_main_queue(), ^{
                    if (token == tr.gen && !quitting && !sessionLocked) {
                        if (image)
                            transitionPlaySlide(image, screenFrame, panelNum, direction, target, token);
                        else
                            workspacePreviewTo(target);
                    }
                    if (image)
                        CGImageRelease(image);
                  });
                });
            MSG(void, config, "release");
            MSG(void, filter, "release");
            MSG(void, content, "release");
          });
        });
}
