#pragma once

static void uiInk(CGContextRef ctx, double alpha) {
    CGColorRef cg = MSG(CGColorRef, uiInkColor(alpha), "CGColor");
    CGContextSetFillColorWithColor(ctx, cg);
    CGContextSetStrokeColorWithColor(ctx, cg);
}
static void panelFill(CGContextRef ctx, CGRect box, double radius) {
    id color = ONE(id, GET(CLS("NSColor"), "windowBackgroundColor"), "colorWithAlphaComponent:", double, .94);
    CGContextSetFillColorWithColor(ctx, MSG(CGColorRef, color, "CGColor"));
    rounded(ctx, box, radius);
}
static id makeGlass(id parent, CGRect frame, double radius, bool toolbar) {
    id panel = newGlassView(frame, UIPopover, WithinWindow, radius);
    ONE(void, parent, "addSubview:", id, panel);
    if (!toolbar)
        uiReveal(panel, .12);
    MSG(void, panel, "release");
    return panel;
}
static id popupPanel(id parent, CGRect frame) {
    // Single rows are capsules. Taller panels keep the same end curvature.
    return makeGlass(parent, frame, fmin(frame.size.height, PopupHeight) / 2, false);
}
// CALayer stores a static CGColor. Keep the tint role in the view's tag.
enum ToolTint { NoTint, HoverTint, ActiveTint, DividerTint };
static id activeSelectionColor(void) {
    return ONE(id, GET(CLS("NSColor"), "systemBlueColor"), "colorWithAlphaComponent:", double, .26);
}
static id popupTint(long tint) {
    id color = GET(CLS("NSColor"), "separatorColor");
    if (tint == ActiveTint)
        color = activeSelectionColor();
    else if (tint != DividerTint) {
        color = GET(CLS("NSColor"), "labelColor");
        color = ONE(id, color, "colorWithAlphaComponent:", double, .09);
    }
    return color;
}
static void applyTint(id view, long tint) {
    void (^apply)(void) = ^{
      ONE(void, GET(view, "layer"), "setBackgroundColor:", CGColorRef, MSG(CGColorRef, popupTint(tint), "CGColor"));
    };
    ONE(void, GET(view, "effectiveAppearance"), "performAsCurrentDrawingAppearance:", id, (id)apply);
}
static void toolAppearanceChanged(id view, SEL cmd) {
    struct objc_super parent = {view, CLS("NSImageView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&parent, cmd);
    long tint = MSG(long, view, "tag");
    if (tint > NoTint)
        applyTint(view, tint);
}
static void setTint(id view, long tint) {
    if (MSG(long, view, "tag") == tint)
        return;
    ONE(void, view, "setTag:", long, tint);
    if (tint)
        applyTint(view, tint);
    else
        ONE(void, GET(view, "layer"), "setBackgroundColor:", CGColorRef, NULL);
}
static id toolSymbol(id view, const char *symbol, const char *tip, double size) {
    id image = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR(symbol),
        STR(tip));
    id config = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), size, 0);
    ONE(void, view, "setSymbolConfiguration:", id, config);
    return image;
}
static void chooseFormat(id self, SEL cmd, id item);
static id imageView(id panel, CGRect frame, const char *tip, double radius) {
    static Class toolClass;
    if (!toolClass) {
        toolClass = objc_allocateClassPair(CLS("NSImageView"), "OrbitToolView", 0);
        class_addMethod(toolClass, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)toolAppearanceChanged,
                        "v@:");
        class_addMethod(toolClass, sel_registerName("chooseFormat:"), (IMP)chooseFormat, "v@:@");
        objc_registerClassPair(toolClass);
    }
    id view = ONE(id, GET(toolClass, "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, view, "setWantsLayer:", BOOL, YES);
    id layer = GET(view, "layer");
    if (tip)
        ONE(void, layer, "setCornerRadius:", double, radius);
    if (tip)
        ONE(void, view, "setToolTip:", id, STR(tip));
    ONE(void, panel, "addSubview:", id, view);
    MSG(void, view, "release");
    return view;
}
static id toolView(id panel, CGRect frame, int tool, bool group) {
    const char *symbol = group ? "square.on.circle" : tools[tool].symbol;
    const char *tip = group ? "Shapes  R · O · G · D · L · B · S" : tools[tool].tip;
    id view = imageView(panel, frame, tip, tool == Color ? 10 : PopupTileRadius);
    id image = NULL;
    if (tool == Grip) {
        image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(9, 15), NO,
            ^BOOL(CGRect bounds) {
              (void)bounds;
              CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
              CGContextSetGrayFillColor(ctx, 0, 1);
              for (int row = 0; row < 3; row++)
                  for (int col = 0; col < 2; col++)
                      CGContextFillEllipseInRect(ctx, CGRectMake(col * 6, row * 6, 3, 3));
              return YES;
            });
        ONE(void, image, "setTemplate:", BOOL, YES);
        ONE(void, image, "setAccessibilityDescription:", id, STR(tip));
    } else if (tool == SelectTool) {
        image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(18, 18), NO,
            ^BOOL(CGRect bounds) {
              (void)bounds;
              CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
              CGContextSetGrayStrokeColor(ctx, 0, 1);
              CGContextSetLineWidth(ctx, 1.5);
              CGContextSetLineJoin(ctx, kCGLineJoinRound);
              CGContextMoveToPoint(ctx, 1.5, 15.5);
              CGContextAddQuadCurveToPoint(ctx, 1, 17, 2.5, 16.5);
              CGContextAddLineToPoint(ctx, 16, 11);
              CGContextAddQuadCurveToPoint(ctx, 17.5, 10.3, 15.9, 9.8);
              CGContextAddLineToPoint(ctx, 9.5, 8.5);
              CGContextAddLineToPoint(ctx, 8.2, 2.1);
              CGContextAddQuadCurveToPoint(ctx, 7.7, .5, 7, 2);
              CGContextClosePath(ctx);
              CGContextStrokePath(ctx);
              return YES;
            });
        ONE(void, image, "setTemplate:", BOOL, YES);
        ONE(void, image, "setAccessibilityDescription:", id, STR(tip));
    } else if (tool == ScrollCapture && panel == editor.toolbar) {
        image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(16, 20), NO,
            ^BOOL(CGRect bounds) {
              CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
              CGContextSetGrayStrokeColor(ctx, 0, 1);
              CGContextSetLineWidth(ctx, 1.5);
              CGContextSetLineCap(ctx, kCGLineCapRound);
              CGContextSetLineJoin(ctx, kCGLineJoinRound);
              CGPathRef outline = CGPathCreateWithRoundedRect(CGRectInset(bounds, 1, 1), 3, 3, NULL);
              CGContextAddPath(ctx, outline);
              CGPathRelease(outline);
              const CGPoint arrow[] = {{5, 8}, {8, 5}, {11, 8}, {5, 12}, {8, 15}, {11, 12}};
              CGContextAddLines(ctx, arrow, 3);
              CGContextAddLines(ctx, arrow + 3, 3);
              CGContextMoveToPoint(ctx, 8, 5);
              CGContextAddLineToPoint(ctx, 8, 15);
              CGContextStrokePath(ctx);
              return YES;
            });
        ONE(void, image, "setTemplate:", BOOL, YES);
        ONE(void, image, "setAccessibilityDescription:", id, STR(tip));
    } else if (symbol) {
        // Compensate for the smaller optical bounds of open diagonal strokes.
        double size = tool == Close ? 15 : tool == Arrow || tool == Pencil ? 17 : 16;
        image = toolSymbol(view, symbol, tip, size);
    }
    if (image) {
        ONE(void, view, "setImage:", id, image);
        ONE(void, view, "setContentTintColor:", id, GET(CLS("NSColor"), "labelColor"));
    }
    return view;
}
static void tintButton(id view, bool active, bool hover) {
    setTint(view, active ? ActiveTint : hover ? HoverTint : NoTint);
}
