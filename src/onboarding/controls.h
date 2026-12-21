#pragma once

enum { SetupWidth = 584, SetupHeight = 304, TitleHeight = 42, FooterHeight = 44 };
static id setupColor(const char *name) { return GET(CLS("NSColor"), name); }
static id setupTint(double alpha) {
    return ONE(id, setupColor("systemBlueColor"), "colorWithAlphaComponent:", double, alpha);
}
static id setupRgba(double r, double g, double b, double a) {
    return ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), r, g, b, a);
}
static BOOL setupCanBecomeKey(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}
static id setupBox(id parent, CGRect frame, double radius, id fill, id stroke, double borderWidth) {
    id box = ONE(id, GET(CLS("NSBox"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, box, "setBoxType:", long, 4);
    ONE(void, box, "setTitlePosition:", long, 0);
    ONE(void, box, "setBorderType:", long, stroke ? 1 : 0);
    ONE(void, box, "setBorderWidth:", double, stroke ? borderWidth : 0.);
    ONE(void, box, "setCornerRadius:", double, radius);
    ONE(void, box, "setFillColor:", id, fill);
    if (stroke)
        ONE(void, box, "setBorderColor:", id, stroke);
    ONE(void, parent, "addSubview:", id, box);
    MSG(void, box, "release");
    return box;
}
static id setupSubview(id parent, const char *name, CGRect frame) {
    id view = ONE(id, GET(CLS(name), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, parent, "addSubview:", id, view);
    MSG(void, view, "release");
    return view;
}
static id picture(id parent, id image, CGRect frame) {
    id view = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, image);
    ONE(void, view, "setImageScaling:", long, 3);
    ONE(void, view, "setFrame:", CGRect, frame);
    ONE(void, parent, "addSubview:", id, view);
    return view;
}
static id setupCloseIcon(void) {
    id img = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR("xmark"),
        STR("Close"));
    id cfg = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), 11., 0.25);
    return img && cfg ? ONE(id, img, "imageWithSymbolConfiguration:", id, cfg) : img;
}

// Match Orbit's borderless glass panel shell (radius 14, 0.5 ink border, 42 pt header).
static void setupGlass(const char *title) {
    ONE(void, setup.window, "setAnimationBehavior:", long, 2);
    ONE(void, setup.window, "setHasShadow:", BOOL, YES);
    ONE(void, setup.window, "setOpaque:", BOOL, NO);
    ONE(void, setup.window, "setBackgroundColor:", id, setupColor("clearColor"));
    ONE(void, setup.window, "setMovableByWindowBackground:", BOOL, YES);
    double totalH = SetupHeight + TitleHeight;
    id glass = newGlassView(CGRectMake(0, 0, SetupWidth, totalH), UIPopover, BehindWindow, 14);
    ONE(void, GET(glass, "layer"), "setBorderWidth:", double, 0.5);
    id appearance = GET(setup.window, "effectiveAppearance");
    void (^applyBorder)(void) = ^{
      ONE(void, GET(glass, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), applyBorder);
    else
        applyBorder();
    ONE(void, setup.window, "setContentView:", id, glass);
    MSG(void, glass, "release");

    double hy = SetupHeight, midY = hy + TitleHeight * 0.5;
    picture(glass, indicatorImage(), CGRectMake(14, round(midY - 9), 18, 18));
    setupBox(glass, CGRectMake(40, round(midY - 8), 1, 16), 0, uiInkColor(0.14), NULL, 0);
    id heading = panelLabel(glass, STR(title), CGRectZero, uiInkColor(0.92), 13.5);
    ONE(void, heading, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, -0.05));
    MSG(void, heading, "sizeToFit");
    double hh = ceil(rect(heading, "frame").size.height);
    ONE(void, heading, "setFrame:", CGRect, CGRectMake(48, round(midY - hh * 0.5), SetupWidth - 82, hh));
    id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"), setupCloseIcon(), setup.target,
        sel_registerName("choose:"));
    ONE(void, closeBtn, "setTag:", long, Cancel);
    ONE(void, closeBtn, "setFrame:", CGRect, CGRectMake(SetupWidth - 32, round(midY - 11), 22, 22));
    ONE(void, closeBtn, "setBordered:", BOOL, NO);
    ONE(void, closeBtn, "setBezelStyle:", long, 0);
    ONE(void, closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
    ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
    ONE(void, closeBtn, "setKeyEquivalent:", id, STR("\x1b"));
    ONE(void, glass, "addSubview:", id, closeBtn);
    setupBox(glass, CGRectMake(0, hy, SetupWidth, 1), 0, uiInkColor(0.07), NULL, 0);
}

// NSBox retains semantic colors and resolves them again on appearance changes.
static id surface(id parent, CGRect frame, double radius, id fill, id stroke) {
    return setupBox(parent, frame, radius, fill, stroke, 0.5);
}
static id caption(id parent, const char *text, CGRect frame, double size, double weight) {
    id label = panelLabel(parent, STR(text), frame, uiInkColor(weight < 0 ? 0.58 : 0.92), size);
    if (weight > 0)
        ONE(void, label, "setFont:", id,
            ((id (*)(id, SEL, double, double))objc_msgSend)(
                (id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"), size, weight));
    return label;
}
static id centered(const char *text, double y, double size, double weight) {
    id label = caption(setup.view, text, CGRectMake(16, y, SetupWidth - 32, size + 7), size, weight);
    ONE(void, label, "setAlignment:", long, 1);
    return label;
}
static void symbol(const char *name, CGRect frame, id tint) {
    id image = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR(name), NULL);
    if (image)
        ONE(void, picture(setup.view, image, frame), "setContentTintColor:", id, tint);
}
static id setupButton(const char *title, enum SetupAction action, CGRect frame) {
    id button = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)CLS("NSButton"),
                                                             sel_registerName("buttonWithTitle:target:action:"),
                                                             STR(title), setup.target, sel_registerName("choose:"));
    ONE(void, button, "setTag:", long, action);
    ONE(void, button, "setFrame:", CGRect, frame);
    ONE(void, setup.view, "addSubview:", id, button);
    return button;
}
static void setupStylePrimary(id button, bool hover, bool pressed) {
    if (!button)
        return;
    id layer = GET(button, "layer");
    if (!layer)
        return;
    id bg = pressed ? setupRgba(0.18, 0.31, 0.58, 1.0)
            : hover ? setupRgba(0.26, 0.49, 0.90, 1.0)
                    : setupRgba(0.21, 0.43, 0.84, 1.0);
    id border = setupRgba(0.45, 0.65, 0.95, hover && !pressed ? 0.45 : 0.25);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, bg, "CGColor"));
    ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
    ONE(void, button, "setContentTintColor:", id, setupColor("whiteColor"));
}
static void setupBtnTracking(id self, SEL cmd) {
    (void)cmd;
    id areas = GET(self, "trackingAreas");
    for (unsigned long i = 0, n = MSG(unsigned long, areas, "count"); i < n; i++)
        ONE(void, self, "removeTrackingArea:", id, ONE(id, areas, "objectAtIndex:", unsigned long, i));
    id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        GET(CLS("NSTrackingArea"), "alloc"), sel_registerName("initWithRect:options:owner:userInfo:"),
        rect(self, "bounds"), 0x01 | 0x80 | 0x200, self, NULL);
    ONE(void, self, "addTrackingArea:", id, area);
    MSG(void, area, "release");
}
static void setupBtnEntered(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    setupStylePrimary(self, true, false);
}
static void setupBtnExited(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    setupStylePrimary(self, false, false);
}
static void setupBtnMouseDown(id self, SEL cmd, id ev) {
    setupStylePrimary(self, true, true);
    struct objc_super sup = {self, CLS("NSButton")};
    ((void (*)(struct objc_super *, SEL, id))objc_msgSendSuper)(&sup, cmd, ev);
    setupStylePrimary(self, false, false);
}
static void primary(const char *title, enum SetupAction action) {
    Class cls = CLS("OrbitSetupPrimaryBtn");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSButton"), "OrbitSetupPrimaryBtn", 0);
        class_addMethod(cls, sel_registerName("updateTrackingAreas"), (IMP)setupBtnTracking, "v@:");
        class_addMethod(cls, sel_registerName("mouseEntered:"), (IMP)setupBtnEntered, "v@:@");
        class_addMethod(cls, sel_registerName("mouseExited:"), (IMP)setupBtnExited, "v@:@");
        class_addMethod(cls, sel_registerName("mouseDown:"), (IMP)setupBtnMouseDown, "v@:@");
        objc_registerClassPair(cls);
    }
    id button =
        ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)cls, sel_registerName("buttonWithTitle:target:action:"),
                                                     STR(title), setup.target, sel_registerName("choose:"));
    ONE(void, button, "setTag:", long, action);
    ONE(void, button, "setBordered:", BOOL, NO);
    ONE(void, button, "setWantsLayer:", BOOL, YES);
    ONE(void, button, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        12., 0.15));
    ONE(void, GET(button, "layer"), "setCornerRadius:", double, 6.);
    ONE(void, GET(button, "layer"), "setBorderWidth:", double, 1.);
    ONE(void, button, "setKeyEquivalent:", id, STR("\r"));
    MSG(void, button, "sizeToFit");
    double width = fmax(92, ceil(rect(button, "frame").size.width) + 28);
    ONE(void, button, "setFrame:", CGRect, CGRectMake(SetupWidth - 16 - width, 8, width, 28));
    setupStylePrimary(button, false, false);
    ONE(void, setup.view, "addSubview:", id, button);
}
static void secondary(const char *title, enum SetupAction action, double x) {
    id button = setupButton(title, action, CGRectMake(x + 6, 9, 80, 26));
    ONE(void, button, "setBordered:", BOOL, NO);
    ONE(void, button, "setAlignment:", long, 0);
    ONE(void, button, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 12.));
    ONE(void, button, "setContentTintColor:", id, uiInkColor(0.62));
}
static id setupSwitch(const char *title, enum SetupAction action, double y, bool on) {
    caption(setup.view, title, CGRectMake(312, y, 188, 21), 13, 0.15);
    id track = setupBox(setup.view, CGRectMake(512, round(y + 2), 34, 16), 8,
                        setupColor(on ? "systemBlueColor" : "systemGrayColor"), NULL, 0);
    id toggle = setupSubview(setup.view, "NSSwitch", CGRectZero);
    ONE(void, toggle, "setControlSize:", long, 2); // NSControlSizeMini (matches rules_window.h)
    MSG(void, toggle, "sizeToFit");
    CGSize size = rect(toggle, "frame").size;
    ONE(void, toggle, "setFrameOrigin:", CGPoint,
        CGPointMake(round(529 - size.width / 2), round(y + 10 - size.height / 2)));
    ONE(void, toggle, "setTarget:", id, setup.target);
    ONE(void, toggle, "setAction:", SEL, sel_registerName("choose:"));
    ONE(void, toggle, "setTag:", long, action);
    ONE(void, toggle, "setState:", long, on);
    ONE(void, toggle, "setAccessibilityLabel:", id, STR(title));
    return track;
}
