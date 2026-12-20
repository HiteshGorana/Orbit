#pragma once

static bool sharedColorTool(enum Tool tool) {
    return tool == Grip || (tool >= Pencil && tool <= Text && tool != Highlight) || tool == Number;
}
static void applyStyle(int button, double x) {
    if (lockedSelection() || button == Panel)
        return;
    Mark *mark = editor.drawing.selected;
    if (button == StyleStandard || button == StyleSketch) {
        bool sketch = button == StyleSketch;
        if (!mark)
            sketchPref = sketch;
        else if (sketchableShape(mark->shape) && mark->shape.sketch != sketch) {
            revise(&editor.drawing, mark);
            if (!mark->shape.seed)
                mark->shape.seed = ++editor.sketchSeed;
            CGRect beforeBounds = markBounds(mark->shape);
            mark->shape.sketch = sketch;
            releaseSketchCache(&mark->sketchCache);
            invalidate(editor.active, CGRectUnion(beforeBounds, markBounds(mark->shape)));
        }
        syncToolbar();
        return;
    }
    if (button >= FillButton && button < FillButton + FillCount) {
        enum FillStyle fill = (enum FillStyle)(button - FillButton);
        if (!mark)
            fillPref = (unsigned char)fill;
        else if (fillable(mark->shape.tool) && mark->shape.fill != fill) {
            revise(&editor.drawing, mark);
            if (!mark->shape.seed)
                mark->shape.seed = ++editor.sketchSeed;
            CGRect beforeBounds = markBounds(mark->shape);
            mark->shape.fill = fill;
            releaseSketchCache(&mark->sketchCache);
            invalidate(editor.active, CGRectUnion(beforeBounds, markBounds(mark->shape)));
        }
        syncToolbar();
        return;
    }
    enum Tool tool = styleTool();
    InkStyle before = currentStyle(), style = before;
    if (tool == Pixelate || effectTool(tool))
        return;
    if (button == Slider) {
        CGRect track = controlRect(Slider);
        style.opacity = (int)clamp(round(100 * (x - track.origin.x) / track.size.width), 1, 100);
    } else if (button >= StrokeButton) {
        if (tool > Highlight)
            return;
        style.width = button - StrokeButton;
    } else {
        style.color = button - ButtonCount;
    }
    if (!mark && button < StrokeButton && sharedColorTool(tool)) {
        for (int t = Grip; t <= Number; t++) {
            if (!sharedColorTool((enum Tool)t))
                continue;
            InkStyle s = styles[t].opacity ? styles[t] : (InkStyle){0, 1, 100};
            s.color = style.color;
            styles[t] = s;
        }
    } else {
        styles[tool] = style;
    }
    if (before.color == style.color && before.width == style.width && before.opacity == style.opacity)
        return;
    if (mark) {
        if (button != Slider || !editor.changed)
            revise(&editor.drawing, mark);
        editor.changed = true;
        CGRect beforeBounds = markBounds(mark->shape);
        mark->shape.style = style;
        invalidate(editor.active, CGRectUnion(beforeBounds, markBounds(mark->shape)));
    }
    syncToolbar();
}
static double markerDiameter(int index) {
    const double sizes[] = {24, 32, 44};
    return fmin(sizes[index], fmin(editor.crop.size.width, editor.crop.size.height));
}
static void markerAction(int button) {
    Mark *mark = editor.drawing.selected;
    if (button == MarkerStart) {
        editNumber(NULL);
        return;
    }
    if (button == MarkerReset) {
        startSequence(1);
        editor.drawing.selected = NULL;
    } else if (button < MarkerSize) {
        markerPrefs.style = button - MarkerIcon;
        if (mark && mark->shape.markerStyle != markerPrefs.style) {
            revise(&editor.drawing, mark);
            mark->shape.markerStyle = markerPrefs.style;
        }
    } else {
        markerPrefs.size = button - MarkerSize;
        double d = markerDiameter(markerPrefs.size);
        if (mark && mark->shape.box.size.width != d) {
            revise(&editor.drawing, mark);
            CGRect box = mark->shape.box;
            double inset = (box.size.width - d) / 2;
            mark->shape.box = moveBox(CGRectInset(box, inset, inset), CGPointZero, editor.crop);
        }
    }
    redraw(editor.active);
}
static void showStrokeMenu(enum Tool tool, bool show) {
    editor.strokeMenu = show ? tool : Grip;
    editor.markers = editor.privacy = editor.shapes = editor.palette = false;
    if (!show || lockedSelection() || styleTool() != tool)
        editor.drawing.selected = NULL;
    if (tool != Eraser && !styles[tool].opacity && styles[Grip].opacity)
        styles[tool] = styles[Grip];
    editor.tool = editor.strokeMenu;
    redraw(editor.active);
}
static void showMarkers(bool show) {
    editor.strokeMenu = Grip;
    editor.markers = show;
    editor.privacy = editor.shapes = editor.palette = false;
    if (!show || lockedSelection() || styleTool() != Number)
        editor.drawing.selected = NULL;
    editor.tool = show ? Number : Grip;
    redraw(editor.active);
}
static void showPrivacy(bool show) {
    editor.strokeMenu = Grip;
    editor.privacy = show;
    editor.markers = editor.shapes = editor.palette = false;
    if (!show || lockedSelection() || styleTool() != Pixelate)
        editor.drawing.selected = NULL;
    editor.tool = show ? Pixelate : Grip;
    redraw(editor.active);
}
static void privacyAction(int button, double x) {
    Privacy before = currentPrivacy(), effect = before;
    if (button == Strength) {
        CGRect track = privacyControl(Strength);
        editor.gesture = AdjustStrength;
        effect.strength = (int)clamp(round(100 * (x - track.origin.x) / track.size.width), 1, 100);
    } else {
        enum PrivacyMode mode = button - PrivacyIcon;
        if (mode != before.mode)
            effect = privacyDefault(mode);
        editor.privacy = false;
    }
    privacyPrefs.mode = effect.mode;
    if (effect.mode != Redact)
        privacyPrefs.strength[effect.mode] = effect.strength;
    Mark *mark = editor.drawing.selected;
    if (mark && (effect.mode != before.mode || effect.strength != before.strength)) {
        if (button != Strength || !editor.changed)
            revise(&editor.drawing, mark);
        editor.changed = true;
        if (before.mode == Redact || effect.mode == Redact)
            releaseEffects(editor.active);
        mark->shape.privacy = effect;
        invalidate(editor.active, mark->shape.box);
    }
    if (button == Strength) {
        syncToolbar();
    } else
        redraw(editor.active);
}
