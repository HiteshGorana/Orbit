#pragma once

static id clipRgba(double r, double g, double b, double a) {
    return ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), r, g, b, a);
}

static void clipStyleCustomField(void) {
    if (!clip.customFieldBox)
        return;
    id flayer = GET(clip.customFieldBox, "layer");
    if (!flayer)
        return;
    ONE(void, flayer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, uiInkColor(.06), "CGColor"));
    ONE(void, flayer, "setBorderColor:", CGColorRef, MSG(CGColorRef, clipRgba(.38, .56, .76, .45), "CGColor"));
}

static void clipStyleSeparatorChip(id button, int index, bool active) {
    id layer = GET(button, "layer");
    if (!layer)
        return;
    id bg = active ? clipRgba(.22, .37, .54, 1.) : uiInkColor(.06);
    id border = active ? clipRgba(.38, .56, .76, .25) : uiInkColor(.08);
    id fg = active ? GET(CLS("NSColor"), "whiteColor") : uiInkColor(.62);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, bg, "CGColor"));
    ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
    ONE(void, button, "setContentTintColor:", id, fg);
    if (index == 1 || index == 2) {
        double lift = index == 1 ? 2.0 : 1.5;
        id keys[] = {STR("NSFont"), STR("NSColor"), STR("NSBaselineOffset")};
        id vals[] = {GET(button, "font"), fg, ONE(id, CLS("NSNumber"), "numberWithDouble:", double, lift)};
        id attrs = ((id (*)(id, SEL, id *, id *, unsigned long))objc_msgSend)(
            (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
        id str = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                         sel_registerName("initWithString:attributes:"),
                                                         GET(button, "title"), attrs);
        ONE(void, button, "setAttributedTitle:", id, str);
        MSG(void, str, "release");
    }
}

static void clipSelectSeparator(int index) {
    clip.separatorIndex = index;
    for (int i = 0; i <= ClipCustomSeparator; i++) {
        if (clip.separatorBtns[i])
            clipStyleSeparatorChip(clip.separatorBtns[i], i, i == index);
    }
}

static void clipGroupAction(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    if (sender && sender == clip.pasteButton) {
        clipCommitSelection(true);
        return;
    }
    int sep = -1;
    for (int i = 0; i <= ClipCustomSeparator; i++) {
        if (sender && sender == clip.separatorBtns[i]) {
            sep = i;
            break;
        }
    }
    if (sep >= 0) {
        clipSelectSeparator(sep);
    } else {
        clip.rangeAnchor = -1;
        clip.marked = 0;
    }
    clipGroupChanged();
    bool custom = clip.marked && !MSG(BOOL, clip.customField, "isHidden");
    ONE(BOOL, clip.panel, "makeFirstResponder:", id, custom ? clip.customField : clip.searchField);
}

static void clipStylePasteButton(id button, bool hover, bool pressed) {
    id layer = GET(button, "layer");
    if (!layer)
        return;
    id bg = pressed ? clipRgba(.18, .31, .47, 1.) : hover ? clipRgba(.27, .43, .62, 1.) : clipRgba(.22, .37, .54, 1.);
    id border = hover && !pressed ? clipRgba(.45, .63, .82, .35) : clipRgba(.38, .56, .76, .25);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, bg, "CGColor"));
    ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
}

static void clipPasteTracking(id self, SEL cmd) {
    (void)cmd;
    id areas = GET(self, "trackingAreas");
    for (unsigned long i = 0, n = MSG(unsigned long, areas, "count"); i < n; i++)
        ONE(void, self, "removeTrackingArea:", id, ONE(id, areas, "objectAtIndex:", unsigned long, i));
    unsigned long opts = 0x01 | 0x80 | 0x200; // MouseEnteredAndExited | ActiveInKeyWindow | InVisibleRect
    id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        GET(CLS("NSTrackingArea"), "alloc"), sel_registerName("initWithRect:options:owner:userInfo:"),
        rect(self, "bounds"), opts, self, NULL);
    ONE(void, self, "addTrackingArea:", id, area);
    MSG(void, area, "release");
}

static void clipPasteEntered(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    clipPasteHover = true;
    clipStylePasteButton(self, true, false);
}

static void clipPasteExited(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    clipPasteHover = false;
    clipStylePasteButton(self, false, false);
}

static void clipPasteMouseDown(id self, SEL cmd, id ev) {
    clipStylePasteButton(self, clipPasteHover, true);
    struct objc_super sup = {self, CLS("NSButton")};
    ((void (*)(struct objc_super *, SEL, id))objc_msgSendSuper)(&sup, cmd, ev);
    clipStylePasteButton(self, clipPasteHover, false);
}

static void clipMakeGroupBar(id fx) {
    id bar = clip.groupBar =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, ClipFootH, ClipW, ClipGroupBarH));
    ONE(void, bar, "setHidden:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, bar);
    MSG(void, bar, "release");
    id font = ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 11.5);
    id count = clip.countLabel = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(""));
    ONE(void, count, "setFrame:", CGRect, CGRectMake(16, 8, 66, 16));
    ONE(void, count, "setFont:", id, font);
    ONE(void, count, "setTextColor:", id, uiInkColor(.62));
    ONE(void, bar, "addSubview:", id, count);
    SEL action = sel_registerName("groupAction:");
    id sepBar = clip.separatorBar =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(86, 5, 160, 22));
    ONE(void, bar, "addSubview:", id, sepBar);
    MSG(void, sepBar, "release");
    const char *chips[] = {"↵", "␣", ",", "¶", "∅", "…"};
    const char *labels[] = {"New Line", "Space", "Comma", "Blank Line", "None", "Custom"};
    for (int i = 0; i <= ClipCustomSeparator; i++) {
        id chip = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)CLS("NSButton"),
                                                               sel_registerName("buttonWithTitle:target:action:"),
                                                               STR(chips[i]), clip.target, action);
        ONE(void, chip, "setBordered:", BOOL, NO);
        ONE(void, chip, "setWantsLayer:", BOOL, YES);
        ONE(void, chip, "setFont:", id, font);
        ONE(void, chip, "setFrame:", CGRect, CGRectMake(i * 27, 0, 24, 22));
        ONE(void, chip, "setToolTip:", id, STR(labels[i]));
        ONE(void, chip, "setAccessibilityLabel:", id, STR(labels[i]));
        id layer = GET(chip, "layer");
        ONE(void, layer, "setCornerRadius:", double, 5.);
        ONE(void, layer, "setBorderWidth:", double, 1.);
        clip.separatorBtns[i] = chip;
        ONE(void, sepBar, "addSubview:", id, chip);
    }
    clipSelectSeparator(clip.separatorIndex);
    id fbox = clip.customFieldBox =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(249, 5, 48, 22));
    ONE(void, fbox, "setWantsLayer:", BOOL, YES);
    id flayer = GET(fbox, "layer");
    ONE(void, flayer, "setCornerRadius:", double, 5.);
    ONE(void, flayer, "setBorderWidth:", double, 1.);
    clipStyleCustomField();
    ONE(void, bar, "addSubview:", id, fbox);
    MSG(void, fbox, "release");
    id field = clip.customField =
        ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectMake(4, 3, 40, 16));
    ONE(void, field, "setFont:", id, font);
    ONE(void, field, "setDelegate:", id, clip.target);
    ONE(void, field, "setPlaceholderString:", id, STR("Sep"));
    ONE(void, field, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, field, "setFocusRingType:", long, 1); // NSFocusRingTypeNone
    ONE(void, field, "setBezeled:", BOOL, NO);
    ONE(void, field, "setDrawsBackground:", BOOL, NO);
    ONE(void, fbox, "addSubview:", id, field);
    MSG(void, field, "release");
    Class pasteCls = CLS("OrbitClipPasteBtn");
    if (!pasteCls) {
        pasteCls = objc_allocateClassPair(CLS("NSButton"), "OrbitClipPasteBtn", 0);
        class_addMethod(pasteCls, sel_registerName("updateTrackingAreas"), (IMP)clipPasteTracking, "v@:");
        class_addMethod(pasteCls, sel_registerName("mouseEntered:"), (IMP)clipPasteEntered, "v@:@");
        class_addMethod(pasteCls, sel_registerName("mouseExited:"), (IMP)clipPasteExited, "v@:@");
        class_addMethod(pasteCls, sel_registerName("mouseDown:"), (IMP)clipPasteMouseDown, "v@:@");
        objc_registerClassPair(pasteCls);
    }
    for (int i = 0; i < 2; i++) {
        id button = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)(i ? pasteCls : CLS("NSButton")),
                                                                 sel_registerName("buttonWithTitle:target:action:"),
                                                                 STR(i ? "Paste" : "Clear"), clip.target, action);
        ONE(void, button, "setControlSize:", long, 1);
        ONE(void, button, "setFont:", id, font);
        if (i) {
            clip.pasteButton = button;
            ONE(void, button, "setBordered:", BOOL, NO);
            ONE(void, button, "setWantsLayer:", BOOL, YES);
            ONE(void, button, "setContentTintColor:", id, GET(CLS("NSColor"), "whiteColor"));
            ONE(void, button, "setFrame:", CGRect, CGRectMake(358, 4, 86, 24));
            id layer = GET(button, "layer");
            ONE(void, layer, "setCornerRadius:", double, 6.);
            ONE(void, layer, "setBorderWidth:", double, 1.);
            clipPasteHover = false;
            clipStylePasteButton(button, false, false);
        } else {
            ONE(void, button, "setBordered:", BOOL, NO);
            ONE(void, button, "setContentTintColor:", id, uiInkColor(.62));
            ONE(void, button, "setFrame:", CGRect, CGRectMake(300, 4, 54, 24));
        }
        ONE(void, bar, "addSubview:", id, button);
    }
}
