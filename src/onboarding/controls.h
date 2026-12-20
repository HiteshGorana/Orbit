#pragma once

enum { SetupWidth = 584, SetupHeight = 304, TitleHeight = 32, FooterHeight = 44 };
static id setupColor(const char *name) { return GET(CLS("NSColor"), name); }
static id setupTint(double alpha) {
    return ONE(id, setupColor("systemBlueColor"), "colorWithAlphaComponent:", double, alpha);
}

// Keep the same behind-window material as the clipboard while changing pages.
static void setupGlass(void) {
    ONE(void, setup.window, "setOpaque:", BOOL, NO);
    ONE(void, setup.window, "setBackgroundColor:", id, setupColor("clearColor"));
    ONE(void, setup.window, "setTitlebarAppearsTransparent:", BOOL, YES);
    id glass = newGlassView(CGRectMake(0, 0, SetupWidth, SetupHeight + TitleHeight), UIPopover, BehindWindow, 0);
    ONE(void, setup.window, "setContentView:", id, glass);
    MSG(void, glass, "release");
}

static id setupSubview(id parent, const char *name, CGRect frame) {
    id view = ONE(id, GET(CLS(name), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, parent, "addSubview:", id, view);
    MSG(void, view, "release");
    return view;
}

// NSBox retains semantic colors and resolves them again on appearance changes.
static id surface(id parent, CGRect frame, double radius, id fill, id stroke) {
    id box = setupSubview(parent, "NSBox", frame);
    ONE(void, box, "setBoxType:", long, 4);
    ONE(void, box, "setTitlePosition:", long, 0);
    ONE(void, box, "setBorderType:", long, 1);
    ONE(void, box, "setBorderWidth:", double, stroke ? 1. : 0.);
    ONE(void, box, "setCornerRadius:", double, radius);
    ONE(void, box, "setFillColor:", id, fill);
    if (stroke)
        ONE(void, box, "setBorderColor:", id, stroke);
    return box;
}
static id caption(id parent, const char *text, CGRect frame, double size, double weight) {
    id label =
        panelLabel(parent, STR(text), frame, setupColor(weight < 0 ? "secondaryLabelColor" : "labelColor"), size);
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
static id picture(id parent, id image, CGRect frame) {
    id view = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, image);
    ONE(void, view, "setImageScaling:", long, 3);
    ONE(void, view, "setFrame:", CGRect, frame);
    ONE(void, parent, "addSubview:", id, view);
    return view;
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
static void primary(const char *title, enum SetupAction action) {
    id button = setupButton(title, action, CGRectZero);
    ONE(void, button, "setKeyEquivalent:", id, STR("\r"));
    MSG(void, button, "sizeToFit");
    double width = fmax(90, rect(button, "frame").size.width + 10);
    ONE(void, button, "setFrame:", CGRect, CGRectMake(SetupWidth - 14 - width, 5, width, 34));
    ONE(void, setup.window, "setDefaultButtonCell:", id, GET(button, "cell"));
}
static void secondary(const char *title, enum SetupAction action, double x) {
    id button = setupButton(title, action, CGRectMake(x, 7, 76, 30));
    ONE(void, button, "setBordered:", BOOL, NO);
}
static void setupSwitch(const char *title, enum SetupAction action, double y, bool on) {
    caption(setup.view, title, CGRectMake(320, y, 183, 21), 14, .23);
    id toggle = setupSubview(setup.view, "NSSwitch", CGRectZero);
    ONE(void, toggle, "setControlSize:", long, 1);
    MSG(void, toggle, "sizeToFit");
    CGSize size = rect(toggle, "frame").size;
    ONE(void, toggle, "setFrameOrigin:", CGPoint, CGPointMake(542 - size.width, round(y + 11 - size.height / 2)));
    ONE(void, toggle, "setTarget:", id, setup.target);
    ONE(void, toggle, "setAction:", SEL, sel_registerName("choose:"));
    ONE(void, toggle, "setTag:", long, action);
    ONE(void, toggle, "setState:", long, on);
    ONE(void, toggle, "setAccessibilityLabel:", id, STR(title));
}
