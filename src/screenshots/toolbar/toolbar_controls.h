#pragma once

static CGRect buttonRect(int tool) { return toolbarButton(editor.bar, tool); }
enum {
    StrokeButton = ButtonCount + ColorCount,
    Slider = StrokeButton + 3,
    StyleStandard,
    StyleSketch,
    FillButton,
    Panel = FillButton + FillCount,
    Shapes,
    MarkerIcon,
    MarkerSize = MarkerIcon + 4,
    MarkerStart = MarkerSize + 3,
    MarkerReset,
    PrivacyIcon,
    Strength = PrivacyIcon + 3,
    StrokeIcon,
    EditStyle = StrokeIcon + ArrowCount,
    EditDuplicate,
    EditRotate,
    EditLayers,
    EditLock,
    EditDelete,
    LayerItem,
    EraserSize = LayerItem + LayerCount,
    FontChoice,
    SizeChoice,
    BoldChoice,
    ItalicChoice,
    MoreChoice,
    CropRatio,
    CropReset,
    CropApply,
    CropCancel,
    RatioFirst,
    RatioEnd = RatioFirst + RatioCount,
    EffectFirst,
    EffectSecond,
    EffectSlider,
    EffectDelete
};
static Privacy privacyDefault(enum PrivacyMode mode) {
    return (Privacy){mode, mode == Redact ? 0 : privacyPrefs.strength[mode]};
}
static Privacy currentPrivacy(void) {
    Mark *mark = editor.drawing.selected;
    return mark && mark->shape.tool == Pixelate ? mark->shape.privacy : privacyDefault(privacyPrefs.mode);
}
enum { PopupGap = 8, PopupHeight = 44, PopupTileRadius = 8, PopupIcon = 16, PopupFont = 13 };
static CGRect anchoredPanel(int tool, double width, double height) {
    return toolbarPanel(editor.active->bounds, editor.bar, editor.crop, tool, width, height, PopupGap);
}
enum { LensMin = 24, LensMax = 400, ZoomMax = 8 };
static double lensLimit(void) { return fmin(LensMax, fmin(editor.crop.size.width, editor.crop.size.height)); }
static double lensDiameter(void) {
    Mark *m = editor.drawing.selected;
    if (m && m->shape.tool == Magnifier)
        return m->shape.box.size.width;
    return fmin(lensLimit(), editor.lensSize ? editor.lensSize : 144);
}
static int lensZoom(void) {
    Mark *m = editor.drawing.selected;
    return m && m->shape.tool == Magnifier ? m->shape.zoom : editor.zoom ? editor.zoom : 2;
}
static int spotlightDim(void) {
    for (Mark *m = editor.drawing.first; m; m = m->next)
        if (m->shape.tool == Spotlight)
            return m->shape.dim;
    return editor.dim ? editor.dim - 1 : 65;
}
static CGRect effectRect(enum Tool tool) {
    return anchoredPanel(tool, editor.drawing.selected ? 344 : 304, PopupHeight);
}
static CGRect effectControl(enum Tool tool, int button) {
    CGRect frame = effectRect(tool);
    double x = frame.origin.x, y = frame.origin.y;
    if (button == EffectSlider)
        return CGRectMake(x + 164, y + 8, tool == Spotlight ? 84 : 120, 28);
    double offset = button == EffectDelete ? 300 : button == EffectFirst ? 4 : tool == Spotlight ? 44 : 76;
    return CGRectMake(x + offset, y + 4, 40, 36);
}
static CGRect privacyRect(void) {
    return anchoredPanel(Pixelate, 248, currentPrivacy().mode == Redact ? PopupHeight : 88);
}
static CGRect privacyControl(int button) {
    CGRect panel = privacyRect();
    if (button == Strength)
        return CGRectMake(panel.origin.x + 84, panel.origin.y + 8, 104, 28);
    return CGRectMake(panel.origin.x + 4 + (button - PrivacyIcon) * 80, CGRectGetMaxY(panel) - 40, 80, 36);
}
enum {
    MarkerPad = 12,
    SegmentWidth = 38,
    StartWidth = 42,
    ResetWidth = 34,
    SizeEnd = MarkerPad + 3 * SegmentWidth,
    StartX = SizeEnd + 16,
    ResetX = StartX + StartWidth + 8,
    MarkerWidth = ResetX + ResetWidth + MarkerPad,
    MarkerHeight = 122
};

static CGRect markerRect(void) { return anchoredPanel(Number, MarkerWidth, MarkerHeight); }
static CGRect markerControl(int button) {
    if (button < MarkerSize) {
        double step = (MarkerWidth - 2 * MarkerPad - 39) / 3.0;
        return CGRectMake(MarkerPad + round((button - MarkerIcon) * step), MarkerHeight - MarkerPad - 39, 39, 39);
    }
    if (button < MarkerStart)
        return CGRectMake(MarkerPad + (button - MarkerSize) * SegmentWidth, 15, SegmentWidth, 28);
    if (button == MarkerStart)
        return CGRectMake(StartX, 17, StartWidth, 25);
    return CGRectMake(ResetX, MarkerPad, ResetWidth, ResetWidth);
}

// Extend compact controls into unused space to retain their clickable area.
static CGRect markerHitRect(int button) {
    CGRect frame = markerControl(button);
    if (button == MarkerStart)
        return CGRectInset(frame, -6, -4);
    if (button >= MarkerSize && button < MarkerStart)
        return CGRectInset(frame, 0, -4);
    return frame;
}

static CGRect choicePanel(enum Tool anchor, int count) { return anchoredPanel(anchor, 8 + count * 40, PopupHeight); }
static CGRect formatRect(void) { return choicePanel(Text, 7); }
static CGRect formatChoice(int button) {
    static const int edges[] = {4, 100, 164, 204, 244, 284};
    CGRect panel = formatRect();
    int i = button - FontChoice;
    return CGRectMake(panel.origin.x + edges[i], panel.origin.y + 4, edges[i + 1] - edges[i], 36);
}
static CGRect shapeRect(void) { return choicePanel(Box, Star - Box + 1); }
static int strokeCount(void) {
    return editor.strokeMenu == Eraser ? 2 : editor.strokeMenu == Pencil ? PencilCount : ArrowCount;
}
static CGRect strokeMenuRect(void) {
    if (editor.strokeMenu == Eraser)
        return anchoredPanel(Eraser, 148, 98);
    return choicePanel(editor.strokeMenu, strokeCount());
}
static CGRect strokeChoice(int index) {
    CGRect panel = strokeMenuRect();
    if (editor.strokeMenu == Eraser)
        return CGRectMake(panel.origin.x + 8 + index * 68, panel.origin.y + 36, 64, 54);
    return CGRectMake(panel.origin.x + 4 + index * 40, panel.origin.y + 4, 40, 36);
}
static CGRect shapeChoice(int tool) {
    CGRect panel = shapeRect();
    return CGRectMake(panel.origin.x + 4 + (tool - Box) * 40, panel.origin.y + 4, 40, 36);
}
static bool showFill(void) { return fillable(styleTool()); }
static CGRect paletteRect(void) { return anchoredPanel(Color, 300, showFill() ? 228 : 184); }
static CGRect controlRect(int i) {
    CGRect box = paletteRect();
    double x = box.origin.x, y = box.origin.y, extra = showFill() ? 44 : 0;
    if (i < StrokeButton)
        return CGRectMake(x + 14 + (i - ButtonCount) * 34, y + 141 + extra, 34, 34);
    if (i < Slider)
        return CGRectMake(x + 80 + (i - StrokeButton) * 70, y + 93 + extra, 62, 34);
    if (i == Slider)
        return CGRectMake(x + 80, y + 52 + extra, 160, 28);
    if (i <= StyleSketch)
        return CGRectMake(x + 80 + (i - StyleStandard) * 106, y + 7 + extra, 100, 30);
    return CGRectMake(x + 80 + (i - FillButton) * 53, y + 7, 46, 30);
}
static bool lockedSelection(void) { return editor.drawing.selected && editor.drawing.selected->shape.locked; }
static bool showContext(void) {
    return editor.drawing.selected && !effectTool(styleTool()) && !editor.field && !editor.draft &&
           editor.gesture == Idle && !editor.palette && !editor.shapes && !editor.markers && !editor.strokeMenu &&
           !editor.privacy;
}
static CGRect floatingRect(CGRect anchor, double width, double height, double gap) {
    return floatingPanel(editor.active->bounds, editor.bar, anchor, width, height, gap);
}
static bool canRotate(Shape s) { return s.tool == Text || s.path || (s.tool >= Box && s.tool <= Star); }
// Prefer the top edge in local coordinates. Try the other edges when clipped.
static CGPoint rotationGrip(Shape s, Surface *screen, CGPoint *base) {
    CGRect frame = selectionFrame(s, screen->scale);
    CGAffineTransform t = textRotation(s.box, s.angle);
    const int edges[] = {3, 7, 5, 1};
    for (int i = 0; i < 4; i++) {
        CGPoint knob = CGPointApplyAffineTransform(handle(CGRectInset(frame, -24, -24), edges[i]), t);
        if (CGRectContainsPoint(CGRectInset(screen->bounds, 10, 10), knob) &&
            !CGRectContainsPoint(CGRectInset(editor.bar, -10, -10), knob)) {
            if (base)
                *base = CGPointApplyAffineTransform(handle(frame, edges[i]), t);
            return knob;
        }
    }
    // A full-screen annotation has no room outside its frame.
    if (base)
        *base = CGPointApplyAffineTransform(handle(frame, 3), t);
    return CGPointApplyAffineTransform(CGPointMake(CGRectGetMidX(frame), CGRectGetMaxY(frame) - 24), t);
}
static CGRect contextRect(void) {
    Shape s = editor.drawing.selected->shape;
    CGRect anchor = s.tool == Arrow ? arrowBody(s) : s.angle ? textBounds(s) : s.box;
    if (canRotate(s) && !s.locked) {
        CGPoint knob = rotationGrip(s, editor.active, NULL);
        anchor = CGRectUnion(anchor, CGRectMake(knob.x - 8, knob.y - 8, 16, 16));
    }
    return floatingRect(anchor, 204, 32, measuring(s) ? 34 : 14);
}
static CGRect actionRect(int action) {
    int index = action - EditStyle;
    return CGRectMake(3 + index * 31 + (index > 0 ? 6 : 0) + (index == 5 ? 6 : 0), 0, 31, 32);
}
static CGRect layerRect(void) {
    CGRect anchor = contextRect();
    anchor.origin.x += CGRectGetMidX(actionRect(EditLayers)) - anchor.size.width / 2;
    return floatingRect(anchor, 184, 136, PopupGap);
}
static CGRect layerRow(int index) { return CGRectMake(4, 100 - index * 32, 176, 32); }
static CGRect cropControl(int button) {
    static const int edges[] = {4, 84, 124, 164, 204};
    static const int choices[] = {4, 52, 90, 128, 166, 214, 262, 332};
    bool ratio = button >= RatioFirst;
    int i = button - (ratio ? RatioFirst : CropRatio);
    const int *x = ratio ? choices : edges;
    return CGRectMake(x[i], 4, x[i + 1] - x[i], ratio ? 28 : 36);
}
static int buttonAt(CGPoint point) {
    if (editor.gesture == SelectArea || CGRectIsEmpty(editor.crop))
        return -1;
    if (editor.panelEffect && CGRectContainsPoint(effectRect(editor.panelEffect), point)) {
        for (int i = EffectFirst; i <= (editor.drawing.selected ? EffectDelete : EffectSlider); i++) {
            CGRect box = effectControl(editor.panelEffect, i);
            if (CGRectContainsPoint(CGRectInset(box, i == EffectSlider ? -6 : 0, 0), point))
                return i;
        }
        return Panel;
    }
    if (editor.cropping) {
        id panel = editor.ratioPanel;
        if (!panel || !CGRectContainsPoint(rect(panel, "frame"), point))
            panel = editor.cropPanel;
        if (panel && CGRectContainsPoint(rect(panel, "frame"), point)) {
            CGRect frame = rect(panel, "frame");
            bool ratio = panel == editor.ratioPanel;
            for (int i = ratio ? RatioFirst : CropRatio; i < (ratio ? RatioEnd : RatioFirst); i++)
                if (CGRectContainsPoint(CGRectOffset(cropControl(i), frame.origin.x, frame.origin.y), point))
                    return i;
            return Panel;
        }
    }
    if (editor.formatPanel && CGRectContainsPoint(formatRect(), point)) {
        for (int i = FontChoice; i <= MoreChoice; i++)
            if (CGRectContainsPoint(formatChoice(i), point))
                return i;
        return Panel;
    }
    if (editor.contextPanel && showContext()) {
        CGRect box = editor.layerPanel ? rect(editor.layerPanel, "frame") : CGRectZero;
        if (editor.layers && CGRectContainsPoint(box, point)) {
            for (int i = 0; i < LayerCount; i++)
                if (CGRectContainsPoint(CGRectOffset(layerRow(i), box.origin.x, box.origin.y), point))
                    return LayerItem + i;
            return Panel;
        }
        box = rect(editor.contextPanel, "frame");
        if (CGRectContainsPoint(box, point)) {
            for (int i = EditStyle; i <= EditDelete; i++)
                if (CGRectContainsPoint(CGRectOffset(actionRect(i), box.origin.x, box.origin.y), point))
                    return i;
            return Panel;
        }
    }
    if (editor.strokeMenu && CGRectContainsPoint(strokeMenuRect(), point)) {
        if (editor.strokeMenu == Eraser &&
            CGRectContainsPoint(
                CGRectOffset(CGRectMake(42, 4, 100, 28), strokeMenuRect().origin.x, strokeMenuRect().origin.y), point))
            return EraserSize;
        for (int i = 0; i < strokeCount(); i++)
            if (CGRectContainsPoint(strokeChoice(i), point))
                return StrokeIcon + i;
        return Panel;
    }
    if (editor.privacy && CGRectContainsPoint(privacyRect(), point)) {
        for (int i = PrivacyIcon; i < Strength; i++)
            if (CGRectContainsPoint(privacyControl(i), point))
                return i;
        if (currentPrivacy().mode != Redact && CGRectContainsPoint(CGRectInset(privacyControl(Strength), -6, 0), point))
            return Strength;
        return Panel;
    }
    if (editor.markers && CGRectContainsPoint(markerRect(), point)) {
        CGRect box = markerRect();
        CGPoint local = CGPointMake(point.x - box.origin.x, point.y - box.origin.y);
        for (int i = MarkerIcon; i <= MarkerReset; i++)
            if (CGRectContainsPoint(markerHitRect(i), local))
                return i;
        return Panel;
    }
    if (editor.shapes && CGRectContainsPoint(shapeRect(), point)) {
        for (int i = Box; i <= Star; i++)
            if (CGRectContainsPoint(shapeChoice(i), point))
                return i;
        return Panel;
    }
    if (editor.palette && CGRectContainsPoint(paletteRect(), point)) {
        int last = showFill() ? FillButton + FillCount - 1 : StyleSketch;
        for (int i = ButtonCount; i <= last; i++)
            if (CGRectContainsPoint(CGRectInset(controlRect(i), i == Slider ? -6 : 0, 0), point))
                return i;
        return Panel;
    }
    int tool = toolbarHit(editor.bar, point);
    return tool == Box ? Shapes : tool;
}
static void placeBar(void) { editor.bar = toolbarFrame(editor.active->bounds, editor.crop); }
