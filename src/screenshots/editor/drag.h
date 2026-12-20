#pragma once

static void beginRotation(void) {
    if (editor.gesture != MoveMark && editor.gesture != ResizeMark)
        return;
    Shape s = editor.drawing.selected->shape;
    if (canRotate(s)) {
        editor.initialAngle = s.angle;
        editor.gesture = RotateMark;
    }
}
static void dragMark(Mark *mark, CGPoint point, CGPoint delta, bool shift) {
    if (!editor.changed) {
        revise(&editor.drawing, mark);
        editor.changed = true;
    }
    if (mark->shape.tool == Text || (mark->shape.angle && mark->shape.tool != Number) || editor.gesture == RotateMark) {
        Shape s = mark->shape;
        s.box = editor.initial;
        if (editor.gesture == RotateMark) {
            double x = CGRectGetMidX(s.box), y = CGRectGetMidY(s.box);
            s.angle =
                editor.initialAngle + atan2(point.y - y, point.x - x) - atan2(editor.start.y - y, editor.start.x - x);
            CGRect bounds = textBounds(s);
            if (bounds.size.width > editor.crop.size.width || bounds.size.height > editor.crop.size.height)
                return;
            s.box = positionText(s, CGPointZero, editor.crop);
        } else if (editor.gesture == ResizeMark)
            s.box = resizeRotated(s, editor.handle, delta, editor.crop);
        else
            s.box = positionText(s, delta, editor.crop);
        if (s.tool == Text)
            s.textSize *= s.box.size.height / mark->shape.box.size.height;
        mark->shape = s;
    } else if (mark->shape.tool == Arrow || measuring(mark->shape)) {
        Shape *s = &mark->shape;
        if (editor.gesture == MoveMark) {
            s->box = editor.initial;
            CGRect body = arrowBody(*s);
            CGRect moved = moveBox(body, delta, editor.crop);
            s->box = CGRectOffset(s->box, moved.origin.x - body.origin.x, moved.origin.y - body.origin.y);
        } else {
            s->bend = editor.initialBend;
            adjustArrow(s, editor.handle, point, shift, editor.crop);
            fitBend(s, editor.crop);
        }
    } else if (editor.gesture == MoveMark)
        mark->shape.box = moveBox(editor.initial, delta, editor.crop);
    else if (mark->shape.tool == Number)
        mark->shape.box = resizeMarker(editor.initial, delta, editor.crop, 16, HUGE_VAL);
    else if (mark->shape.tool == Magnifier)
        mark->shape.box = resizeMarker(editor.initial, delta, editor.crop, LensMin, LensMax);
    else {
        point = bounded(point, editor.crop);
        enum Tool tool = mark->shape.tool;
        if (mark->shape.circular && (editor.handle % 2)) {
            CGRect box = stretch(editor.initial, editor.handle, point);
            double d = fmin(editor.handle == 1 || editor.handle == 5 ? box.size.height : box.size.width,
                            fmin(editor.crop.size.width, editor.crop.size.height));
            mark->shape.box = effectSquare(box, d);
            return;
        }
        if (mark->shape.circular ||
            (shift && !(editor.handle % 2) && ((tool >= Box && tool <= Star) || tool == Pixelate || tool == Spotlight)))
            point = constrained(tool, handle(editor.initial, (editor.handle + 4) % 8), point, editor.crop);
        CGRect box = stretch(editor.initial, editor.handle, point);
        // Preserve the tiny seed segment on horizontal and vertical strokes.
        if (mark->shape.path && editor.initial.size.width < 1) {
            box.origin.x = editor.initial.origin.x;
            box.size.width = editor.initial.size.width;
        }
        if (mark->shape.path && editor.initial.size.height < 1) {
            box.origin.y = editor.initial.origin.y;
            box.size.height = editor.initial.size.height;
        }
        bool valid = tool == Line ? (box.size.width >= 1 || box.size.height >= 1)
                                  : (box.size.width >= fmin(1, editor.initial.size.width) &&
                                     box.size.height >= fmin(1, editor.initial.size.height));
        if (valid)
            mark->shape.box = box;
    }
}

// Return the previous bounds or the affected stroke segment for invalidation.
static CGRect extendShape(Shape *s, CGPoint point, bool shift, CGRect old) {
    point = bounded(point, editor.crop);
    if (s->tool == Magnifier) {
        double diameter = clamp(2 * hypot(point.x - editor.start.x, point.y - editor.start.y),
                                fmin(LensMin, lensLimit()), lensLimit());
        s->box = effectSquare((CGRect){editor.start, CGSizeZero}, diameter);
        return old;
    }
    if (shift || s->circular)
        point = constrained(s->tool, editor.start, point, editor.crop);
    if (s->path) {
        CGPoint last = editor.lastSample;
        if (shift) {
            old = CGRectUnion(s->box, between(editor.start, point));
            s->box = between(editor.start, point);
        } else {
            if (editor.straight) {
                resetStroke(s, editor.start);
                CGPathAddLineToPoint(s->path, NULL, last.x, last.y);
            }
            CGPoint mid = CGPointMake((last.x + point.x) / 2, (last.y + point.y) / 2);
            old = CGRectUnion(between(CGPathGetCurrentPoint(s->path), point), between(last, point));
            CGPathAddQuadCurveToPoint(s->path, NULL, last.x, last.y, mid.x, mid.y);
            s->box = CGRectUnion(s->box, between(last, point));
        }
        editor.straight = shift;
        editor.lastSample = point;
    } else if (s->tool == Arrow) {
        setArrowEnds(s, editor.start, point);
        s->bend = .18 * hypot(point.x - editor.start.x, point.y - editor.start.y);
        fitBend(s, editor.crop);
    } else {
        s->box = between(editor.start, point);
        s->left = point.x < editor.start.x;
        s->down = point.y < editor.start.y;
    }
    return old;
}

static void drag(CGPoint point, bool shift) {
    Surface *screen = editor.active;
    if (!screen || editor.gesture == Idle)
        return;
    point = bounded(point, screen->bounds);
    CGPoint delta = CGPointMake(point.x - editor.start.x, point.y - editor.start.y);
    Mark *mark = editor.drawing.selected;
    CGRect old = mark ? markBounds(mark->shape) : editor.bar;
    switch (editor.gesture) {
    case Erase:
        eraseTo(bounded(point, editor.crop), false);
        return;
    case AdjustEraser:
        adjustEraser(point.x);
        return;
    case AdjustEffect:
        effectAction(EffectSlider, point.x);
        return;
    case AdjustStrength:
        privacyAction(Strength, point.x);
        return;
    case AdjustOpacity:
        applyStyle(Slider, point.x);
        return;
    case SelectArea:
        aimAt(screen, point);
        editor.crop = between(editor.start, point);
        break;
    case ResizeArea: {
        double ratio = editor.cropping ? cropRatio(editor.ratio, editor.cropStart) : 0;
        CGRect crop = resizeCrop(editor.initial, editor.handle, point, screen->bounds, ratio);
        if (crop.size.width >= 2 && crop.size.height >= 2)
            editor.crop = crop;
        break;
    }
    case MoveArea:
        editor.crop = moveBox(editor.initial, delta, screen->bounds);
        break;
    case ResizeDraft:
        resizeDraft(point);
        return;
    case MoveBar: {
        CGRect before = badgeRect(screen);
        editor.bar = moveBox(editor.initial, delta, screen->bounds);
        ONE(void, editor.toolbar, "setFrame:", CGRect, editor.bar);
        if (editor.formatPanel)
            ONE(void, editor.formatPanel, "setFrame:", CGRect, formatRect());
        if (editor.panelEffect)
            syncStylePanel();
        if (editor.cropping)
            syncCrop();
        CGRect after = badgeRect(screen);
        if (!CGRectEqualToRect(before, after))
            invalidate(screen, CGRectUnion(before, after));
        return;
    }
    case MoveMark:
    case RotateMark:
    case ResizeMark:
        dragMark(mark, point, delta, shift);
        break;
    case Draw:
        old = extendShape(&mark->shape, point, shift, old);
        break;
    default:
        break;
    }
    if (mark && mark->shape.tool == Magnifier && (editor.gesture == Draw || editor.gesture == ResizeMark))
        ONE(void, editor.styleContent, "setNeedsDisplay:", BOOL, YES);
    if (mark && mark->shape.tool == Spotlight && editor.gesture == Draw && CGRectIsEmpty(old))
        invalidate(screen, editor.crop);
    if (mark && mark->shape.tool == Pixelate && !CGRectEqualToRect(old, mark->shape.box))
        for (Mark *m = editor.drawing.first; m; m = m->next)
            if (m->shape.tool == Magnifier && CGRectIntersectsRect(m->shape.box, CGRectUnion(old, mark->shape.box)))
                invalidate(screen, m->shape.box);
    if (mark && isRedaction(mark->shape) && !CGRectEqualToRect(old, mark->shape.box)) {
        releaseEffects(screen);
        for (Mark *m = editor.drawing.first; m; m = m->next)
            if (m->shape.tool == Pixelate && !isRedaction(m->shape))
                invalidate(screen, m->shape.box);
    }
    if (!editor.placed && (editor.gesture == MoveArea || editor.gesture == ResizeArea))
        placeBar();
    if (editor.gesture == Draw && mark->shape.path)
        invalidate(screen, old);
    else if (editor.gesture == Draw || editor.gesture == MoveMark || editor.gesture == ResizeMark ||
             editor.gesture == RotateMark) {
        CGRect dirty = CGRectUnion(old, markBounds(mark->shape));
        if (editor.gesture != Draw && canRotate(mark->shape))
            dirty = CGRectInset(dirty, -24, -24);
        invalidate(screen, dirty);
    } else
        redraw(screen);
}
