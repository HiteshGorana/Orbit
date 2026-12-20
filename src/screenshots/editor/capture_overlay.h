#pragma once

static void cropOutline(CGContextRef ctx, CGRect box, double scale) {
    ink(ctx, 6, .38);
    CGContextSetLineWidth(ctx, 1 / scale);
    CGRect aligned = CGRectMake((floor(box.origin.x * scale) + .5) / scale, (floor(box.origin.y * scale) + .5) / scale,
                                round(box.size.width * scale) / scale, round(box.size.height * scale) / scale);
    CGContextStrokeRect(ctx, aligned);
    if (editor.cropping) {
        ink(ctx, 6, .32);
        for (int i = 1; i <= 2; i++) {
            double x = aligned.origin.x + aligned.size.width * i / 3;
            double y = aligned.origin.y + aligned.size.height * i / 3;
            CGContextMoveToPoint(ctx, x, aligned.origin.y);
            CGContextAddLineToPoint(ctx, x, CGRectGetMaxY(aligned));
            CGContextMoveToPoint(ctx, aligned.origin.x, y);
            CGContextAddLineToPoint(ctx, CGRectGetMaxX(aligned), y);
        }
        CGContextStrokePath(ctx);
        ink(ctx, 6, .95);
        for (int i = 1; i < 8; i += 2) {
            CGPoint h = handle(aligned, i);
            bool vertical = i == 1 || i == 5;
            double w = vertical ? 3 : fmin(16, box.size.width / 4);
            double height = vertical ? fmin(16, box.size.height / 4) : 3;
            CGContextFillRect(ctx, CGRectMake(h.x - w / 2, h.y - height / 2, w, height));
        }
    }
    double arm = fmin(16, fmin(box.size.width, box.size.height) / 3);
    ink(ctx, 6, .98);
    CGContextSetLineWidth(ctx, 1.75);
    for (int i = 0; i < 8; i += 2) {
        CGPoint h = handle(aligned, i);
        CGContextMoveToPoint(ctx, h.x + (i < 4 ? arm : -arm), h.y);
        CGContextAddLineToPoint(ctx, h.x, h.y);
        CGContextAddLineToPoint(ctx, h.x, h.y + (i == 0 || i == 6 ? arm : -arm));
    }
    CGContextStrokePath(ctx);
}

static void selectionOutline(CGContextRef ctx, Shape s, Surface *screen) {
    CGRect frame = selectionFrame(s, screen->scale);
    CGContextSaveGState(ctx);
    ink(ctx, 4, 1);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextSaveGState(ctx);
    CGContextConcatCTM(ctx, textRotation(s.box, s.angle));
    CGContextSetLineWidth(ctx, 1 / screen->scale);
    if (s.tool != Box || s.angle)
        CGContextStrokeRect(ctx, frame);
    CGContextSetLineWidth(ctx, 1);
    for (int i = 0; i < 8; i += 2) {
        CGPoint h = handle(frame, i);
        CGRect box = CGRectMake(h.x - 4, h.y - 4, 8, 8);
        CGPathRef corner = CGPathCreateWithRoundedRect(box, 1.5, 1.5, NULL);
        CGContextAddPath(ctx, corner);
        CGPathRelease(corner);
    }
    CGContextDrawPath(ctx, kCGPathFillStroke);
    CGContextRestoreGState(ctx);
    if (canRotate(s)) {
        CGPoint base, knob = rotationGrip(s, screen, &base);
        double angle = atan2(knob.y - base.y, knob.x - base.x);
        CGContextSetLineWidth(ctx, 1.25);
        CGContextMoveToPoint(ctx, base.x, base.y);
        CGContextAddLineToPoint(ctx, knob.x - 5 * cos(angle), knob.y - 5 * sin(angle));
        CGContextStrokePath(ctx);
        CGRect dot = CGRectMake(base.x - 3, base.y - 3, 6, 6);
        CGContextFillEllipseInRect(ctx, dot);
        CGContextStrokeEllipseInRect(ctx, dot);
        CGContextTranslateCTM(ctx, knob.x, knob.y);
        CGContextSetLineCap(ctx, kCGLineCapRound);
        CGContextSetLineJoin(ctx, kCGLineJoinRound);
        CGContextSetLineWidth(ctx, 1.6);
        CGContextAddArc(ctx, 0, 0, 5.25, -.64, .64, true);
        CGContextAddLineToPoint(ctx, 4.2, 6.3);
        CGContextMoveToPoint(ctx, 4.2, 3.1);
        CGContextAddLineToPoint(ctx, 1, 3.1);
        CGContextStrokePath(ctx);
    }
    CGContextRestoreGState(ctx);
}
static void markerOutline(CGContextRef ctx, Shape s, double scale) {
    CGRect box = s.box;
    double inset = box.size.width / 2 - markerRadius(box, scale);
    CGPoint h = markerGrip(s, scale);
    CGRect knob = CGRectMake(h.x - 3, h.y - 3, 6, 6);
    CGContextSetRGBStrokeColor(ctx, .35, .67, 1, 1);
    CGContextSetLineWidth(ctx, 1);
    if (s.markerStyle >= SolidSquare)
        CGContextStrokeRect(ctx, CGRectInset(box, inset, inset));
    else
        CGContextStrokeEllipseInRect(ctx, CGRectInset(box, inset, inset));
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillEllipseInRect(ctx, knob);
    CGContextStrokeEllipseInRect(ctx, knob);
}
static CGRect badgeRect(Surface *screen) { return dimensionBadge(screen->bounds, editor.crop, editor.bar); }
static void dimensions(CGContextRef ctx, Surface *screen, CGRect dirty) {
    CGRect badge = badgeRect(screen);
    if (!CGRectIntersectsRect(dirty, badge))
        return;
    CGRect pixels = pixelRect(screen, editor.crop);
    CFStringRef size = editor.scrollError ? CFRetain(editor.scrollError)
                                          : CFStringCreateWithFormat(NULL, NULL, CFSTR("%.0f × %.0f"),
                                                                     pixels.size.width, pixels.size.height);
    panelFill(ctx, badge, 18);
    if (editor.icon)
        ONE(void, editor.icon, "drawInRect:", CGRect, CGRectMake(badge.origin.x + 13, badge.origin.y + 8, 22, 22));
    badge.origin.x += 38;
    badge.size.width -= 42;
    CGContextSetFillColorWithColor(ctx, MSG(CGColorRef, GET(CLS("NSColor"), "systemBlueColor"), "CGColor"));
    label(ctx, size, badge, 15, CenterLabel);
    CFRelease(size);
}

static void drawEraser(CGContextRef ctx) {
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx, editor.crop);
    if (editor.eraseTarget) {
        Shape s = editor.eraseTarget->shape;
        CGPathRef outline = eraserOutline(s);
        ink(ctx, 0, .28);
        CGContextAddPath(ctx, outline);
        CGContextFillPath(ctx);
        CGPathRelease(outline);
        ink(ctx, 0, .85);
        CGFloat dash[] = {5, 4};
        CGContextSetLineDash(ctx, 0, dash, 2);
        CGContextSetLineWidth(ctx, 1.5);
        CGRect box = s.tool == Arrow ? arrowBody(s) : textBounds(s);
        CGContextStrokeRect(ctx, CGRectInset(box, -5, -5));
    }
    CGRect circle = eraserCircle(editor.lastSample);
    CGContextSetLineDash(ctx, 0, NULL, 0);
    ink(ctx, 6, .22);
    CGContextFillEllipseInRect(ctx, circle);
    ink(ctx, 6, .95);
    CGContextSetLineWidth(ctx, 2);
    CGContextStrokeEllipseInRect(ctx, circle);
    ink(ctx, 7, .8);
    CGFloat dash[] = {4, 3};
    CGContextSetLineDash(ctx, 0, dash, 2);
    CGContextSetLineWidth(ctx, 1.25);
    CGContextStrokeEllipseInRect(ctx, circle);
    CGContextRestoreGState(ctx);
}

static CGSize readoutValues(Surface *screen) {
    if (editor.gesture == SelectArea)
        return pixelRect(screen, editor.crop).size;
    return cursorPixels(screen->bounds.size, imagePixels(screen), editor.pointer);
}
static void drawReadout(CGContextRef ctx, Surface *screen, CGRect dirty) {
    CGRect box = readoutRect(screen);
    if (!CGRectIntersectsRect(box, dirty))
        return;
    if (!editor.readoutAttributes) {
        CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 14, NULL);
        editor.readoutAttributes = labelAttributes(font);
        CFRelease(font);
    }
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx, box);
    if (screen->overlay && screen->image) {
        CGRect bounds = screen->bounds;
        double sx = CGImageGetWidth(screen->image) / bounds.size.width;
        double sy = CGImageGetHeight(screen->image) / bounds.size.height;
        CGRect pixels = CGRectIntegral(CGRectMake((box.origin.x - bounds.origin.x) * sx,
                                                  (CGRectGetMaxY(bounds) - CGRectGetMaxY(box)) * sy,
                                                  box.size.width * sx, box.size.height * sy));
        pixels = CGRectIntersection(pixels,
                                    CGRectMake(0, 0, CGImageGetWidth(screen->image), CGImageGetHeight(screen->image)));
        CGImageRef slice = CGRectIsEmpty(pixels) ? NULL : CGImageCreateWithImageInRect(screen->image, pixels);
        if (slice) {
            CGRect dst =
                CGRectMake(bounds.origin.x + pixels.origin.x / sx, CGRectGetMaxY(bounds) - CGRectGetMaxY(pixels) / sy,
                           pixels.size.width / sx, pixels.size.height / sy);
            CGContextDrawImage(ctx, dst, slice);
            CGImageRelease(slice);
        }
        if (screen == editor.active && !CGRectIsEmpty(editor.crop)) {
            ink(ctx, 7, .46);
            CGContextAddRect(ctx, bounds);
            CGContextAddRect(ctx, editor.crop);
            CGContextEOFillPath(ctx);
        }
    }
    paintReadout(ctx, box, editor.pointer, readoutValues(screen), editor.gesture == SelectArea,
                 editor.readoutAttributes);
    CGContextRestoreGState(ctx);
}
static CGPathRef dimMaskPath(CGRect bounds, CGRect crop) {
    CGMutablePathRef path = CGPathCreateMutable();
    CGPathAddRect(path, NULL, bounds);
    CGPathAddRect(path, NULL, crop);
    return path;
}
static void syncSurface(Surface *screen) {
    if (!screen || !screen->overlay)
        return;
    bool ready = !editor.awaitingFrames && screen->image != NULL;
    bool showBg = ready && !(scrolling.window && screen == editor.active);
    if (showBg != screen->bgShown) {
        ONE(void, GET(screen->view, "layer"), "setContents:", id, showBg ? (id)screen->image : NULL);
        screen->bgShown = showBg;
    }
    bool selected = ready && screen == editor.active && !CGRectIsEmpty(editor.crop);
    ONE(void, screen->dimLayer, "setHidden:", BOOL, !selected);
    if (selected && !CGRectEqualToRect(screen->dimCrop, editor.crop)) {
        CGPathRef path = dimMaskPath(screen->bounds, editor.crop);
        ONE(void, screen->dimLayer, "setPath:", CGPathRef, path);
        CGPathRelease(path);
        screen->dimCrop = editor.crop;
    } else if (!selected) {
        screen->dimCrop = CGRectZero;
    }
    CGRect box = CGRectNull;
    if (ready) {
        if (editor.aim == screen)
            box = CGRectUnion(box, CGRectInset(readoutRect(screen), -4, -4));
        if (selected) {
            box = CGRectUnion(box, CGRectInset(editor.crop, -24, -24));
            if (!editor.aim && !scrolling.window)
                box = CGRectUnion(box, CGRectInset(badgeRect(screen), -4, -4));
            if (editor.draft)
                box = CGRectUnion(box, CGRectInset(editor.draftBox, -16, -16));
            if (editor.drawing.selected)
                box = CGRectUnion(box, CGRectInset(markBounds(editor.drawing.selected->shape), -44, -44));
        }
    }
    box = CGRectIsNull(box) ? CGRectZero : CGRectIntegral(CGRectIntersection(box, screen->bounds));
    if (CGRectIsEmpty(box)) {
        ONE(void, screen->overlay, "setHidden:", BOOL, YES);
    } else {
        ONE(void, screen->overlay, "setHidden:", BOOL, NO);
        CGRect current = rect(screen->overlay, "frame");
        if (!CGRectEqualToRect(current, box)) {
            ONE(void, screen->overlay, "setFrame:", CGRect, box);
            if (!CGPointEqualToPoint(current.origin, box.origin))
                ONE(void, screen->overlay, "setNeedsDisplay:", BOOL, YES);
        }
    }
}
static void drawOverlay(id view, SEL cmd, CGRect dirty) {
    (void)cmd;
    Surface *screen = surfaceFor(GET(view, "window"));
    if (!screen || editor.awaitingFrames || !screen->image)
        return;
    CGPoint origin = rect(view, "frame").origin;
    CGRect screenDirty = CGRectOffset(dirty, origin.x, origin.y);
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, -origin.x, -origin.y);
    bool selected = screen == editor.active && !CGRectIsEmpty(editor.crop);
    if (selected && !scrolling.window && CGRectIntersectsRect(screenDirty, editor.crop)) {
        AnnotationScene scene = annotationScene();
        renderAnnotations(ctx, screen, &scene, false, screenDirty);
    }
    if (editor.aim == screen)
        drawReadout(ctx, screen, screenDirty);
    if (selected) {
        cropOutline(ctx, editor.crop, screen->scale);
        if (!scrolling.window) {
            if (editor.drawing.selected && !lockedSelection() && !editor.field && !editor.draft &&
                editor.gesture != Draw) {
                Shape s = editor.drawing.selected->shape;
                if (s.tool == Arrow || measuring(s)) {
                    CGContextSetRGBStrokeColor(ctx, .35, .67, 1, 1);
                    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
                    CGContextSetLineWidth(ctx, 1);
                    for (int i = 0; i < arrowGripCount(s); i++) {
                        CGPoint h = arrowGrip(s, i);
                        CGRect knob = CGRectMake(h.x - 3.5, h.y - 3.5, 7, 7);
                        CGContextFillEllipseInRect(ctx, knob);
                        CGContextStrokeEllipseInRect(ctx, knob);
                    }
                } else if (s.tool == Magnifier) {
                    CGPoint h = markerGrip(s, screen->scale);
                    ink(ctx, 4, 1);
                    CGContextFillEllipseInRect(ctx, CGRectMake(h.x - 4, h.y - 4, 8, 8));
                } else if (s.tool == Number)
                    markerOutline(ctx, s, screen->scale);
                else
                    selectionOutline(ctx, s, screen);
            }
            if (editor.tool == Eraser && editor.erasePreview)
                drawEraser(ctx);
            if (!editor.aim)
                dimensions(ctx, screen, screenDirty);
            if (editor.draft && CGRectIntersectsRect(screenDirty, CGRectInset(editor.draftBox, -8, -8)))
                drawDraft(ctx);
        }
    }
    CGContextRestoreGState(ctx);
}
static void drawView(id view, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    Surface *screen = surfaceFor(GET(view, "window"));
    if (!screen || !gallery.open)
        return;
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
    drawHistory(ctx);
}
