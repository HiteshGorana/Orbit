#pragma once
enum {
    SwW = 460,
    SwHeaderH = 42,
    SwRowH = 40,
    SwFootH = 28,
};

static bool orbitHighContrast(void) {
    return MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
}

typedef struct {
    id panel, fxView, searchIcon, headerPipe, searchField, closeBtn, headerSep, listView, footSep, hintLabel;
} OrbitPanel;
static void refreshOrbitPanel(OrbitPanel p) {
    if (!p.panel || !p.fxView)
        return;
    id appearance = GET(p.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(p.fxView, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      CGColorRef sepCG = MSG(CGColorRef, uiInkColor(0.07), "CGColor");
      ONE(void, GET(p.headerSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, GET(p.footSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      ONE(void, GET(p.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(0.14), "CGColor"));
      ONE(void, p.closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
}

static void layoutOrbitWidth(OrbitPanel p, double listH, double width) {
    double h = SwHeaderH + listH + SwFootH;
    ONE(void, p.fxView, "setFrame:", CGRect, CGRectMake(0, 0, width, h));
    ONE(void, p.searchIcon, "setFrame:", CGRect, CGRectMake(14, h - SwHeaderH + 12, 18, 18));
    ONE(void, p.headerPipe, "setFrame:", CGRect, CGRectMake(40, h - SwHeaderH + 13, 1, 16));
    ONE(void, p.searchField, "setFrame:", CGRect, CGRectMake(48, h - SwHeaderH + 10, width - 82, 22));
    ONE(void, p.closeBtn, "setFrame:", CGRect, CGRectMake(width - 32, h - SwHeaderH + 10, 22, 22));
    ONE(void, p.headerSep, "setFrame:", CGRect, CGRectMake(0, h - SwHeaderH, width, 1));
    ONE(void, p.listView, "setFrame:", CGRect, CGRectMake(0, SwFootH, width, listH));
    ONE(void, p.footSep, "setFrame:", CGRect, CGRectMake(0, SwFootH, width, 1));
    ONE(void, p.hintLabel, "setFrame:", CGRect, CGRectMake(12, 6, width - 24, 15));
}

static void layoutOrbitPanel(OrbitPanel p, double listH) { layoutOrbitWidth(p, listH, SwW); }

static OrbitPanel makeOrbitSurface(CGRect frame) {
    Class panelCls = CLS("OrbitFloatingPanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitFloatingPanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)clipPanelCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)clipPanelCanBecomeMain, "c@:");
        objc_registerClassPair(panelCls);
    }
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, NO);
    ONE(void, panel, "setAcceptsMouseMovedEvents:", BOOL, YES);

    id fx = newGlassView(frame, UIPopover, BehindWindow, 14);
    ONE(void, GET(fx, "layer"), "setBorderWidth:", double, 0.5);
    ONE(void, panel, "setContentView:", id, fx);

    MSG(void, fx, "release");
    return (OrbitPanel){.panel = panel, .fxView = fx};
}

static OrbitPanel makeOrbitPanel(Class viewCls, id target, SEL closeAction, const char *placeholder,
                                 const char *hintText) {
    double initH = SwHeaderH + SwRowH + 8 + SwFootH;
    CGRect frame = CGRectMake(0, 0, SwW, initH);
    OrbitPanel p = makeOrbitSurface(frame);
    id fx = p.fxView;
    id iconView = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImage());
    ONE(void, iconView, "setImageScaling:", long, 3);
    ONE(void, fx, "addSubview:", id, iconView);

    id pipe = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(40, 13, 1, 16));
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);

    id search = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectMake(48, 0, SwW - 82, 22));
    ONE(void, search, "setPlaceholderString:", id, STR(placeholder));
    ONE(void, search, "setBordered:", BOOL, NO);
    ONE(void, search, "setDrawsBackground:", BOOL, NO);
    ONE(void, search, "setEditable:", BOOL, YES);
    ONE(void, search, "setSelectable:", BOOL, YES);
    ONE(void, search, "setEnabled:", BOOL, YES);
    ONE(void, search, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, search, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, search, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, -0.05));
    ONE(void, search, "setFocusRingType:", long, 1);
    ONE(void, fx, "addSubview:", id, search);

    ONE(void, search, "setDelegate:", id, target);

    id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("xmark", "Close", 11., 0.25), target, closeAction);
    ONE(void, closeBtn, "setBordered:", BOOL, NO);
    ONE(void, closeBtn, "setBezelStyle:", long, 0);
    ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
    ONE(void, fx, "addSubview:", id, closeBtn);

    id hSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, SwW, 1));
    ONE(void, hSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, hSep);

    id listView = ONE(id, GET(viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, SwFootH, SwW, SwRowH + 8));
    ONE(void, fx, "addSubview:", id, listView);

    id fSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, SwW, 1));
    ONE(void, fSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, fSep);

    id hint = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(hintText));
    ONE(void, hint, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 10.));
    ONE(void, hint, "setTextColor:", id, uiInkColor(0.45));
    ONE(void, hint, "setAlignment:", long, 1);
    ONE(void, fx, "addSubview:", id, hint);

    MSG(void, fSep, "release");
    MSG(void, hSep, "release");
    MSG(void, pipe, "release");
    MSG(void, listView, "release");
    MSG(void, search, "release");

    p.searchIcon = iconView;
    p.headerPipe = pipe;
    p.searchField = search;
    p.closeBtn = closeBtn;
    p.headerSep = hSep;
    p.listView = listView;
    p.footSep = fSep;
    p.hintLabel = hint;
    refreshOrbitPanel(p);
    return p;
}

static void styleOrbitSearch(OrbitPanel panel) {
    id attrs = clipAttrsRetained(13.5, -.05, uiInkColor(.72), false);
    id placeholder = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                             sel_registerName("initWithString:attributes:"),
                                                             GET(panel.searchField, "placeholderString"), attrs);
    ONE(void, panel.searchField, "setPlaceholderAttributedString:", id, placeholder);
    MSG(void, placeholder, "release");
    MSG(void, attrs, "release");
    ONE(void, panel.hintLabel, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.));
}

static id orbitPanelBlue(double opacity) {
    return ONE(id, GET(CLS("NSColor"), "systemBlueColor"), "colorWithAlphaComponent:", double, opacity);
}
static void orbitPanelFill(CGRect frame, id color, double radius) {
    MSG(void, color, "setFill");
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), frame, radius, radius);
    MSG(void, path, "fill");
}

static void orbitBadge(CGRect pill, id color, const char *label, id bAttrs) {
    orbitPanelFill(pill, color, 6.);
    CGSize bsz = ONE(CGSize, STR(label), "sizeWithAttributes:", id, bAttrs);
    double bx = pill.origin.x + fmax(4, (pill.size.width - bsz.width) * 0.5);
    clipDrawText(label,
                 CGRectMake(bx, pill.origin.y + (pill.size.height - bsz.height) * 0.5,
                            pill.size.width - 8 < bsz.width ? pill.size.width - 8 : bsz.width + 2, bsz.height + 1),
                 bAttrs, false);
}

static id orbitFilterButton(id parent, id target, SEL action) {
    id chip = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithTitle:target:action:"), STR(""), target, action);

    ONE(void, chip, "setBordered:", BOOL, NO);
    ONE(void, chip, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.));
    ONE(void, chip, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(chip, "layer"), "setCornerRadius:", double, 5.);
    ONE(void, GET(chip, "cell"), "setLineBreakMode:", long, 5);
    ONE(void, parent, "addSubview:", id, chip);
    return chip;
}
static double orbitLayoutFilter(id chip, const char *name, double x, double y) {
    char text[96];
    snprintf(text, sizeof text, "%s  ×", name);
    ONE(void, chip, "setTitle:", id, STR(text));
    snprintf(text, sizeof text, "Remove %s filter", name);
    ONE(void, chip, "setAccessibilityLabel:", id, STR(text));
    ONE(void, chip, "setToolTip:", id, STR(text));
    double width = fmin(130, ceil(MSG(CGSize, chip, "intrinsicContentSize").width) + 10);
    ONE(void, chip, "setFrame:", CGRect, CGRectMake(x, y + 1, width, 20));
    ONE(void, chip, "setHidden:", BOOL, NO);
    return x + width + 5;
}
static void orbitLayoutSearch(id field, double x, double y, double right) {
    // Borderless NSTextField draws at the top of its frame. Center its native line beside the chips.
    double height = ceil(MSG(CGSize, field, "intrinsicContentSize").height);
    ONE(void, field, "setFrame:", CGRect, CGRectMake(x, y + (22 - height) / 2, right - x, height));
}
