#pragma once
#include "app/indicator.h"

static bool workspaceHighContrast(void) {
    return MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
}

static struct {
    OrbitPanel chrome;
    id tint, mark, glow, options[LayoutCount], labelAttrs[2];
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
        fill ? frame : CGRectInset(frame, 1., 1.), 4., 4.);
    if (fill) {
        MSG(void, fill, "setFill");
        MSG(void, path, "fill");
    } else {
        ONE(void, path, "setLineWidth:", double, 2.);
        MSG(void, path, "stroke");
    }
}

static void layoutOptionDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    int i = (int)MSG(long, self, "tag");
    bool active = workspaceLayout(layoutPicker.ws) == i;
    bool enabled = MSG(BOOL, self, "isEnabled");
    CGRect bounds = rect(self, "bounds");
    bool contrast = workspaceHighContrast();
    if (active)
        orbitPanelFill(bounds, clipRgba(.38, .65, .92, contrast ? .48 : .34), 18);
    else if (enabled && layoutPicker.hover == i)
        orbitPanelFill(bounds, uiInkColor(.09), 18);
    id ink = uiInkColor(active || contrast ? 1. : .94);
    MSG(void, ink, "setStroke");
    if (i == LayoutManual) {
        // Omit the occluded edges of the rear window so the overlap stays transparent.
        id context = GET(CLS("NSGraphicsContext"), "currentContext");
        CGContextRef cg = MSG(CGContextRef, context, "CGContext");
        CGContextSaveGState(cg);
        CGContextAddRect(cg, bounds);
        CGContextAddRect(cg, CGRectMake(48, 28, 44, 28));
        CGContextEOClip(cg);
        layoutWindow(CGRectMake(32, 16, 44, 28), NULL);
        CGContextRestoreGState(cg);
        layoutWindow(CGRectMake(48, 28, 44, 28), NULL);
    } else if (i == LayoutTiling) {
        layoutWindow(CGRectMake(28, 16, 28, 40), NULL);
        layoutWindow(CGRectMake(60, 16, 36, 18), NULL);
        layoutWindow(CGRectMake(60, 38, 36, 18), NULL);
    } else if (i == 1) {
        layoutWindow(CGRectMake(28, 16, 22, 40), ink);
        layoutWindow(CGRectMake(54, 16, 20, 40), NULL);
        layoutWindow(CGRectMake(78, 16, 18, 40), NULL);
    } else {
        id muted = uiInkColor(contrast ? .55 : .32);
        layoutWindow(CGRectMake(28, 18, 18, 36), muted);
        layoutWindow(CGRectMake(50, 16, 24, 40), ink);
        layoutWindow(CGRectMake(78, 18, 18, 36), muted);
    }
    id attrs = layoutPicker.labelAttrs[active || contrast];
    CGSize size = ONE(CGSize, STR(layoutNames[i]), "sizeWithAttributes:", id, attrs);
    clipDrawText(layoutNames[i], CGRectMake(round(62 - size.width / 2), 65, size.width + 2, 24), attrs, false);
}

static id layoutGlowHitTest(id self, SEL cmd, CGPoint point) {
    (void)self;
    (void)cmd;
    (void)point;
    return NULL;
}

// Match the Text Expander glow: crisp conic gradient ring with a soft violet outer shadow.
static void layoutMakeGlow(id parent, CGRect bounds) {
    Class cls = objc_allocateClassPair(CLS("NSView"), "OrbitLayoutGlow", 0);
    class_addMethod(cls, sel_registerName("hitTest:"), (IMP)layoutGlowHitTest, "@@:{CGPoint=dd}");
    objc_registerClassPair(cls);
    id view = ONE(id, GET(cls, "alloc"), "initWithFrame:", CGRect, bounds);
    ONE(void, view, "setWantsLayer:", BOOL, YES);
    id container = GET(CLS("CALayer"), "layer");
    ONE(void, container, "setFrame:", CGRect, bounds);
    ONE(void, container, "setShadowColor:", CGColorRef,
        MSG(CGColorRef, clipRgba(.49, .42, 1., 1.), "CGColor"));
    ONE(void, container, "setShadowOpacity:", float, .90f);
    ONE(void, container, "setShadowRadius:", double, 7.);
    ONE(void, container, "setShadowOffset:", CGSize, CGSizeZero);
    id gradient = GET(CLS("CAGradientLayer"), "layer");
    ONE(void, gradient, "setFrame:", CGRect, bounds);
    ONE(void, gradient, "setType:", id, STR("conic"));
    ONE(void, gradient, "setStartPoint:", CGPoint, CGPointMake(.5, .5));
    ONE(void, gradient, "setEndPoint:", CGPoint, CGPointMake(.5, 0));
    id blue = (id)MSG(CGColorRef, clipRgba(.24, .65, 1., 1.), "CGColor");
    id colors[] = {blue, (id)MSG(CGColorRef, clipRgba(.56, .36, 1., 1.), "CGColor"),
                   (id)MSG(CGColorRef, clipRgba(1., .37, .72, 1.), "CGColor"), blue};
    ONE(void, gradient, "setColors:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), colors, 4));
    id mask = GET(CLS("CAShapeLayer"), "layer");
    ONE(void, mask, "setFillColor:", CGColorRef, NULL);
    ONE(void, mask, "setStrokeColor:", CGColorRef,
        MSG(CGColorRef, GET(CLS("NSColor"), "whiteColor"), "CGColor"));
    ONE(void, mask, "setLineWidth:", double, 2.8);
    CGPathRef path = CGPathCreateWithRoundedRect(CGRectInset(bounds, 1.4, 1.4), 16.6, 16.6, NULL);
    ONE(void, mask, "setPath:", CGPathRef, path);
    CGPathRelease(path);
    ONE(void, gradient, "setMask:", id, mask);
    ONE(void, container, "addSublayer:", id, gradient);
    ONE(void, GET(view, "layer"), "addSublayer:", id, container);
    ONE(void, parent, "addSubview:", id, view);
    layoutPicker.glow = view;
    MSG(void, view, "release");
}

static void layoutRefresh(void) {
    id target = layoutPicker.options[layoutPicker.selected];
    bool focus = MSG(BOOL, target, "isEnabled");
    id glow = layoutPicker.glow;
    ONE(void, GET(glow, "layer"), "removeAnimationForKey:", id, STR("reveal"));
    ONE(void, glow, "setHidden:", BOOL, !focus);
    if (focus) {
        ONE(void, glow, "setFrameOrigin:", CGPoint, rect(target, "frame").origin);
        uiReveal(glow, .12);
    }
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

static void layoutHide(void) {
    layoutPicker.visible = false;
    ONE(void, GET(layoutPicker.glow, "layer"), "removeAnimationForKey:", id, STR("reveal"));
    ONE(void, layoutPicker.chrome.panel, "orderOut:", id, NULL);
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
    layoutHide();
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
    CGRect frame = CGRectMake(0, 0, 638, 128);
    layoutPicker.chrome = makeOrbitSurface(frame);
    id fx = layoutPicker.chrome.fxView;
    ONE(void, layoutPicker.chrome.panel, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    ONE(void, GET(fx, "layer"), "setCornerRadius:", double, 26.);
    // Layer clipping alone leaves the behind-window material rectangular in the shadow.
    id mask = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), frame.size, NO,
        ^BOOL(CGRect bounds) {
          orbitPanelFill(bounds, GET(CLS("NSColor"), "whiteColor"), 26.);
          return YES;
        });
    ONE(void, fx, "setMaskImage:", id, mask);
    id tint = GET(CLS("NSView"), "new");
    ONE(void, tint, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, tint);
    ONE(void, tint, "setFrame:", CGRect, frame);
    layoutPicker.tint = tint;
    MSG(void, tint, "release");
    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImageAtSize(48.));
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(22, 40, 48, 48));
    ONE(void, fx, "addSubview:", id, mark);
    layoutPicker.mark = mark;
    id pipe = GET(CLS("NSView"), "new");
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);
    ONE(void, pipe, "setFrame:", CGRect, CGRectMake(88, 34, 1, 60));
    layoutPicker.chrome.headerPipe = pipe;
    MSG(void, pipe, "release");
    layoutPicker.labelAttrs[0] = clipAttrsRetained(17., .23, uiInkColor(.86), false);
    layoutPicker.labelAttrs[1] = clipAttrsRetained(17., .23, uiInkColor(1.), false);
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
        id button = ONE(id, GET(cls, "alloc"), "initWithFrame:", CGRect, CGRectMake(104 + slot * 132, 12, 124, 104));
        ONE(void, button, "setTag:", long, i);
        ONE(void, button, "setBordered:", BOOL, NO);
        ONE(void, button, "setFocusRingType:", long, 1);
        ONE(void, button, "setTarget:", id, button);
        ONE(void, button, "setAction:", SEL, sel_registerName("chooseLayout:"));
        ONE(void, button, "setAccessibilityLabel:", id, STR(layoutNames[i]));
        layoutPicker.options[i] = button;
        ONE(void, fx, "addSubview:", id, button);
        MSG(void, button, "release");
    }
    // Draw the focus ring above buttons so it stays crisp over the active blue fill.
    layoutMakeGlow(fx, rect(layoutPicker.options[0], "bounds"));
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
    ONE(void, layoutPicker.mark, "setAccessibilityLabel:", id, STR(cfg.names[ws]));
    bool solid = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldReduceTransparency");
    id tint = clipRgba(.19, .20, .21, solid || workspaceHighContrast() ? 1. : .72);
    ONE(void, GET(layoutPicker.tint, "layer"), "setBackgroundColor:", CGColorRef, MSG(CGColorRef, tint, "CGColor"));
    const char *tips[] = {"Restore the tiling tree.", "Scroll just enough to reveal the focused window.",
                          "Center the focused window.", "Move, resize and overlap windows freely on this workspace."};
    const char *reason = layoutUnavailable();
    for (int i = 0; i < LayoutCount; i++) {
        ONE(void, layoutPicker.options[i], "setEnabled:", BOOL, !reason);
        ONE(void, layoutPicker.options[i], "setAlphaValue:", double, reason ? .65 : 1.);
        ONE(void, layoutPicker.options[i], "setToolTip:", id, STR(reason ? reason : tips[i]));
        ONE(void, layoutPicker.options[i], "setAccessibilityHelp:", id, STR(reason ? reason : tips[i]));
    }
    ONE(void, layoutPicker.chrome.fxView, "setToolTip:", id, reason ? STR(reason) : NULL);
    layoutRefresh();
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    CGSize size = rect(layoutPicker.chrome.fxView, "bounds").size;
    ONE(void, layoutPicker.chrome.panel, "setFrameOrigin:", CGPoint,
        CGPointMake(round(CGRectGetMidX(vis) - size.width / 2), round(CGRectGetMidY(vis) - size.height / 2)));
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
