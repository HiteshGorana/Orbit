#pragma once
#include "app/scroll_map.h"
static id borderPanel, tileMonitor, snapEscMonitor;
const char *windowBundle(pid_t pid) {
    id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    return MSG(const char *, GET(running, "bundleIdentifier"), "UTF8String");
}
static void removeSnapEscMonitor(void) {
    if (snapEscMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, snapEscMonitor);
    snapEscMonitor = NULL;
}
static void handleSnapFeedback(bool firstShow, bool haptic) {
    if (!firstShow && !haptic) {
        removeSnapEscMonitor();
        return;
    }
    if (firstShow && borderPanel && (haptic ? snapAreas.animate : stashOption("animate", 1)) && uiMotionEnabled())
        uiReveal(GET(borderPanel, "contentView"), .12);
    if (haptic && snapAreas.haptics) {
        id performer = GET(CLS("NSHapticFeedbackManager"), "defaultPerformer");
        if (performer)
            ((void (*)(id, SEL, long, long))objc_msgSend)(
                performer, sel_registerName("performFeedbackPattern:performanceTime:"), 0L, 0L);
    }
    if (!snapEscMonitor)
        snapEscMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), 1ULL << 10,
            ^(id event) {
              if (MSG(unsigned short, event, "keyCode") == kVK_Escape)
                  cancelSnapDrag();
            });
}
static unsigned cgEventModifiers(CGEventFlags flags) {
    return (flags & kCGEventFlagMaskCommand ? cmdKey : 0) | (flags & kCGEventFlagMaskAlternate ? optionKey : 0) |
           (flags & kCGEventFlagMaskControl ? controlKey : 0) | (flags & kCGEventFlagMaskShift ? shiftKey : 0);
}
static id pointerOverlay(CGRect frame) {
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setIgnoresMouseEvents:", BOOL, YES);
    ONE(void, panel, "setHasShadow:", BOOL, NO);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, (1 << 1) | (1 << 4) | (1 << 6));
    ONE(void, GET(panel, "contentView"), "setWantsLayer:", BOOL, YES);
    return panel;
}

void updateTileOverlay(CGRect frame, bool preview) {
    if ((!preview && !cfg.borderWidth) || sessionLocked || quitting || CGRectIsEmpty(frame)) {
        if (borderPanel) {
            ONE(void, borderPanel, "orderOut:", id, NULL);
            // Shrink hidden overlay so full/half-screen Retina backing stores do not stay allocated.
            ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(borderPanel, sel_registerName("setFrame:display:"),
                                                            CGRectMake(0, 0, 1, 1), NO);
        }
        return;
    }
    frame.origin.y = CGDisplayBounds(CGMainDisplayID()).size.height - CGRectGetMaxY(frame);
    if (!borderPanel)
        borderPanel = pointerOverlay(frame);
    id layer = GET(GET(borderPanel, "contentView"), "layer");
    ONE(void, layer, "setCornerRadius:", double, 12);
    bool contrast = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
    id accent = GET(CLS("NSColor"), "controlAccentColor");
    id fill = ONE(id, accent, "colorWithAlphaComponent:", double, preview ? (contrast ? .36 : .24) : 0);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, fill, "CGColor"));
    ONE(void, layer, "setBorderWidth:", double, preview ? (contrast ? 2.5 : 1.5) : cfg.borderWidth);
    ONE(void, layer, "setBorderColor:", CGColorRef,
        MSG(CGColorRef, ONE(id, accent, "colorWithAlphaComponent:", double, preview ? .85 : 1.), "CGColor"));
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(borderPanel, sel_registerName("setFrame:display:"), frame, NO);
    MSG(void, borderPanel, "orderFrontRegardless");
}
#include "app/window_throw.h"
static void updatePointerMonitor(void) {
    configureThrow(snappingEnabled);
    syncSnappingMenu();
    cancelSnapDrag();
    removeSnapEscMonitor();
    snapAssistNotify = snappingEnabled ? handleSnapAssist : NULL;
    if (!snappingEnabled)
        closeSnapAssist();
    stashDrag = snappingEnabled && stashEnabled() ? handleStashDrag : NULL;
    if (stashDrag) {
        stashModifier = stashOption("modifier", optionKey);
        stashDistance = stashOption("distance", 12);
    }
    if (managementDisabled && (!snappingEnabled || (!snapAreas.enabled && !stashDrag))) {
        snapFeedback = NULL;
        if (tileMonitor)
            ONE(void, CLS("NSEvent"), "removeMonitor:", id, tileMonitor);
        tileMonitor = NULL;
        return;
    }
    snapFeedback = handleSnapFeedback;
    if (tileMonitor)
        return;
    uint64_t generation = windowGeneration;
    tileMonitor = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1UL << kCGEventLeftMouseDown) | (1UL << kCGEventLeftMouseUp) | (1UL << kCGEventLeftMouseDragged), ^(id event) {
          CGEventRef cg = MSG(CGEventRef, event, "CGEvent");
          if (generation != windowGeneration || !cg || sessionLocked || quitting)
              return;
          CGEventType type = CGEventGetType(cg);
          CGPoint point = CGEventGetLocation(cg);
          if (snappingEnabled && !captureRunning() &&
              snapPointerWithMods(type, point, cgEventModifiers(CGEventGetFlags(cg))))
              return;
          if (!managementDisabled)
              tilePointer(type, point);
        });
}
static void startTileMonitor(void) {
    scrollMap = showWindowMap;
    scrollMotion = uiMotionEnabled;
    updatePointerMonitor();
}
static void stopTileMonitor(void) {
    configureThrow(false);
    cancelSnapDrag();
    removeSnapEscMonitor();
    closeSnapAssist();
    snapAssistNotify = NULL;
    snapFeedback = NULL;
    showWindowMap(NULL, 0);
    windowMap.waiting = false;
    scrollMap = NULL;
    scrollMotion = NULL;
    if (tileMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, tileMonitor);
    tileMonitor = NULL;
    updateTileOverlay(CGRectZero, false);
    MSG(void, borderPanel, "release");
    borderPanel = NULL;
}
