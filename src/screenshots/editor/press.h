#pragma once

static void resetStroke(Shape *stroke, CGPoint start) {
    CGPathRelease(stroke->path);
    stroke->path = CGPathCreateMutable();
    CGPathMoveToPoint(stroke->path, NULL, start.x, start.y);
}
static void newShape(CGPoint point) {
    Drawing *drawing = &editor.drawing;
    Shape s = {.tool = editor.tool, .box = {point, {0, 0}}, .style = currentStyle(), .seed = ++editor.sketchSeed};
    if (s.tool == Spotlight) {
        s.circular = editor.circular;
        s.dim = spotlightDim();
    } else if (s.tool == Magnifier) {
        s.zoom = lensZoom();
        s.box = effectSquare(s.box, lensDiameter());
    }
    if (s.tool == Pencil)
        s.pencilMode = pencilPref;
    if (s.tool == Arrow)
        s.arrowStyle = arrowPref;
    s.sketch = sketchableShape(s) && sketchPref != 0;
    s.fill = fillable(s.tool) ? (enum FillStyle)fillPref : FillNone;
    if (s.tool == Pixelate)
        s.privacy = privacyDefault(privacyPrefs.mode);
    if (s.tool == Text) {
        startText(point, NULL);
        return;
    }
    if (s.tool == Number) {
        s.sequence = editor.sequence;
        s.sequenceStart = editor.startNumber ? editor.startNumber : 1;
        s.number = nextMarker();
        s.markerStyle = markerPrefs.style;
        double d = markerDiameter(markerPrefs.size);
        s.box = moveBox(CGRectMake(point.x - d / 2, point.y - d / 2, d, d), CGPointZero, editor.crop);
    } else {
        editor.gesture = Draw;
        if ((s.tool == Pencil && !measuring(s)) || s.tool == Highlight) {
            editor.straight = false;
            editor.lastSample = point;
            resetStroke(&s, point);
            CGPathAddLineToPoint(s.path, NULL, point.x + .01, point.y + .01);
            s.box = CGPathGetPathBoundingBox(s.path);
        }
    }
    drawing->selected = addMark(drawing, s);
}
static void eraseTo(CGPoint point, bool click) {
    CGPoint start = editor.lastSample;
    if (!click && CGPointEqualToPoint(start, point))
        return;
    double radius = eraserPrefs.size / 2.;
    CGPathRef sweep = eraserSweep(start, point, radius);
    CGRect area = CGPathGetBoundingBox(sweep);
    Mark *target = click ? eraserTarget(sweep) : editor.drawing.first;
    bool markers = false, redaction = false;
    for (Mark *m = target; m; m = click ? NULL : m->next) {
        if (!click && !touchesEraser(m->shape, sweep, area, eraserPrefs.stroke))
            continue;
        saveErasedMark(&editor.drawing, m, &editor.eraseGroup);
        invalidate(editor.active, m->shape.tool == Spotlight ? editor.crop : markBounds(m->shape));
        if (eraserPrefs.stroke) {
            bool number = m->shape.tool == Number;
            eraseInk(&m->shape, sweep);
            markers |= number && !m->shape.tool;
        } else {
            markers |= m->shape.tool == Number;
            redaction |= isRedaction(m->shape);
            releaseShape(m->shape);
            m->shape = (Shape){0};
        }
    }
    CGPathRelease(sweep);
    editor.lastSample = point;
    editor.erasePreview = true;
    invalidate(editor.active, area);
    if (redaction)
        releaseEffects(editor.active);
    if (markers)
        nextMarker();
    if (markers || redaction)
        redraw(editor.active);
}
static void pressAt(Surface *screen, CGPoint point, bool twice) {
    if (editor.erasePreview)
        hoverEraser(CGPointZero, false);
    if (editor.scrollError) {
        editor.scrollError = NULL;
        invalidate(editor.active, badgeRect(editor.active));
    }
    editor.start = point;
    editor.changed = false;
    editor.gesture = Idle;
    int button = screen == editor.active ? buttonAt(point) : -1;
    if (button >= 0) {
        perform(button);
        return;
    }
    editor.layers = editor.markers = false;
    editor.strokeMenu = Grip;
    editor.privacy = false;
    if (editor.palette || editor.shapes) {
        editor.shapes = editor.palette = false;
        redraw(editor.active);
        return;
    }
    Drawing *drawing = &editor.drawing;
    Mark *selected = drawing->selected;
    bool same = screen == editor.active && !CGRectIsEmpty(editor.crop);
    if (editor.cropping) {
        editor.choosingRatio = false;
        editor.initial = editor.crop;
        if (same && (editor.handle = handleAt(editor.crop, point)) >= 0)
            editor.gesture = ResizeArea;
        else if (same && CGRectContainsPoint(editor.crop, point))
            editor.gesture = MoveArea;
        redraw(editor.active);
        return;
    }
    if (same && selected && !selected->shape.locked && canRotate(selected->shape)) {
        CGPoint knob = rotationGrip(selected->shape, screen, NULL);
        if (hypot(point.x - knob.x, point.y - knob.y) <= 10) {
            editor.initial = selected->shape.box;
            editor.initialAngle = selected->shape.angle;
            editor.gesture = RotateMark;
            redraw(screen);
            return;
        }
    }
    if (same && selected && !selected->shape.locked &&
        (editor.handle = selectionHandle(selected->shape, point, screen->scale)) >= 0) {
        editor.initial = selected->shape.box;
        editor.initialBend = selected->shape.bend;
        editor.gesture = ResizeMark;
    } else if (same && (editor.handle = handleAt(editor.crop, point)) >= 0) {
        editor.initial = editor.crop;
        editor.gesture = ResizeArea;
        drawing->selected = NULL;
    } else if (!same || !CGRectContainsPoint(editor.crop, point)) {
        if (editor.active && editor.active != screen) {
            Surface *old = editor.active;
            editor.active = screen;
            redraw(old);
        }
        editor.active = screen;
        ONE(void, screen->window, "makeKeyAndOrderFront:", id, NULL);
        releaseEffects(screen);
        clearDrawing(drawing);
        startSequence(1);
        editor.crop = CGRectZero;
        editor.placed = false;
        editor.gesture = SelectArea;
        aimAt(screen, point);
    } else if (editor.tool == Eraser) {
        editor.gesture = Erase;
        editor.lastSample = point;
        editor.eraseGroup = NULL;
        eraseTo(point, true);
    } else {
        Mark *hit = hitMark(drawing, point);
        drawing->selected = hit;
        if (hit && hit->shape.locked) {
            redraw(screen);
            return;
        }
        if (hit) {
            if (twice && hit->shape.tool == Number)
                editNumber(hit);
            else if (twice && hit->shape.tool == Text)
                startText(point, hit);
            else {
                editor.initial = hit->shape.box;
                editor.gesture = MoveMark;
            }
        } else if (editor.tool != Grip) {
            newShape(point);
        } else {
            editor.initial = editor.crop;
            editor.gesture = MoveArea;
        }
    }
    redraw(screen);
}
