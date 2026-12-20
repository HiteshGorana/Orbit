#pragma once

static int nextMarker(void) {
    return renumber(&editor.drawing, editor.sequence, editor.startNumber ? editor.startNumber : 1);
}
static id numberField(id parent, CGRect frame) {
    id field = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, field, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, field, "setBezelStyle:", long, 1);
    ONE(void, field, "setAlignment:", long, 1);
    ONE(void, parent, "addSubview:", id, field);
    MSG(void, field, "release");
    return field;
}
static id markerSymbol(CGRect frame, const char *symbol, const char *tip) {
    id view = imageView(editor.markerPanel, frame, tip, PopupTileRadius);
    ONE(void, view, "setImage:", id, toolSymbol(view, symbol, tip, PopupIcon));
    ONE(void, view, "setContentTintColor:", id, GET(CLS("NSColor"), "secondaryLabelColor"));
    return view;
}
static void updateTint(int button);
static void syncMarkers(void) {
    if (!editor.markers) {
        if (editor.markerPanel) {
            MSG(void, editor.markerPanel, "removeFromSuperview");
            editor.markerPanel = editor.startField = NULL;
        }
        return;
    }
    if (!editor.markerPanel) {
        id panel = editor.markerPanel = popupPanel(editor.active->view, markerRect());
        const char *tips[] = {"Filled circle", "Outlined circle", "Rounded square", "Number only"};
        for (int i = 0; i < 4; i++) {
            id view = imageView(panel, markerControl(MarkerIcon + i), tips[i], PopupTileRadius);
            editor.markerIcons[i] = view;
            Shape sample = {.tool = Number, .number = 1, .markerStyle = i, .style = currentStyle()};
            id image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
                (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(24, 24), NO,
                ^BOOL(CGRect bounds) {
                  Shape icon = sample;
                  icon.box = bounds;
                  drawMarker(MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext"), NULL,
                             icon);
                  return YES;
                });
            ONE(void, view, "setImage:", id, image);
        }
        setTint(imageView(panel, CGRectMake(MarkerPad, 58, MarkerWidth - 2 * MarkerPad, 1), NULL, 0), DividerTint);
        setTint(imageView(panel, CGRectMake((SizeEnd + StartX - 1) / 2.0, 20, 1, 18), NULL, 0), DividerTint);
        CGRect sizes = CGRectUnion(markerControl(MarkerSize), markerControl(MarkerSize + 2));
        id segments = ONE(id, GET(CLS("NSSegmentedControl"), "alloc"), "initWithFrame:", CGRect, sizes);
        ONE(void, segments, "setSegmentCount:", long, 3);
        ONE(void, segments, "setSelectedSegmentBezelColor:", id, activeSelectionColor());
        for (long i = 0; i < 3; i++) {
            const char *names[] = {"S", "M", "L"};
            ((void (*)(id, SEL, id, long))objc_msgSend)(segments, sel_registerName("setLabel:forSegment:"),
                                                        STR(names[i]), i);
        }
        ONE(void, segments, "setToolTip:", id, STR("Marker size"));
        ONE(void, panel, "addSubview:", id, segments);
        editor.segments = segments;
        MSG(void, segments, "release");
        editor.startField = numberField(panel, markerControl(MarkerStart));
        ONE(void, editor.startField, "setToolTip:", id, STR("Start a new sequence at this number"));
        editor.resetButton = markerSymbol(markerControl(MarkerReset), "arrow.counterclockwise", "Restart at 1");
    }
    Mark *selected = editor.drawing.selected;
    bool editing = selected && selected->shape.tool == Number;
    for (int i = 0; i < 4; i++)
        updateTint(MarkerIcon + i);
    updateTint(MarkerReset);
    double d = editing ? selected->shape.box.size.width : 0;
    ONE(void, editor.segments, "setSelectedSegment:", long, editing ? (d < 28 ? 0 : d < 38 ? 1 : 2) : markerPrefs.size);
    if (!editor.editingStart)
        ONE(void, editor.startField, "setIntValue:", int, nextMarker());
}
static void eraserLabel(id panel, CGRect frame, const char *title) {
    id label = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(title));
    ONE(void, label, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, PopupFont));
    ONE(void, label, "setAlignment:", long, 1);
    ONE(void, label, "setFrame:", CGRect, frame);
    ONE(void, panel, "addSubview:", id, label);
}
static void createEraserPanel(CGRect panel) {
    for (int i = 0; i < 2; i++) {
        CGRect box = CGRectOffset(strokeChoice(i), -panel.origin.x, -panel.origin.y);
        const char *name = i ? "Stroke" : "Object";
        id tile = imageView(editor.strokePanel, box, name, PopupTileRadius);
        editor.strokeIcons[i] = tile;
        id icon = imageView(tile, CGRectMake(16, 23, 32, 26), name, 0);
        ONE(void, icon, "setImage:", id, toolSymbol(icon, i ? "paintbrush" : "eraser", name, PopupIcon));
        ONE(void, icon, "setContentTintColor:", id, GET(CLS("NSColor"), "labelColor"));
        eraserLabel(tile, CGRectMake(0, 4, 64, 17), name);
    }
    eraserLabel(editor.strokePanel, CGRectMake(7, 10, 34, 17), "Size");
    id slider = ONE(id, GET(CLS("NSSlider"), "alloc"), "initWithFrame:", CGRect, CGRectMake(44, 7, 96, 22));
    ONE(void, slider, "setMinValue:", double, EraserMin);
    ONE(void, slider, "setMaxValue:", double, EraserMax);
    ONE(void, slider, "setDoubleValue:", double, eraserPrefs.size);
    ONE(void, slider, "setToolTip:", id, STR("Eraser diameter"));
    ONE(void, editor.strokePanel, "addSubview:", id, slider);
    MSG(void, slider, "release");
    editor.eraserSlider = slider;
}
static void syncStrokeMenu(void) {
    bool visible = editor.strokeMenu && editor.gesture != SelectArea && !CGRectIsEmpty(editor.crop);
    if (editor.strokePanel && (!visible || editor.displayedMenu != editor.strokeMenu)) {
        MSG(void, editor.strokePanel, "removeFromSuperview");
        editor.strokePanel = editor.eraserSlider = NULL;
    }
    if (!visible)
        return;
    bool create = !editor.strokePanel;
    CGRect panel = strokeMenuRect();
    if (create) {
        editor.strokePanel = popupPanel(editor.active->view, panel);
        editor.displayedMenu = editor.strokeMenu;
        if (editor.strokeMenu == Eraser)
            createEraserPanel(panel);
    }
    if (create && editor.strokeMenu != Eraser) {
        bool pencil = editor.strokeMenu == Pencil;
        const char *penTips[] = {"Freehand", "Brush", "Dashed", "Dotted", "Measure pixels"};
        const char *tips[] = {"Filled", "Open", "Double-headed", "Dashed", "Curved", "Elbow"};
        for (int i = 0; i < strokeCount(); i++) {
            CGRect frame = CGRectOffset(strokeChoice(i), -panel.origin.x, -panel.origin.y);
            id view =
                imageView(editor.strokePanel, CGRectInset(frame, 2, 1), pencil ? penTips[i] : tips[i], PopupTileRadius);
            editor.strokeIcons[i] = view;
            Shape icon = {.tool = Arrow, .arrowStyle = i, .bend = 6};
            setArrowEnds(&icon, CGPointMake(2, i == ElbowArrow ? 5 : 11), CGPointMake(28, i == ElbowArrow ? 16 : 11));
            id image = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
                (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(30, 24), NO,
                ^BOOL(CGRect bounds) {
                  (void)bounds;
                  CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
                  CGContextSetGrayFillColor(ctx, 0, 1);
                  CGContextSetGrayStrokeColor(ctx, 0, 1);
                  if (!pencil)
                      drawArrow(ctx, icon, 1.4);
                  else {
                      penPattern(ctx, i, 1.4);
                      if (i == MeasurePixels) {
                          CGContextTranslateCTM(ctx, 2, 12);
                          measurementTicks(ctx, 26, 3);
                          CGContextMoveToPoint(ctx, 0, 0);
                          CGContextAddLineToPoint(ctx, 26, 0);
                      } else {
                          CGContextMoveToPoint(ctx, 2, 6);
                          CGContextAddCurveToPoint(ctx, 14, 32, 16, -8, 28, 18);
                      }
                      CGContextStrokePath(ctx);
                  }
                  return YES;
                });
            ONE(void, image, "setTemplate:", BOOL, YES);
            ONE(void, view, "setContentTintColor:", id, GET(CLS("NSColor"), "labelColor"));
            ONE(void, view, "setImage:", id, image);
        }
    }
    for (int i = 0; i < strokeCount(); i++)
        updateTint(StrokeIcon + i);
}
