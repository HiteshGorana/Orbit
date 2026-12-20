static void clickSelection(int action) {
    assert(editor.contextPanel && editor.drawing.selected);
    bool layer = action >= LayerItem;
    CGRect panel = layer ? layerRect() : contextRect();
    assert(CGRectContainsRect(editor.active->bounds, panel) && !CGRectIntersectsRect(editor.bar, panel));
    CGRect item = layer ? layerRow(action - LayerItem) : actionRect(action);
    CGPoint p = {panel.origin.x + CGRectGetMidX(item), panel.origin.y + CGRectGetMidY(item)};
    assert(buttonAt(p) == action);
    clickCanvas(editor.active, p);
}
static void checkSelection(Surface *screen) {
    Drawing *d = &editor.drawing;
    assert(!editor.contextPanel);
    for (int tool = Box; tool <= Oval; tool++) {
        CGRect original = CGRectMake(200, 250, 160, 80);
        Mark *mark = addMark(d, (Shape){.tool = tool, .box = original, .style = {0, 1, 100}});
        clickCanvas(screen, handle(original, 7));
        assert(d->selected == mark);
        gesture(screen, handle(original, 7), CGPointMake(300, 260));
        CGRect moved = CGRectOffset(original, 20, 10);
        assert(CGRectEqualToRect(mark->shape.box, moved));
        for (int i = 0; i < 8; i++)
            assert(selectionHandle(mark->shape, handle(moved, i), screen->scale) == (i % 2 ? -1 : i));
        gesture(screen, handle(moved, 4), CGPointMake(400, 360));
        assert(CGRectEqualToRect(mark->shape.box, CGRectMake(220, 260, 180, 100)));
        CGPoint knob = rotationGrip(mark->shape, screen, NULL);
        assert(CGPointEqualToPoint(knob, CGPointMake(310, 384)));
        assert(buttonAt(knob) == -1);
        CGImageRef image = exportImage(screen, editor.crop);
        unsigned char pixel[4];
        sample(image, 420, 544, pixel); // Rotation stem is editor-only.
        assert(pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255);
        CGImageRelease(image);
        pressAt(screen, knob, false);
        assert(editor.gesture == RotateMark && !editor.contextPanel);
        drag(knob, false);
        drag(CGPointApplyAffineTransform(knob, textRotation(mark->shape.box, .35)), false);
        endDrag();
        assert(fabs(mark->shape.angle - .35) < 1e-6);
        assert(!CGRectContainsPoint(contextRect(), rotationGrip(mark->shape, screen, NULL)));
        perform(Undo);
        assert(mark->shape.angle == 0);
        perform(Redo);
        assert(fabs(mark->shape.angle - .35) < 1e-6);
        Shape edge = {.tool = Box, .box = CGRectMake(200, 500, 160, 96)};
        assert(rotationGrip(edge, screen, NULL).y == 476);
        clearDrawing(d);
        redraw(screen);
    }
    perform(Box);
    gesture(screen, CGPointMake(200, 250), CGPointMake(360, 330));
    Mark *box = d->last;
    id cursor = GET(editor.buttons[SelectTool], "image");
    assert(cursor && MSG(BOOL, cursor, "isTemplate") && GET(cursor, "accessibilityDescription"));
    assert(CGSizeEqualToSize(MSG(CGSize, cursor, "size"), CGSizeMake(18, 18)));
    CGRect select = buttonRect(SelectTool);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(select), CGRectGetMidY(select)));
    assert(editor.tool == Grip && !editor.contextPanel);
    clickCanvas(screen, CGPointMake(280, 250));
    assert(d->selected == box && editor.contextPanel && contextRect().size.height == 32);
    for (int i = 1; i < ActionCount; i++)
        assert(GET(editor.actions[i], "image"));
    id lockAction = editor.actions[EditLock - EditStyle];
    assert(!strcmp(MSG(const char *, GET(lockAction, "toolTip"), "UTF8String"), "Lock"));
    assert(MSG(double, editor.actions[1], "alphaValue") == 1);
    CGColorRef swatchBg = MSG(CGColorRef, GET(editor.swatch, "layer"), "backgroundColor");
    assert(swatchBg && fabs(CGColorGetComponents(swatchBg)[0] - colors[box->shape.style.color][0]) < .01);
    clickSelection(EditLock);
    assert(!strcmp(MSG(const char *, GET(lockAction, "toolTip"), "UTF8String"), "Unlock"));
    assert(fabs(MSG(double, editor.actions[1], "alphaValue") - .35) < .01);
    CGRect before = box->shape.box;
    gesture(screen, CGPointMake(280, 250), CGPointMake(350, 290));
    checkKey(kVK_Delete, 0);
    assert(lockedSelection() && box->shape.tool == Box && CGRectEqualToRect(before, box->shape.box));
    // Reopen the context panel on a locked mark, then unlock directly on the same panel.
    clickCanvas(screen, CGPointMake(610, 290));
    assert(!d->selected && !editor.contextPanel);
    clickCanvas(screen, CGPointMake(280, 250));
    assert(d->selected == box && editor.contextPanel);
    id panel = editor.contextPanel;
    lockAction = editor.actions[EditLock - EditStyle];
    assert(!strcmp(MSG(const char *, GET(lockAction, "toolTip"), "UTF8String"), "Unlock"));
    assert(fabs(MSG(double, editor.actions[1], "alphaValue") - .35) < .01);
    clickSelection(EditLock);
    assert(editor.contextPanel == panel && !box->shape.locked);
    assert(!strcmp(MSG(const char *, GET(lockAction, "toolTip"), "UTF8String"), "Lock"));
    assert(MSG(double, editor.actions[1], "alphaValue") == 1);
    // Also verify Undo restores lock state after locking again.
    clickSelection(EditLock);
    assert(box->shape.locked);
    perform(Undo);
    assert(!box->shape.locked);
    clickCanvas(screen, CGPointMake(280, 250));
    lockAction = editor.actions[EditLock - EditStyle];
    assert(!strcmp(MSG(const char *, GET(lockAction, "toolTip"), "UTF8String"), "Lock"));
    assert(MSG(double, editor.actions[1], "alphaValue") == 1);
    box->shape.style.color = 4;
    redraw(screen);
    swatchBg = MSG(CGColorRef, GET(editor.swatch, "layer"), "backgroundColor");
    CGColorRef barBg = MSG(CGColorRef, GET(editor.buttons[Color], "layer"), "backgroundColor");
    assert(fabs(CGColorGetComponents(swatchBg)[0] - colors[4][0]) < .01);
    assert(fabs(CGColorGetComponents(barBg)[0] - colors[4][0]) < .01);
    box->shape.style.color = 0;
    redraw(screen);
    clickSelection(EditRotate);
    assert(fabs(box->shape.angle + M_PI_2) < .001);
    assert(hitMark(d, CGPointMake(240, 290)) == box);
    clickSelection(EditDuplicate);
    Mark *copy = d->last;
    assert(copy != box && copy == d->selected && copy->shape.angle == box->shape.angle);
    clickSelection(EditDelete);
    assert(!d->selected && !editor.contextPanel && !copy->shape.tool);
    perform(Undo);
    assert(copy->shape.tool == Box);
    perform(Redo);
    assert(!copy->shape.tool);
    clearDrawing(d);
    Shape s = {.tool = Number, .box = CGRectMake(230, 260, 40, 40), .sequenceStart = 1, .style = {0, 1, 100}};
    Mark *a = addMark(d, s), *b = addMark(d, s), *c = addMark(d, s);
    nextMarker();
    d->selected = c;
    redraw(screen);
    const int moves[] = {ToBack, ForwardOne, ToFront, BackwardOne};
    for (int i = 0; i < 4; i++) {
        clickSelection(EditLayers);
        assert(editor.layerPanel && editor.layers && !CGRectIntersectsRect(layerRect(), contextRect()));
        clickSelection(LayerItem + moves[i]);
        assert(!editor.layers && !editor.layerPanel && d->selected == c);
        assert(d->first == (i == 0 ? c : a) && d->last == (i == 2 ? c : b));
        assert(hitMark(d, CGPointMake(250, 280)) == d->last);
    }
    perform(Undo);
    assert(a->next == b && b->next == c && d->last == c);
    perform(Redo);
    assert(a->next == c && c->next == b && d->last == b && !b->next);
    assert(a->shape.number == 1 && b->shape.number == 2 && c->shape.number == 3);
    for (int i = 0; i < 4; i++) {
        CGPoint corner = handle(screen->bounds, i * 2);
        b->shape.box = moveBox((CGRect){corner, {40, 40}}, CGPointZero, screen->bounds);
        d->selected = b;
        redraw(screen);
        clickSelection(EditLayers);
        assert(CGRectContainsRect(screen->bounds, layerRect()) && !CGRectIntersectsRect(contextRect(), layerRect()));
        checkKey(kVK_Escape, 0);
        assert(!editor.layerPanel && editor.contextPanel);
    }
    b->shape.box = s.box;
    redraw(screen);
    clickCanvas(screen, CGPointMake(250, 280));
    assert(d->selected == b);
    clickSelection(EditStyle);
    assert(editor.palette && !editor.contextPanel);
    perform(Color);
    clickCanvas(screen, CGPointMake(610, 290));
    assert(!d->selected && !editor.contextPanel);
    clearDrawing(d);
    // Deleted layers must not consume a step. Export follows the hit order.
    Shape line = {.tool = Line, .box = CGRectMake(160, 270, 200, 0), .style = {0, 2, 100}};
    a = addMark(d, line);
    addMark(d, (Shape){0});
    line.style.color = 4;
    b = addMark(d, line);
    d->selected = a;
    redraw(screen);
    clickSelection(EditLayers);
    clickSelection(LayerItem + ForwardOne);
    assert(d->last == a && hitMark(d, CGPointMake(250, 270)) == a);
    for (int i = 0; i < 2; i++) {
        CGImageRef image = exportImage(screen, editor.crop);
        unsigned char pixel[4];
        sample(image, 300, 340, pixel);
        assert(i ? pixel[0] < 60 : pixel[0] > 240);
        CGImageRelease(image);
        if (!i) {
            perform(Undo);
            assert(d->last == b);
        }
    }
    clearDrawing(d);
    perform(Pencil);
    checkKey(kVK_ANSI_V, 0);
    assert(editor.tool == Grip && !editor.strokeMenu);
}
static void chooseEraser(int stroke) {
    CGRect button = buttonRect(Eraser);
    clickCanvas(editor.active, CGPointMake(CGRectGetMidX(button), CGRectGetMidY(button)));
    assert(editor.strokeMenu == Eraser && editor.strokePanel && editor.eraserSlider);
    CGRect panel = strokeMenuRect();
    assert(CGRectContainsRect(editor.active->bounds, panel));
    CGPoint slider = {panel.origin.x + 52, panel.origin.y + 18};
    assert(buttonAt(slider) == EraserSize);
    pressAt(editor.active, slider, false);
    assert(eraserPrefs.size == EraserMin);
    drag(CGPointMake(slider.x + 80, slider.y), false);
    assert(eraserPrefs.size == EraserMax);
    drag(CGPointMake(slider.x + 23, slider.y), false);
    endDrag();
    assert(eraserPrefs.size == 24);
    CGRect choice = strokeChoice(stroke);
    clickCanvas(editor.active, CGPointMake(CGRectGetMidX(choice), CGRectGetMidY(choice)));
    assert(eraserPrefs.stroke == stroke && editor.tool == Eraser && !editor.strokePanel);
}
static void checkArrowEraser(Surface *screen) {
    Drawing *d = &editor.drawing;
    chooseEraser(1);
    CGPoint cut = {210, 270}, crossing = {260, 270};
    Shape arrow = {.tool = Arrow, .style = {0, 1, 100}};
    setArrowEnds(&arrow, CGPointMake(160, 270), CGPointMake(360, 270));
    Mark *horizontal = addMark(d, arrow);
    setArrowEnds(&arrow, CGPointMake(265, 210), CGPointMake(255, 330));
    Mark *vertical = addMark(d, arrow);
    mouseEvent(screen->window, Moved, cut);
    assert(editor.eraseTarget == horizontal);
    clickCanvas(screen, cut);
    assert(!hitMark(d, cut) && hitMark(d, crossing) == vertical);
    assert(hitMark(d, CGPointMake(350, 270)) == horizontal);
    CGImageRef image = exportImage(screen, editor.crop);
    unsigned char pixel[4];
    sample(image, 220, 340, pixel);
    assert(pixel[1] == 255);
    sample(image, 500, 340, pixel);
    assert(pixel[1] < 150);
    CGImageRelease(image);
    mouseEvent(screen->window, LeftDown, CGPointMake(245, 255));
    for (int i = -14; i <= 14; i++)
        mouseEvent(screen->window, Dragged, CGPointMake(260 + i, 270 + i));
    mouseEvent(screen->window, LeftUp, CGPointMake(275, 285));
    assert(!hitMark(d, crossing) && !hitMark(d, cut));
    image = exportImage(screen, editor.crop);
    sample(image, 320, 340, pixel);
    assert(pixel[1] == 255);
    CGImageRelease(image);
    perform(Undo);
    assert(hitMark(d, crossing) == vertical && !hitMark(d, cut));
    perform(Undo);
    assert(hitMark(d, cut) == horizontal);
    perform(Redo);
    assert(!hitMark(d, cut));
    clearDrawing(d);
    for (int tool = Arrow; tool <= Number; tool++) {
        Shape shape = {.tool = tool, .style = {0, 1, 100}, .box = CGRectMake(160, 230, 200, 80)};
        if (tool == Highlight)
            continue; // Tested with actual drawn paths below.
        if (tool == Text)
            shape.text = CFRetain(CFSTR("Orbit"));
        if (tool == Number)
            shape.box = CGRectMake(220, 230, 80, 80);
        Mark *mark = addMark(d, shape);
        mouseEvent(screen->window, LeftDown, CGPointMake(260, 210));
        mouseEvent(screen->window, Dragged, CGPointMake(260, 330));
        mouseEvent(screen->window, LeftUp, CGPointMake(260, 330));
        assert(mark->shape.tool && !!mark->shape.erased == (tool != Pixelate));
        clearDrawing(d);
    }
    checkKey(kVK_ANSI_E, 0);
}
static void checkEraser(Surface *screen) {
    Drawing *d = &editor.drawing;
    Shape s = {.tool = Box, .box = CGRectMake(160, 260, 200, 60), .style = {0, 1, 100}};
    Mark *lower = addMark(d, s), *upper = addMark(d, s);
    s.locked = true;
    Mark *locked = addMark(d, s);
    chooseEraser(0);
    CGPoint p = {260, 260};
    hoverEraser(p, true);
    assert(editor.eraseTarget == upper);
    clickCanvas(screen, p);
    assert(lower->shape.tool && !upper->shape.tool && locked->shape.tool);
    perform(Undo);
    assert(upper->shape.tool);
    Change *before = d->undo;
    gesture(screen, CGPointMake(260, 215), CGPointMake(260, 365));
    assert(!lower->shape.tool && !upper->shape.tool && locked->shape.tool);
    perform(Undo);
    assert(d->undo == before && lower->shape.tool && upper->shape.tool);
    perform(Redo);
    assert(!lower->shape.tool && !upper->shape.tool);
    clearDrawing(d);
    perform(Pencil);
    gesture(screen, CGPointMake(160, 260), CGPointMake(360, 260));
    Mark *pen = d->last;
    perform(Highlight);
    gesture(screen, CGPointMake(160, 320), CGPointMake(360, 320));
    Mark *highlight = d->last;
    chooseEraser(1);
    before = d->undo;
    pressAt(screen, CGPointMake(260, 210), false);
    drag(CGPointMake(260, 370), false);
    drag(CGPointMake(310, 370), false);
    drag(CGPointMake(310, 210), false);
    endDrag();
    assert(!hitMark(d, p) && !hitMark(d, CGPointMake(310, 320)));
    assert(hitMark(d, CGPointMake(180, 260)) == pen && hitMark(d, CGPointMake(180, 320)) == highlight);
    CGImageRef image = exportImage(screen, editor.crop);
    unsigned char pixel[4];
    sample(image, 320, 320, pixel);
    assert(pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255);
    sample(image, 160, 320, pixel);
    assert(pixel[1] < 255);
    CGImageRelease(image);
    perform(Undo);
    assert(d->undo == before && hitMark(d, p) == pen && hitMark(d, CGPointMake(310, 320)) == highlight);
    perform(Redo);
    assert(!hitMark(d, p) && !hitMark(d, CGPointMake(310, 320)));
    perform(Undo);
    pen->shape.angle = M_PI_2;
    duplicateSelection(pen);
    Mark *copy = d->selected;
    d->selected = NULL;
    CGPoint center = {CGRectGetMidX(copy->shape.box), CGRectGetMidY(copy->shape.box)};
    clickCanvas(screen, center);
    assert(!pen->shape.erased && copy->shape.erased);
    assert(hitMark(d, CGPointMake(center.x, center.y + 45)) == copy);
    perform(Undo);
    assert(!pen->shape.erased && !copy->shape.erased);
    clearDrawing(d);
    perform(Pencil);
    gesture(screen, CGPointMake(200, 260), CGPointMake(206, 260));
    chooseEraser(1);
    clickCanvas(screen, CGPointMake(203, 260));
    assert(!d->last->shape.tool);
    perform(Undo);
    assert(d->last->shape.tool == Pencil);
    // A curved open path must never acquire a closing chord across the cut.
    for (int pass = 0; pass < 2; pass++) {
        clearDrawing(d);
        perform(pass ? Highlight : Pencil);
        pressAt(screen, CGPointMake(160, 260), false);
        for (int x = 168; x <= 360; x += 8)
            drag(CGPointMake(x, 260 + 40 * sin((x - 260) * .04)), false);
        endDrag();
        chooseEraser(1);
        clickCanvas(screen, p);
        assert(!hitMark(d, p));
        image = exportImage(screen, editor.crop);
        sample(image, 320, 320, pixel);
        assert(pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255);
        CGImageRelease(image);
        assert(hitMark(d, CGPointMake(220, 220)) && hitMark(d, CGPointMake(300, 300)));
        perform(Undo);
        assert(hitMark(d, p));
        perform(Redo);
        assert(!hitMark(d, p));
        gesture(screen, CGPointMake(275, 325), CGPointMake(325, 275));
        assert(!hitMark(d, p) && !hitMark(d, CGPointMake(300, 300)));
        perform(Undo);
        assert(!hitMark(d, p) && hitMark(d, CGPointMake(300, 300)));
    }
    checkKey(kVK_ANSI_E, 0);
    assert(editor.tool == Grip);
    clearDrawing(d);
    eraserPrefs.stroke = 0;
}
