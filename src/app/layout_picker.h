#pragma once
#include "app/indicator.h"

static bool workspaceHighContrast(void) {
    return MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
}

static struct {
    OrbitPanel chrome;
    id tint, name, options[LayoutCount], labelAttrs[2];
    int ws, selected, hover;
    bool visible, fromSwitcher;
} layoutPicker;

static const char *const layoutNames[] = {"Tiling", "Smart", "Center", "Manual"};
static const char *layoutUnavailable(void) {
    if (tilingPaused)
        return "Resume tiling to change layouts.";
    if (MSG(unsigned long, GET(CLS("NSScreen"), "screens"), "count") != 1)
        return "Scroll requires a single display.";
    return NULL;
}

static void layoutWindow(CGRect frame, id fill) {
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"),
        fill ? frame : CGRectInset(frame, .5, .5), 2., 2.);
    if (fill) {
        MSG(void, fill, "setFill");
        MSG(void, path, "fill");
    } else {
        ONE(void, path, "setLineWidth:", double, 1.);
        MSG(void, path, "stroke");
    }
}

static void layoutOptionDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    int i = (int)MSG(long, self, "tag");
    bool active = workspaceLayout(layoutPicker.ws) == i;
    bool selected = layoutPicker.selected == i;
    bool enabled = MSG(BOOL, self, "isEnabled");
    CGRect bounds = rect(self, "bounds");
    bool contrast = workspaceHighContrast();
    if (active)
        orbitPanelFill(bounds, clipRgba(.38, .65, .92, contrast ? .48 : .34), 10);
    else if (enabled && layoutPicker.hover == i)
        orbitPanelFill(bounds, uiInkColor(.09), 10);
    id ink = uiInkColor(active || contrast ? 1. : .94);
    MSG(void, ink, "setStroke");
    if (selected && !active && enabled)
        orbitPanelFill(CGRectMake(25, 46, 22, 2), ink, 1);
    if (i == LayoutManual) {
        // Omit the occluded edges of the rear window so the overlap stays transparent.
        id context = GET(CLS("NSGraphicsContext"), "currentContext");
        CGContextRef cg = MSG(CGContextRef, context, "CGContext");
        CGContextSaveGState(cg);
        CGContextAddRect(cg, bounds);
        CGContextAddRect(cg, CGRectMake(29, 12, 22, 14));
        CGContextEOClip(cg);
        layoutWindow(CGRectMake(21, 6, 22, 14), NULL);
        CGContextRestoreGState(cg);
        layoutWindow(CGRectMake(29, 12, 22, 14), NULL);
    } else if (i == LayoutTiling) {
        layoutWindow(CGRectMake(19, 6, 14, 20), NULL);
        layoutWindow(CGRectMake(35, 6, 18, 9), NULL);
        layoutWindow(CGRectMake(35, 17, 18, 9), NULL);
    } else if (i == 1) {
        layoutWindow(CGRectMake(19, 6, 11, 20), ink);
        layoutWindow(CGRectMake(32, 6, 10, 20), NULL);
        layoutWindow(CGRectMake(44, 6, 9, 20), NULL);
    } else {
        id muted = uiInkColor(contrast ? .55 : .32);
        layoutWindow(CGRectMake(19, 7, 9, 18), muted);
        layoutWindow(CGRectMake(30, 6, 12, 20), ink);
        layoutWindow(CGRectMake(44, 7, 9, 18), muted);
    }
    id attrs = layoutPicker.labelAttrs[active || contrast];
    CGSize size = ONE(CGSize, STR(layoutNames[i]), "sizeWithAttributes:", id, attrs);
    clipDrawText(layoutNames[i], CGRectMake(round(36 - size.width / 2), 29, size.width + 2, 15), attrs, false);
}

static void layoutRefresh(void) {
    for (int i = 0; i < LayoutCount; i++) {
        id button = layoutPicker.options[i];
        ONE(void, button, "setAccessibilityValue:", id,
            STR(i == workspaceLayout(layoutPicker.ws) ? (layoutPicker.selected == i ? "Current, selected" : "Current")
                : layoutPicker.selected == i          ? "Selected"
                                                      : ""));
        ONE(void, button, "setNeedsDisplay:", BOOL, YES);
    }
}

static void layoutHover(id self, SEL cmd, id event) {
    (void)event;
    int hover = cmd == sel_registerName("mouseExited:") ? -1 : (int)MSG(long, self, "tag");
    if (hover != layoutPicker.hover) {
        layoutPicker.hover = hover;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void layoutFinish(bool apply) {
    if (!layoutPicker.visible)
        return;
    if (apply && !layoutUnavailable() && layoutPicker.selected != workspaceLayout(layoutPicker.ws))
        setWorkspaceLayout(layoutPicker.ws, layoutPicker.selected);
    if (!layoutPicker.fromSwitcher) {
        switcherClosePanel(true);
        return;
    }
    layoutPicker.visible = false;
    ONE(void, layoutPicker.chrome.panel, "orderOut:", id, NULL);
    ONE(void, sw.chrome.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, sw.chrome.panel, "makeFirstResponder:", id, sw.chrome.searchField);
}

static void layoutClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    layoutPicker.selected = (int)MSG(long, sender, "tag");
    layoutFinish(true);
}

static void layoutEnsurePanel(void) {
    if (layoutPicker.chrome.panel)
        return;
    layoutPicker.chrome = makeOrbitSurface(CGRectMake(0, 0, 392, 64));
    id fx = layoutPicker.chrome.fxView;
    ONE(void, layoutPicker.chrome.panel, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    ONE(void, GET(fx, "layer"), "setCornerRadius:", double, 16.);
    id tint = GET(CLS("NSView"), "new");
    ONE(void, tint, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, tint);
    layoutPicker.tint = tint;
    MSG(void, tint, "release");
    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImage());
    ONE(void, mark, "setImageScaling:", long, 3);
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(12, 20, 24, 24));
    ONE(void, fx, "addSubview:", id, mark);
    layoutPicker.name = panelLabel(fx, STR(""), CGRectZero, GET(CLS("NSColor"), "whiteColor"), 16);
    ONE(void, layoutPicker.name, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        18., .3));
    id pipe = GET(CLS("NSView"), "new");
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);
    layoutPicker.chrome.headerPipe = pipe;
    MSG(void, pipe, "release");
    layoutPicker.labelAttrs[0] = clipAttrsRetained(11., .23, uiInkColor(.86), false);
    layoutPicker.labelAttrs[1] = clipAttrsRetained(11., .23, uiInkColor(1.), false);
    Class cls = objc_allocateClassPair(CLS("NSButton"), "OrbitLayoutOption", 0);
    class_addMethod(cls, sel_registerName("drawRect:"), (IMP)layoutOptionDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(cls, sel_registerName("chooseLayout:"), (IMP)layoutClick, "v@:@");
    class_addMethod(cls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
    class_addMethod(cls, sel_registerName("mouseEntered:"), (IMP)layoutHover, "v@:@");
    class_addMethod(cls, sel_registerName("mouseExited:"), (IMP)layoutHover, "v@:@");
    objc_registerClassPair(cls);
    // Manual precedes the three original layouts in display and accessibility order.
    for (int slot = 0; slot < LayoutCount; slot++) {
        int i = (slot + LayoutManual) % LayoutCount;
        id button = ONE(id, GET(cls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 72, 50));
        ONE(void, button, "setTag:", long, i);
        ONE(void, button, "setBordered:", BOOL, NO);
        ONE(void, button, "setFocusRingType:", long, 1);
        ONE(void, button, "setTarget:", id, button);
        ONE(void, button, "setAction:", SEL, sel_registerName("chooseLayout:"));
        ONE(void, button, "setAccessibilityLabel:", id, STR(layoutNames[i]));
        ONE(void, fx, "addSubview:", id, button);
        layoutPicker.options[i] = button;
        MSG(void, button, "release");
    }
}

static void layoutOpen(int ws, bool fromSwitcher) {
    if (ws < 0 || ws >= cfg.n)
        return;
    layoutEnsurePanel();
    layoutPicker.ws = ws;
    layoutPicker.selected = workspaceLayout(ws);
    layoutPicker.hover = -1;
    layoutPicker.fromSwitcher = fromSwitcher;
    layoutPicker.visible = true;
    if (fromSwitcher) {
        transitionCancel();
        ONE(void, sw.chrome.panel, "orderOut:", id, NULL);
    }
    ONE(void, layoutPicker.name, "setStringValue:", id, STR(compactTitle(cfg.names[ws])));
    ONE(void, layoutPicker.name, "setAccessibilityLabel:", id, STR(cfg.names[ws]));
    CGSize size = MSG(CGSize, layoutPicker.name, "intrinsicContentSize");
    double extra = fmin(64, fmax(0, ceil(size.width) - 16));
    double width = 392 + extra;
    id fx = layoutPicker.chrome.fxView;
    CGSize surface = CGSizeMake(width, 64);
    if (!GET(fx, "maskImage") || !CGSizeEqualToSize(rect(fx, "bounds").size, surface)) {
        ONE(void, layoutPicker.chrome.panel, "setContentSize:", CGSize, surface);
        // Layer clipping alone leaves the behind-window material rectangular in the shadow.
        id mask = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), surface, NO,
            ^BOOL(CGRect bounds) {
              orbitPanelFill(bounds, GET(CLS("NSColor"), "whiteColor"), 16.);
              return YES;
            });
        ONE(void, fx, "setMaskImage:", id, mask);
        MSG(void, layoutPicker.chrome.panel, "invalidateShadow");
    }
    ONE(void, layoutPicker.name, "setFrame:", CGRect,
        CGRectMake(40, round(32 - size.height / 2), 16 + extra, size.height));
    ONE(void, layoutPicker.chrome.headerPipe, "setFrame:", CGRect, CGRectMake(68 + extra, 17, 1, 30));
    bool solid = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldReduceTransparency");
    ONE(void, layoutPicker.tint, "setFrame:", CGRect, CGRectMake(0, 0, width, 64));
    id tint = clipRgba(.19, .20, .21, solid || workspaceHighContrast() ? 1. : .72);
    ONE(void, GET(layoutPicker.tint, "layer"), "setBackgroundColor:", CGColorRef, MSG(CGColorRef, tint, "CGColor"));
    const char *tips[] = {"Restore the tiling tree.", "Scroll just enough to reveal the focused window.",
                          "Center the focused window.", "Move, resize and overlap windows freely on this workspace."};
    const char *reason = layoutUnavailable();
    for (int i = 0; i < LayoutCount; i++) {
        ONE(void, layoutPicker.options[i], "setFrameOrigin:", CGPoint,
            CGPointMake(80 + extra + ((i + 1) % LayoutCount) * 76, 7));
        ONE(void, layoutPicker.options[i], "setEnabled:", BOOL, !reason);
        ONE(void, layoutPicker.options[i], "setAlphaValue:", double, reason ? .65 : 1.);
        ONE(void, layoutPicker.options[i], "setToolTip:", id, STR(reason ? reason : tips[i]));
        ONE(void, layoutPicker.options[i], "setAccessibilityHelp:", id, STR(reason ? reason : tips[i]));
    }
    ONE(void, layoutPicker.chrome.fxView, "setToolTip:", id, reason ? STR(reason) : NULL);
    layoutRefresh();
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    ONE(void, layoutPicker.chrome.panel, "setFrameOrigin:", CGPoint,
        CGPointMake(round(CGRectGetMidX(vis) - width / 2), round(CGRectGetMidY(vis)) - 32));
    refreshOrbitPanel(layoutPicker.chrome);
    ONE(void, layoutPicker.chrome.panel, "makeKeyAndOrderFront:", id, NULL);
}

static bool layoutHandleKey(unsigned short code, unsigned long mods, bool repeat) {
    if (code == kVK_Escape)
        layoutFinish(false);
    else if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        if (!repeat && !layoutUnavailable())
            layoutFinish(true);
    } else if (code == kVK_LeftArrow || code == kVK_RightArrow || code == kVK_Tab) {
        if (!layoutUnavailable()) {
            bool back = code == kVK_LeftArrow || (code == kVK_Tab && (mods & (1UL << 17)));
            layoutPicker.selected = (layoutPicker.selected + (back ? LayoutCount - 1 : 1)) % LayoutCount;
            layoutRefresh();
        }
    } else
        return false;
    return true;
}
