#pragma once

static void drawEffectControls(CGContextRef ctx, enum Tool tool) {
    CGRect panel = effectRect(tool);
    double x = panel.origin.x, y = panel.origin.y;
    bool spot = tool == Spotlight;
    uiInk(ctx, .95);
    if (!spot) {
        CFStringRef zoom = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d×"), lensZoom());
        label(ctx, zoom, CGRectMake(x + 44, y + 8, 32, 28), PopupFont, CenterLabel);
        CFRelease(zoom);
    }
    label(ctx, spot ? CFSTR("Dim") : CFSTR("Size"), CGRectMake(x + 116, y + 8, 42, 28), PopupFont, CenterLabel);
    double fraction = (lensDiameter() - LensMin) / fmax(1, lensLimit() - LensMin);
    drawPercent(ctx, effectControl(tool, EffectSlider), spot ? spotlightDim() : lround(clamp(fraction, 0, 1) * 100),
                spot);
}
static void createEffectButtons(enum Tool tool) {
    bool spot = tool == Spotlight;
    const char *symbols[] = {spot ? "rectangle" : "minus", spot ? "circle" : "plus", "trash"};
    const char *tips[] = {spot ? "Rectangular spotlight" : "Zoom out", spot ? "Circular spotlight" : "Zoom in",
                          "Delete"};
    CGRect panel = effectRect(tool);
    double divider = spot ? 96 : 116;
    setTint(imageView(editor.stylePanel, CGRectMake(divider, 11, 1, 22), NULL, 0), DividerTint);
    for (int i = 0; i < 3; i++) {
        CGRect box = effectControl(tool, i == 2 ? EffectDelete : EffectFirst + i);
        box = CGRectOffset(box, -panel.origin.x, -panel.origin.y);
        id view = editor.effectButtons[i] =
            imageView(editor.stylePanel, CGRectInset(box, 2, 1), tips[i], PopupTileRadius);
        ONE(void, view, "setImage:", id, toolSymbol(view, symbols[i], tips[i], PopupIcon));
        ONE(void, view, "setContentTintColor:", id, GET(CLS("NSColor"), i == 2 ? "systemRedColor" : "labelColor"));
    }
}
// Use the hit-test coordinates directly in the transparent foreground view.
static void drawStyleContent(id view, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    if (view != editor.styleContent || !editor.active)
        return;
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
    if (editor.panelEffect)
        drawEffectControls(ctx, editor.panelEffect);
    else if (editor.privacy)
        drawPrivacy(ctx);
    else if (editor.palette)
        drawPalette(ctx);
}
static void syncStylePanel(void) {
    enum Tool tool = styleTool();
    bool visible = editor.gesture != SelectArea && !CGRectIsEmpty(editor.crop);
    bool effect = visible && effectTool(tool) && !editor.cropping && !editor.shapes && !editor.palette &&
                  !editor.privacy && !editor.markers && !editor.strokeMenu && !editor.draft && !lockedSelection();
    enum Tool next = effect ? tool : Grip;
    if (next != editor.panelEffect || !visible || (!effect && !editor.palette && !editor.privacy)) {
        MSG(void, editor.stylePanel, "removeFromSuperview");
        editor.stylePanel = editor.styleContent = NULL;
        editor.panelEffect = next;
        if (!visible || (!effect && !editor.palette && !editor.privacy))
            return;
    }
    CGRect frame = effect ? effectRect(tool) : editor.privacy ? privacyRect() : paletteRect();
    if (!editor.stylePanel) {
        static Class contentClass;
        if (!contentClass) {
            contentClass = objc_allocateClassPair(CLS("NSView"), "OrbitStyleContent", 0);
            class_addMethod(contentClass, sel_registerName("drawRect:"), (IMP)drawStyleContent,
                            "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
            objc_registerClassPair(contentClass);
        }
        editor.stylePanel = popupPanel(editor.active->view, frame);
        editor.styleContent =
            ONE(id, GET(contentClass, "alloc"), "initWithFrame:", CGRect, rect(editor.stylePanel, "bounds"));
        ONE(void, editor.stylePanel, "addSubview:", id, editor.styleContent);
        MSG(void, editor.styleContent, "release");
        if (effect)
            createEffectButtons(tool);
    } else if (!CGRectEqualToRect(rect(editor.stylePanel, "frame"), frame)) {
        ONE(void, editor.stylePanel, "setFrame:", CGRect, frame);
        ONE(void, editor.styleContent, "setFrame:", CGRect, rect(editor.stylePanel, "bounds"));
    }
    if (effect) {
        ONE(void, editor.effectButtons[2], "setHidden:", BOOL, !editor.drawing.selected);
        for (int i = 0; i < 2; i++) {
            bool disabled = tool == Magnifier && lensZoom() == (i ? ZoomMax : 1);
            ONE(void, editor.effectButtons[i], "setAlphaValue:", double, disabled ? .35 : 1);
            updateTint(EffectFirst + i);
        }
    }
    if (!CGRectEqualToRect(rect(editor.styleContent, "bounds"), frame))
        ONE(void, editor.styleContent, "setBounds:", CGRect, frame);
    ONE(void, editor.styleContent, "setNeedsDisplay:", BOOL, YES);
}
