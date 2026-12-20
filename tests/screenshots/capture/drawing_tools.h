static void markerClick(int button) {
    CGRect frame = markerControl(button);
    CGPoint p = CGPointMake(markerRect().origin.x + CGRectGetMidX(frame), markerRect().origin.y + CGRectGetMidY(frame));
    assert(buttonAt(p) == button);
    clickCanvas(editor.active, p);
}
static void checkMarkers(Surface *screen) {
    CGPoint a = {160, 280}, b = {240, 280}, c = {320, 280};
    checkKey(kVK_ANSI_N, 0);
    assert(editor.markerPanel && CGRectContainsRect(screen->bounds, markerRect()));
    assert(GET(editor.resetButton, "image"));
    CGRect sizes = MSG(CGRect, editor.segments, "frame");
    CGRect start = MSG(CGRect, editor.startField, "frame");
    CGRect reset = MSG(CGRect, editor.resetButton, "frame");
    assert(CGSizeEqualToSize(markerRect().size, CGSizeMake(238, 122)) && start.size.width == 42);
    for (int i = MarkerSize; i <= MarkerStart; i++) {
        CGRect hit = markerHitRect(i);
        assert(hit.size.width * hit.size.height >= (i == MarkerStart ? 70 * 25 : 48 * 28));
        CGPoint edge = CGPointMake(markerRect().origin.x + hit.origin.x + 1, markerRect().origin.y + hit.origin.y + 1);
        assert(buttonAt(edge) == i);
    }
    assert(CGRectGetMinX(start) - CGRectGetMaxX(sizes) == 16);
    assert(CGRectGetMinX(reset) - CGRectGetMaxX(start) == 8);
    assert(CGRectGetMinX(sizes) == 12 && markerRect().size.width - CGRectGetMaxX(reset) == 12);
    for (int i = 0; i < 4; i++) {
        CGRect icon = MSG(CGRect, editor.markerIcons[i], "frame");
        assert(fabs(icon.origin.x - (12 + i * (markerRect().size.width - 24 - 39) / 3)) <= .5);
    }
    for (int i = 0; i < 3; i++) {
        id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                            STR(i == 1 ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
        ONE(void, screen->window, "setAppearance:", id, appearance);
        MSG(void, screen->view, "display");
        assert(MSG(long, editor.markerIcons[0], "tag") == ActiveTint);
        assert(ONE(BOOL, GET(editor.segments, "selectedSegmentBezelColor"), "isEqual:", id, activeSelectionColor()));
    }
    ONE(void, screen->window, "setAppearance:", id, NULL);
    for (int i = 0; i < 4; i++) {
        assert(GET(editor.markerIcons[i], "image"));
        markerClick(MarkerIcon + i);
        assert(MSG(long, editor.markerIcons[i], "tag") == ActiveTint);
    }
    for (int i = 0; i < 3; i++) {
        markerClick(MarkerSize + i);
        assert(MSG(long, editor.segments, "selectedSegment") == i);
    }
    markerClick(MarkerStart);
    assert(editor.field && editor.editingStart);
    ONE(void, editor.field, "setStringValue:", id, STR("8"));
    clickCanvas(screen, a);
    Mark *first = editor.drawing.first;
    assert(!editor.markerPanel && !editor.field && first && first->shape.number == 8);
    assert(first->shape.markerStyle == PlainNumber && first->shape.box.size.width == 44);
    clickCanvas(screen, b);
    Mark *second = editor.drawing.last;
    clickCanvas(screen, c);
    Mark *third = editor.drawing.last;
    assert(second->shape.number == 9 && third->shape.number == 10);
    clickCanvas(screen, b);
    checkKey(kVK_Delete, 0);
    assert(!second->shape.tool && third->shape.number == 9);
    perform(Undo);
    assert(second->shape.number == 9 && third->shape.number == 10);
    perform(Redo);
    assert(!second->shape.tool && third->shape.number == 9);
    pressAt(screen, a, true);
    assert(editor.editingNumber);
    ONE(void, editor.field, "setStringValue:", id, STR("34"));
    checkKey(kVK_Return, 0);
    assert(first->shape.number == 34 && third->shape.number == 35);
    perform(Undo);
    assert(first->shape.number == 8 && third->shape.number == 9);
    perform(Redo);
    pressAt(screen, a, true);
    ONE(void, editor.field, "setStringValue:", id, STR("0x"));
    checkKey(kVK_Return, 0);
    assert(first->shape.number == 34);
    perform(Number);
    markerClick(MarkerIcon + SolidSquare);
    markerClick(MarkerSize);
    assert(first->shape.markerStyle == SolidSquare && first->shape.box.size.width == 24);
    markerClick(MarkerReset);
    assert(MSG(int, editor.startField, "intValue") == 1);
    clickCanvas(screen, b);
    Mark *last = editor.drawing.last;
    assert(last->shape.number == 1 && last->shape.markerStyle == SolidSquare);
    CGPoint grip = markerGrip(last->shape, screen->scale);
    gesture(screen, grip, CGPointMake(grip.x + 8, grip.y - 8));
    assert(last->shape.box.size.width > 24);
    clickCanvas(screen, a);
    checkKey(kVK_Delete, 0);
    assert(third->shape.number == 8 && last->shape.number == 1 && nextMarker() == 2);
    perform(Number);
    markerClick(MarkerIcon + Ring);
    markerClick(MarkerSize + 1);
    clickCanvas(screen, a);
    assert(editor.drawing.last->shape.markerStyle == Ring && editor.drawing.last->shape.number == 2);
    CGImageRef image = exportImage(screen, editor.crop);
    unsigned char pixel[4];
    sample(image, 150, 360, pixel);
    assert(pixel[1] < 150);
    sample(image, 138, 360, pixel);
    assert(pixel[1] == 255);
    CGImageRelease(image);
    perform(Number);
    markerClick(MarkerIcon + SolidCircle);
    markerClick(MarkerStart);
    ONE(void, editor.field, "setStringValue:", id, STR("58"));
    checkKey(kVK_Escape, 0);
    assert(!editor.field && nextMarker() == 3);
    clickCanvas(screen, CGPointMake(420, 280));
    checkKey(kVK_ANSI_N, 0);
    assert(editor.tool == Grip && !editor.markerPanel);
    clearDrawing(&editor.drawing);
    startSequence(1);
}
static void checkNewShapes(Surface *screen) {
    for (int i = Triangle; i <= Star; i++) {
        perform(i);
        pressAt(screen, CGPointMake(250, i == Line ? 350 : 250), false);
        drag(CGPointMake(350, i == Line ? 360 : 350), true);
        endDrag();
        Mark *mark = editor.drawing.last;
        assert(mark && (int)mark->shape.tool == i);
        assert(mark->shape.box.size.height == (i == Line ? 0 : 100));
        assert(hitMark(&editor.drawing, CGPointMake(300, 350)) == mark);
        assert(!hitMark(&editor.drawing, CGPointMake(300, 300)));
        editor.drawing.selected = mark;
        applyStyle(ButtonCount + 1, 0);
        applyStyle(StrokeButton + 2, 0);
        editor.changed = false;
        applyStyle(Slider, CGRectGetMidX(controlRect(Slider)));
        perform(Undo);
        assert(mark->shape.style.opacity == 100);
        perform(Redo);
        InkStyle style = mark->shape.style;
        assert(style.color == 1 && style.width == 2 && style.opacity == 50);
        CGImageRef image = exportImage(screen, editor.crop);
        unsigned char pixel[4];
        sample(image, 400, 500, pixel);
        assert(pixel[0] == 255 && abs(pixel[1] - 207) <= 2 && abs(pixel[2] - 143) <= 2);
        CGImageRelease(image);
        perform(i);
        clearDrawing(&editor.drawing);
    }
}
static void privacyClick(int button) {
    CGRect box = button == Pixelate ? buttonRect(button) : privacyControl(button);
    CGPoint point = CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box));
    assert(buttonAt(point) == button);
    clickCanvas(editor.active, point);
}
static void checkPrivacy(Surface *screen) {
    CGRect bar = editor.bar;
    privacyClick(Pixelate);
    checkStylePanel(privacyRect());
    assert(editor.privacy && CGRectGetMinY(privacyRect()) > CGRectGetMaxY(bar));
    assert(CGRectGetMidX(privacyRect()) == CGRectGetMidX(buttonRect(Pixelate)));
    privacyClick(Pixelate);
    assert(!editor.stylePanel && !editor.styleContent);
    assert(!editor.privacy && editor.tool == Grip);
    privacyClick(Pixelate);
    assert(editor.privacy && editor.tool == Pixelate);
    privacyClick(PrivacyIcon + Blur);
    assert(!editor.privacy && editor.tool == Pixelate);
    pressAt(screen, CGPointMake(375, 225), false);
    drag(CGPointMake(525, 375), false);
    Mark *mark = editor.drawing.selected;
    assert(mark && mark->shape.privacy.mode == Blur && editor.gesture == Draw);
    CGContextRef preview = bitmap(900, 600);
    composite(preview, screen, false, editor.crop);
    CGImageRef image = CGBitmapContextCreateImage(preview);
    unsigned char pixel[4];
    sample(image, 450, 300, pixel);
    assert(pixel[0] > 40 && pixel[0] < 215);
    CGImageRelease(image);
    CGContextRelease(preview);
    endDrag();
    clickCanvas(screen, CGPointMake(450, 300));
    assert(editor.drawing.selected == mark);
    privacyClick(Pixelate);
    assert(editor.privacy && editor.drawing.selected == mark && currentPrivacy().mode == Blur);
    CGRect track = privacyControl(Strength);
    Change *previous = editor.drawing.undo;
    gesture(screen, CGPointMake(track.origin.x, CGRectGetMidY(track)),
            CGPointMake(track.origin.x + track.size.width * .75, CGRectGetMidY(track)));
    assert(editor.privacy && mark->shape.privacy.strength == 75 && editor.drawing.undo->next == previous);
    perform(Undo);
    assert(mark->shape.privacy.strength == 50);
    perform(Redo);
    assert(mark->shape.privacy.strength == 75);
    gesture(screen, CGPointMake(450, 300), CGPointMake(460, 310));
    assert(mark->shape.box.origin.x == 385);
    gesture(screen, handle(mark->shape.box, 4), CGPointMake(550.25, 390.25));
    assert(mark->shape.box.size.width == 165.25);
    privacyClick(Pixelate);
    privacyClick(PrivacyIcon + Redact);
    assert(!editor.privacy && isRedaction(mark->shape));
    privacyClick(Pixelate);
    checkStylePanel(privacyRect());
    assert(privacyRect().size.height < 60 && buttonAt(track.origin) != Strength);
    privacyClick(PrivacyIcon + Redact);
    mark->shape.style.opacity = 1;
    addMark(&editor.drawing, (Shape){.tool = Pixelate,
                                     .privacy = {Mosaic, 50},
                                     .style = {0, 1, 100},
                                     .box = CGRectMake(350, 220, 230, 190)});
    image = exportImage(screen, editor.crop);
    CFDataRef png = encodePNG(image);
    CGImageSourceRef source = CGImageSourceCreateWithData(png, NULL);
    CGImageRef decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    for (int i = 0; i < 3; i++) {
        sample(decoded, 570 + i * 165, 270 + i * 155, pixel);
        assert(!pixel[0] && !pixel[1] && !pixel[2] && pixel[3] == 255);
    }
    CGImageRelease(decoded);
    CFRelease(source);
    CFRelease(png);
    CGImageRelease(image);
    // Fractional crop edges must never attenuate the final opaque fill.
    CGRect crop = editor.crop;
    editor.crop = CGRectMake(385.125, 235.125, 120, 120);
    image = exportImage(screen, editor.crop);
    sample(image, 0, 0, pixel);
    assert(!pixel[0] && !pixel[1] && !pixel[2] && pixel[3] == 255);
    CGImageRelease(image);
    editor.crop = crop;
    clearDrawing(&editor.drawing);
    editor.bar.origin.y = 545;
    redraw(screen);
    privacyClick(Pixelate);
    assert(CGRectGetMaxY(privacyRect()) < editor.bar.origin.y);
    privacyClick(PrivacyIcon + Blur);
    assert(currentPrivacy().strength == 75);
    privacyClick(Pixelate);
    privacyClick(PrivacyIcon + Mosaic);
    assert(currentPrivacy().strength == 50);
    checkKey(kVK_ANSI_X, 0);
    assert(editor.tool == Grip && !editor.privacy);
    editor.bar = bar;
    redraw(screen);
}
static void chooseArrow(int style) {
    CGRect button = buttonRect(Arrow);
    clickCanvas(editor.active, CGPointMake(CGRectGetMidX(button), CGRectGetMidY(button)));
    assert(editor.strokeMenu == Arrow && editor.strokePanel);
    assert(GET(editor.strokeIcons[style], "image"));
    CGRect choice = strokeChoice(style);
    CGPoint p = CGPointMake(CGRectGetMidX(choice), CGRectGetMidY(choice));
    assert(buttonAt(p) == StrokeIcon + style);
    clickCanvas(editor.active, p);
    assert(!editor.strokePanel && !editor.strokeMenu && editor.tool == Arrow && (int)arrowPref == style);
}
static void checkArrows(Surface *screen) {
    // Shrinking the crop can leave one or both endpoints beyond an edge.
    CGRect crop = CGRectMake(100, 100, 200, 200);
    for (int side = -1; side <= 1; side += 2) {
        for (int vertical = 0; vertical <= 1; vertical++) {
            double outside = 200 + side * 130;
            CGPoint a = vertical ? CGPointMake(outside, 150) : CGPointMake(150, outside);
            CGPoint b = vertical ? CGPointMake(outside, 250) : CGPointMake(250, outside);
            Shape clipped = {.tool = Arrow, .arrowStyle = CurvedArrow};
            setArrowEnds(&clipped, a, b);
            clipped.bend = (vertical ? -side : side) * 60;
            fitBend(&clipped, crop);
            assert(clipped.bend == 0);

            // The inside endpoint has 40 points of clearance. The outside one contributes zero.
            double inside = 200 + side * 60;
            b = vertical ? CGPointMake(inside, 250) : CGPointMake(250, inside);
            setArrowEnds(&clipped, a, b);
            clipped.bend = (vertical ? -side : side) * 60;
            fitBend(&clipped, crop);
            CGPoint normal = arrowNormal(a, b);
            assert(fabs(clipped.bend * (vertical ? normal.x : normal.y) - side * 10) < .001);
        }
    }
    Shape curve = {.tool = Arrow, .arrowStyle = CurvedArrow, .bend = 500};
    setArrowEnds(&curve, CGPointMake(200, 300), CGPointMake(400, 440));
    fitBend(&curve, editor.crop);
    assert(curve.bend > 0 && curve.bend < 500);
    assert(fabs(CGRectGetMaxY(arrowBody(curve)) - CGRectGetMaxY(editor.crop)) < .001);
    for (int i = 0; i < 3; i++) {
        Shape arrow = {.tool = Arrow, .arrowStyle = DoubleArrow, .style.width = i};
        setArrowEnds(&arrow, CGPointMake(0, 0), CGPointMake(160, 0));
        CGPathRef path = outlinePath(arrow);
        assert(fabs(CGPathGetPathBoundingBox(path).size.height - 7.2 * strokeWidth(Arrow, i)) < .001);
        CGPathRelease(path);
    }
    InkStyle saved = styles[Arrow];
    styles[Arrow] = (InkStyle){0, 1, 50};
    CGPoint a = {160, 270}, b = {360, 270};
    for (int i = 0; i < ArrowCount; i++) {
        chooseArrow(i);
        gesture(screen, a, i == ElbowArrow ? CGPointMake(360, 350) : b);
        Mark *mark = editor.drawing.last;
        assert(mark && mark->shape.tool == Arrow && (int)mark->shape.arrowStyle == i);
        CGPoint mid = {260, 270};
        if (i == CurvedArrow)
            mid.y += 36;
        if (i == ElbowArrow)
            mid.y += 40;
        assert(hitMark(&editor.drawing, mid) == mark);
        if (i == CurvedArrow || i == ElbowArrow)
            assert(!hitMark(&editor.drawing, CGPointMake(220, 310)));
        CGImageRef image = exportImage(screen, editor.crop);
        unsigned char pixel[4];
        sample(image, i == DashedArrow ? 308 : 320, 2 * (mid.y - 100), pixel);
        assert(abs(pixel[1] - 173) <= 2);
        if (i == DashedArrow) {
            sample(image, 147, 340, pixel);
            assert(pixel[1] == 255);
        }
        CGImageRelease(image);
        clearDrawing(&editor.drawing);
    }
    chooseArrow(CurvedArrow);
    gesture(screen, a, b);
    Mark *mark = editor.drawing.last;
    pressAt(screen, arrowGrip(mark->shape, 2), false);
    drag(CGPointMake(260, 310), false);
    drag(CGPointMake(260, 350), false);
    endDrag();
    assert(mark->shape.bend == 80);
    perform(Undo);
    assert(mark->shape.bend == 36);
    perform(Redo);
    assert(mark->shape.bend == 80);
    gesture(screen, CGPointMake(210, 330), CGPointMake(230, 340));
    assert(CGPointEqualToPoint(arrowGrip(mark->shape, 2), CGPointMake(280, 360)));
    pressAt(screen, arrowGrip(mark->shape, 0), false);
    drag(CGPointMake(470, 285), true);
    endDrag();
    assert(CGPointEqualToPoint(arrowGrip(mark->shape, 0), CGPointMake(470, 280)));
    gesture(screen, arrowGrip(mark->shape, 1), CGPointMake(470, 380));
    assert(CGPointEqualToPoint(arrowGrip(mark->shape, 1), CGPointMake(470, 380)));
    chooseArrow(DoubleArrow);
    assert(mark->shape.arrowStyle == DoubleArrow);
    perform(Undo);
    assert(mark->shape.arrowStyle == CurvedArrow && mark->shape.bend == 80);
    perform(Redo);
    assert(mark->shape.arrowStyle == DoubleArrow);
    checkKey(kVK_ANSI_A, 0);
    assert(!editor.strokeMenu && editor.tool == Grip);
    clearDrawing(&editor.drawing);
    styles[Arrow] = saved;
    arrowPref = FilledArrow;
}
static void choosePencil(int mode) {
    CGRect button = buttonRect(Pencil);
    clickCanvas(editor.active, CGPointMake(CGRectGetMidX(button), CGRectGetMidY(button)));
    assert(editor.strokeMenu == Pencil && editor.strokePanel && GET(editor.strokeIcons[mode], "image"));
    CGRect choice = strokeChoice(mode);
    CGPoint p = CGPointMake(CGRectGetMidX(choice), CGRectGetMidY(choice));
    assert(buttonAt(p) == StrokeIcon + mode);
    clickCanvas(editor.active, p);
    assert(!editor.strokePanel && editor.tool == Pencil && (int)pencilPref == mode);
}
static void checkPencil(Surface *screen) {
    InkStyle saved = styles[Pencil];
    styles[Pencil] = (InkStyle){0, 1, 50};
    CGRect bar = editor.bar;
    CGPoint a = {160, 270}, b = {360, 270};
    perform(Arrow);
    for (int i = 0; i < PencilCount; i++) {
        choosePencil(i);
        assert(CGRectEqualToRect(bar, editor.bar));
        pressAt(screen, a, false);
        drag(CGPointMake(360, 280), true);
        endDrag();
        Mark *m = editor.drawing.last;
        assert(m && (int)m->shape.pencilMode == i && m->shape.box.size.height == 0);
        assert(hitMark(&editor.drawing, CGPointMake(260, 270)) == m);
        CGImageRef image = exportImage(screen, editor.crop);
        unsigned char pixel[4];
        sample(image, 120, 340, pixel);
        assert(abs(pixel[1] - 173) <= 2);
        sample(image, 128, 340, pixel);
        assert((pixel[1] == 255) == (i == DottedPen));
        sample(image, 146, 340, pixel);
        assert((pixel[1] == 255) == (i == DashedPen || i == DottedPen));
        sample(image, 180, 345, pixel);
        assert((pixel[1] < 255) == (i == Brush));
        CGImageRelease(image);
        if (i == Freehand) {
            pressAt(screen, CGPointMake(300, 270), false);
            beginRotation();
            drag(CGPointMake(260, 310), false);
            endDrag();
            assert(hitMark(&editor.drawing, CGPointMake(260, 320)) == m);
            choosePencil(DottedPen);
            assert(m->shape.pencilMode == DottedPen);
            perform(Undo);
            assert(m->shape.pencilMode == Freehand);
            perform(Undo);
            assert(!m->shape.angle);
            perform(Redo);
            assert(fabs(m->shape.angle - M_PI_2) < .001);
            clickCanvas(screen, CGPointMake(260, 320));
            CGPoint corner = handle(textFrame(m->shape.box, screen->scale), 4);
            corner = CGPointApplyAffineTransform(corner, textRotation(m->shape.box, m->shape.angle));
            gesture(screen, corner, CGPointMake(corner.x, corner.y - 40));
            assert(fabs(m->shape.box.size.width - 160) < .01);
            gesture(screen, CGPointMake(260, 300), CGPointMake(300, 300));
            assert(hitMark(&editor.drawing, CGPointMake(300, 300)) == m);
        } else if (i == MeasurePixels) {
            assert(pixelLength(m->shape, screen) == 400);
            gesture(screen, b, CGPointMake(190, 310));
            assert(pixelLength(m->shape, screen) == 100);
            perform(Undo);
            assert(pixelLength(m->shape, screen) == 400);
        }
        clearDrawing(&editor.drawing);
    }
    choosePencil(Freehand);
    for (int kind = 0; kind < 3; kind++) {
        for (int i = 0; i <= (kind == 2 ? 40 : 64); i++) {
            double angle = 2 * M_PI * i / 64;
            double x = cos(angle), y = sin(angle);
            double r = kind == 1 ? 60 / fmax(fabs(x), fabs(y)) : 60;
            CGPoint p = {270 + r * x, 310 + r * y};
            if (!i)
                pressAt(screen, p, false);
            else
                drag(p, false);
        }
        finishDrag(true);
        Mark *m = editor.drawing.last;
        assert(m->shape.tool == (kind == 0 ? Oval : kind == 1 ? Box : Pencil));
        assert(!!m->shape.path == (kind == 2));
        clearDrawing(&editor.drawing);
    }
    checkKey(kVK_ANSI_P, 0);
    styles[Pencil] = saved;
    pencilPref = Freehand;
}
