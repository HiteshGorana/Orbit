#pragma once

static void duplicateSelection(Mark *mark) {
    Shape copy = mark->shape;
    CGRect bounds = copy.tool == Arrow ? arrowBody(copy) : textBounds(copy);
    CGPoint delta = {CGRectGetMaxX(bounds) + 12 <= CGRectGetMaxX(editor.crop) ? 12 : -12,
                     CGRectGetMinY(bounds) - 12 >= CGRectGetMinY(editor.crop) ? -12 : 12};
    CGRect moved = moveBox(bounds, delta, editor.crop);
    copy.box = CGRectOffset(copy.box, moved.origin.x - bounds.origin.x, moved.origin.y - bounds.origin.y);
    // Completed paths are immutable. Transforms live on the individual mark.
    CGPathRetain(copy.path);
    CGPathRetain(copy.erased);
    if (copy.text)
        CFRetain(copy.text);
    if (copy.tool == Number) {
        copy.sequence = editor.sequence;
        copy.sequenceStart = editor.startNumber ? editor.startNumber : 1;
        copy.overrideNumber = 0;
        copy.number = nextMarker();
    }
    editor.drawing.selected = addMark(&editor.drawing, copy);
    if (isRedaction(copy))
        releaseEffects(editor.active);
}
static void rotateSelection(Mark *mark) {
    Shape s = mark->shape;
    CGRect bounds;
    if (s.tool == Arrow || (s.tool == Line && !s.angle) || measuring(s)) {
        CGPoint a, b;
        arrowEnds(s, &a, &b);
        CGAffineTransform turn = textRotation(s.box, -M_PI_2);
        setArrowEnds(&s, CGPointApplyAffineTransform(a, turn), CGPointApplyAffineTransform(b, turn));
        bounds = arrowBody(s);
    } else if (s.tool == Pixelate) {
        // Keep privacy regions axis aligned, including the final redaction pass.
        double w = s.box.size.height, h = s.box.size.width;
        bounds = s.box = CGRectMake(CGRectGetMidX(s.box) - w / 2, CGRectGetMidY(s.box) - h / 2, w, h);
    } else {
        s.angle = remainder(s.angle - M_PI_2, 2 * M_PI);
        bounds = textBounds(s);
    }
    if (bounds.size.width > editor.crop.size.width + .001 || bounds.size.height > editor.crop.size.height + .001)
        return;
    CGRect moved = moveBox(bounds, CGPointZero, editor.crop);
    s.box = CGRectOffset(s.box, moved.origin.x - bounds.origin.x, moved.origin.y - bounds.origin.y);
    revise(&editor.drawing, mark);
    mark->shape = s;
    if (isRedaction(s))
        releaseEffects(editor.active);
}
static void selectionAction(int button) {
    Mark *mark = editor.drawing.selected;
    if (!mark || (mark->shape.locked && button != EditLock))
        return;
    editor.layers = button == EditLayers && !editor.layers;
    if (button == EditStyle) {
        if (mark->shape.tool == Pixelate) {
            showPrivacy(true);
            return;
        }
        editor.palette = true;
    } else if (button == EditDuplicate)
        duplicateSelection(mark);
    else if (button == EditRotate)
        rotateSelection(mark);
    else if (button >= LayerItem)
        reorder(&editor.drawing, button - LayerItem);
    else if (button == EditLock) {
        revise(&editor.drawing, mark);
        mark->shape.locked = !mark->shape.locked;
    } else if (button == EditDelete) {
        if (isRedaction(mark->shape))
            releaseEffects(editor.active);
        revise(&editor.drawing, mark);
        releaseShape(mark->shape);
        mark->shape = (Shape){0};
        editor.drawing.selected = NULL;
        editor.strokeMenu = Grip;
        editor.markers = editor.privacy = editor.shapes = editor.palette = false;
        nextMarker();
    }
    redraw(editor.active);
}
static CGRect effectSquare(CGRect box, double diameter) {
    CGRect square =
        CGRectMake(CGRectGetMidX(box) - diameter / 2, CGRectGetMidY(box) - diameter / 2, diameter, diameter);
    return moveBox(square, CGPointZero, editor.crop);
}
static void effectAction(int button, double x) {
    enum Tool tool = editor.panelEffect;
    Mark *mark = editor.drawing.selected;
    if (!tool || lockedSelection())
        return;
    if (button == EffectDelete) {
        selectionAction(EditDelete);
        return;
    }
    CGRect track = effectControl(tool, EffectSlider);
    double fraction = clamp((x - track.origin.x) / track.size.width, 0, 1);
    if (button == EffectSlider)
        editor.gesture = AdjustEffect;
    if (tool == Spotlight && button == EffectSlider) {
        int dim = lround(fraction * 100);
        if (dim == spotlightDim())
            return;
        editor.dim = dim + 1;
        // One shared backdrop, with all affected marks in a single undo step.
        Change *group = NULL;
        for (Mark *m = editor.drawing.first; m; m = m->next) {
            if (m->shape.tool != Spotlight)
                continue;
            if (!editor.changed) {
                revise(&editor.drawing, m);
                if (!group)
                    group = editor.drawing.undo;
                editor.drawing.undo->group = group;
            }
            m->shape.dim = dim;
        }
        editor.changed = true;
        invalidate(editor.active, editor.crop);
    } else if (tool == Spotlight) {
        editor.circular = button == EffectSecond;
        if (mark && mark->shape.circular != editor.circular) {
            revise(&editor.drawing, mark);
            mark->shape.circular = editor.circular;
            if (editor.circular) {
                CGSize size = mark->shape.box.size;
                mark->shape.box = effectSquare(mark->shape.box, fmin(size.width, size.height));
            }
            invalidate(editor.active, editor.crop);
        }
    } else if (button == EffectSlider) {
        double min = fmin(LensMin, lensLimit());
        double d = fmin(lensLimit(), round(min + fraction * (lensLimit() - min)));
        if (d == lensDiameter())
            return;
        editor.lensSize = d;
        if (mark) {
            if (!editor.changed)
                revise(&editor.drawing, mark);
            editor.changed = true;
            CGRect old = mark->shape.box;
            mark->shape.box = effectSquare(old, d);
            invalidate(editor.active, CGRectUnion(old, mark->shape.box));
        }
    } else {
        int zoom = lensZoom() + (button == EffectFirst ? -1 : 1);
        if (zoom < 1 || zoom > ZoomMax)
            return;
        editor.zoom = zoom;
        if (mark) {
            revise(&editor.drawing, mark);
            mark->shape.zoom = zoom;
            invalidate(editor.active, mark->shape.box);
        }
    }
    syncStylePanel();
}
static void adjustEraser(double x) {
    double fraction = clamp((x - strokeMenuRect().origin.x - 52) / 80, 0, 1);
    eraserPrefs.size = EraserMin + (int)round(fraction * (EraserMax - EraserMin));
    ONE(void, editor.eraserSlider, "setDoubleValue:", double, eraserPrefs.size);
}
static void cropAction(int button) {
    editor.choosingRatio = button == CropRatio && !editor.choosingRatio;
    if (button == CropApply || button == CropCancel || button == Crop) {
        if (button == CropApply)
            recordCrop(&editor.drawing, editor.cropStart, editor.crop);
        else
            editor.crop = editor.cropStart;
        editor.cropping = false;
    } else if (button != CropRatio) {
        editor.ratio = button == CropReset ? 0 : button - RatioFirst;
        if (button == CropReset)
            editor.ratioBase = editor.crop = editor.cropStart;
        double ratio = cropRatio(editor.ratio, editor.cropStart);
        if (ratio) {
            CGRect fitted = fitCrop(editor.ratioBase, ratio);
            if (CGRectIsNull(fitted))
                editor.ratio = 0;
            else
                editor.crop = fitted;
        }
        ONE(void, editor.ratioLabel, "setStringValue:", id, STR(cropPresets[editor.ratio].label));
    }
    if (!editor.placed)
        placeBar();
    redraw(editor.active);
}
