static void clickCrop(Surface *screen, int button) {
    CGRect box = buttonRect(Crop);
    if (button != Crop) {
        id panel = button >= RatioFirst ? editor.ratioPanel : editor.cropPanel;
        assert(panel);
        CGRect frame = rect(panel, "frame");
        box = CGRectOffset(cropControl(button), frame.origin.x, frame.origin.y);
    }
    CGPoint point = CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box));
    assert(buttonAt(point) == button);
    clickCanvas(screen, point);
}
static void checkCrop(Surface *screen) {
    CGRect original = editor.crop;
    Drawing *drawing = &editor.drawing;
    Mark *mark = addMark(drawing, (Shape){.tool = Box, .box = CGRectMake(120, 200, 40, 40), .style = {0, 1, 100}});
    Change *before = drawing->undo;
    assert(CGRectGetMaxX(buttonRect(Crop)) <= CGRectGetMinX(buttonRect(ScrollCapture)));
    clickCrop(screen, Crop);
    assert(editor.cropPanel && !editor.ratioPanel);
    const double expected[] = {0, 1, 4. / 3, 1.5, 16. / 9, 9. / 16, 1.75};
    for (int i = 0; i < RatioCount; i++) {
        clickCrop(screen, CropRatio);
        clickCrop(screen, RatioFirst + i);
        assert(!editor.ratioPanel && editor.ratio == i);
        CGSize size = editor.crop.size;
        assert(!i || fabs(size.width / size.height - expected[i]) < .0001);
    }
    assert(CGRectEqualToRect(editor.crop, original));
    clickCrop(screen, CropRatio);
    clickCrop(screen, RatioFirst + 1);
    CGRect square = editor.crop;
    gesture(screen, handle(square, 4), CGPointMake(550, 400));
    assert(CGRectEqualToRect(editor.crop, CGRectMake(250, 100, 300, 300)));
    clickCrop(screen, CropReset);
    assert(!editor.ratio && CGRectEqualToRect(editor.crop, original));
    gesture(screen, handle(original, 1), CGPointMake(250, 300));
    clickCrop(screen, CropCancel);
    assert(!editor.cropPanel && CGRectEqualToRect(editor.crop, original) && drawing->undo == before);
    clickCrop(screen, Crop);
    gesture(screen, handle(original, 1), CGPointMake(250, 300));
    gesture(screen, CGPointMake(400, 300), CGPointMake(420, 320));
    clickCrop(screen, CropApply);
    CGRect result = editor.crop;
    assert(CGRectEqualToRect(result, CGRectMake(270, 120, 550, 400)));
    assert(!editor.cropPanel && drawing->undo->next == before && mark->shape.tool == Box);
    CGImageRef image = exportImage(screen, result);
    assert(CGImageGetWidth(image) == 1100 && CGImageGetHeight(image) == 800);
    CGImageRelease(image);
    perform(Undo);
    assert(CGRectEqualToRect(editor.crop, original) && hitMark(drawing, CGPointMake(120, 220)) == mark);
    perform(Undo);
    assert(!mark->shape.tool);
    perform(Redo);
    perform(Redo);
    assert(CGRectEqualToRect(editor.crop, result) && mark->shape.tool == Box);
    perform(Undo);
    clickCrop(screen, Crop);
    checkKey(kVK_Escape, 0);
    assert(!editor.cropping && drawing->redo);
    clickCrop(screen, Crop);
    checkKey(kVK_Return, 0);
    assert(!editor.cropping && drawing->redo && drawing->undo == before);
    clickCrop(screen, Crop);
    gesture(screen, handle(original, 1), CGPointMake(250, 300));
    CGRect applied = editor.crop, text = buttonRect(Text);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(text), CGRectGetMidY(text)));
    assert(editor.tool == Text && !editor.cropping && !editor.cropPanel);
    assert(CGRectEqualToRect(applied, CGRectMake(250, 100, 550, 400)));
    assert(CGRectEqualToRect(editor.crop, applied) && drawing->undo->next == before && !drawing->redo);
    Change *committed = drawing->undo;
    clickCrop(screen, Crop);
    gesture(screen, handle(applied, 1), CGPointMake(350, 300));
    assert(!CGRectEqualToRect(editor.crop, applied));
    checkKey(kVK_ANSI_Z, kCGEventFlagMaskCommand);
    assert(!editor.cropping && !editor.cropPanel && CGRectEqualToRect(editor.crop, applied));
    assert(drawing->undo == committed && !drawing->redo);
    checkKey(kVK_ANSI_Z, kCGEventFlagMaskCommand);
    assert(CGRectEqualToRect(editor.crop, original) && drawing->undo == before);
    clearDrawing(drawing);
    redraw(screen);
}
static void checkEffectPixels(int scale) {
    Surface screen = {.bounds = CGRectMake(0, 0, 200, 100), .scale = scale};
    CGContextRef base = bitmap(200 * scale, 100 * scale);
    CGContextScaleCTM(base, scale, scale);
    ink(base, 6, 1);
    CGContextFillRect(base, screen.bounds);
    ink(base, 0, 1);
    CGContextFillRect(base, CGRectMake(160, 54, 5, 5));
    screen.image = CGBitmapContextCreateImage(base);
    CGContextRelease(base);
    Mark mask = {.shape = {.tool = Pixelate, .privacy.mode = Redact, .box = CGRectMake(136.5, 45, 6, 10)}};
    Mark lens = {.shape = {.tool = Magnifier, .zoom = 2, .box = CGRectMake(110, 10, 80, 80), .style.opacity = 100},
                 .next = &mask};
    Mark circle = {.shape = {.tool = Spotlight, .circular = true, .dim = 65, .box = CGRectMake(40, 20, 60, 60)},
                   .next = &lens};
    Mark rectMark = {.shape = {.tool = Spotlight, .dim = 65, .box = CGRectMake(10, 30, 50, 40)}, .next = &circle};
    editor = (Editor){.crop = screen.bounds, .active = &screen, .drawing = {.first = &rectMark, .selected = &lens}};
    for (int pass = 0; pass < 2; pass++) {
        CGContextRef preview = bitmap(200 * scale, 100 * scale);
        CGContextScaleCTM(preview, scale, scale);
        composite(preview, &screen, false, screen.bounds);
        CGImageRef image = pass ? exportImage(&screen, editor.crop) : CGBitmapContextCreateImage(preview);
        CGContextRelease(preview);
        unsigned char pixel[4];
        for (int x = 20; x <= 80; x += 15) {
            sample(image, x * scale, 50 * scale, pixel);
            assert(pixel[0] == 255);
        }
        sample(image, 95 * scale, 75 * scale, pixel);
        assert(abs(pixel[0] - 89) <= 2);
        sample(image, 174 * scale, 62 * scale, pixel);
        assert(pixel[0] == 255 && pixel[1] < 110);
        sample(image, 129 * scale, 50 * scale, pixel);
        assert(pixel[0] == 0 && pixel[1] == 0);
        CGImageRelease(image);
    }
    CGImageRelease(screen.image);
    editor = (Editor){0};
}
static CGPoint effectPoint(int button) {
    CGRect box = effectControl(editor.panelEffect, button);
    return CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box));
}
static void checkEffects(Surface *screen) {
    Drawing *d = &editor.drawing;
    perform(Spotlight);
    assert(editor.panelEffect == Spotlight);
    checkStylePanel(effectRect(Spotlight));
    gesture(screen, CGPointMake(200, 200), CGPointMake(320, 250));
    Mark *first = d->selected;
    assert(first && first->shape.dim == 65 && !first->shape.circular);
    gesture(screen, CGPointMake(400, 250), CGPointMake(480, 330));
    Mark *second = d->selected;
    clickCanvas(screen, effectPoint(EffectSecond));
    assert(second != first && second->shape.circular);
    CGPoint p = effectPoint(EffectSlider);
    gesture(screen, p, CGPointMake(p.x + 21, p.y));
    assert(first->shape.dim == 75 && second->shape.dim == 75);
    perform(Undo);
    assert(first->shape.dim == 65 && second->shape.dim == 65);
    perform(Redo);
    assert(first->shape.dim == 75 && second->shape.dim == 75);
    gesture(screen, CGPointMake(440, 290), CGPointMake(450, 300));
    assert(d->selected == second && second->shape.box.origin.x == 410);
    gesture(screen, handle(second->shape.box, 4), CGPointMake(510, 350));
    assert(second->shape.box.size.width == 100 && second->shape.box.size.height == 100);
    gesture(screen, handle(second->shape.box, 3), CGPointMake(530, 300));
    assert(second->shape.box.size.width == second->shape.box.size.height);
    clickCanvas(screen, effectPoint(EffectDelete));
    assert(!second->shape.tool && first->shape.tool == Spotlight);
    perform(Magnifier);
    assert(editor.panelEffect == Magnifier);
    clickCanvas(screen, CGPointMake(500, 300));
    Mark *lens = d->selected;
    assert(lens && lens->shape.zoom == 2);
    clickCanvas(screen, effectPoint(EffectSecond));
    assert(lens->shape.zoom == 3);
    perform(Undo);
    assert(lens->shape.zoom == 2);
    perform(Redo);
    gesture(screen, CGPointMake(500, 300), CGPointMake(520, 300));
    assert(d->selected == lens && CGRectGetMidX(lens->shape.box) == 520);
    p = markerGrip(lens->shape, screen->scale);
    gesture(screen, p, CGPointMake(p.x - 400, p.y + 400));
    assert(lens->shape.box.size.width == LensMin);
    perform(Undo);
    clickCanvas(screen, CGPointMake(520, 300));
    p = markerGrip(lens->shape, screen->scale);
    gesture(screen, p, CGPointMake(p.x + 10, p.y - 10));
    double size = lens->shape.box.size.width;
    assert(size > 144);
    p = effectPoint(EffectSlider);
    gesture(screen, p, CGPointMake(p.x - 30, p.y));
    assert(lens->shape.box.size.width == 118);
    perform(Undo);
    assert(lens->shape.box.size.width == size);
    perform(Redo);
    clickCanvas(screen, CGPointMake(520, 300));
    checkKey(kVK_Delete, 0);
    assert(!lens->shape.tool);
    perform(Undo);
    assert(lens->shape.tool == Magnifier);
    perform(SelectTool);
    clearDrawing(d);
    redraw(screen);
}
static void checkSketch(Surface *screen) {
    Drawing *d = &editor.drawing;
    assert(!sketchPref && !currentSketch());
    perform(Box);
    gesture(screen, CGPointMake(140, 140), CGPointMake(260, 220));
    Mark *stdBox = d->last;
    assert(stdBox && stdBox->shape.tool == Box && !stdBox->shape.sketch);
    // Open color popover with no selection: shared Sketch and Color persist across tools.
    perform(Color);
    assert(editor.palette);
    for (int i = StyleStandard; i <= StyleSketch; i++) {
        CGRect c = controlRect(i);
        assert(CGRectContainsRect(paletteRect(), c));
        assert(buttonAt(CGPointMake(CGRectGetMidX(c), CGRectGetMidY(c))) == i);
    }
    CGRect blackBtn = controlRect(ButtonCount + 7);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(blackBtn), CGRectGetMidY(blackBtn)));
    CGRect sketchBtn = controlRect(StyleSketch);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(sketchBtn), CGRectGetMidY(sketchBtn)));
    assert(sketchPref == 1 && !stdBox->shape.sketch);
    // Select existing mark and toggle its individual Sketch style via floating context EditStyle.
    d->selected = stdBox;
    selectionAction(EditStyle);
    assert(editor.palette);
    sketchBtn = controlRect(StyleSketch);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(sketchBtn), CGRectGetMidY(sketchBtn)));
    assert(stdBox->shape.sketch);
    // Undo restores Standard on the existing mark while shared sketchPref stays Sketch.
    perform(Undo);
    assert(!stdBox->shape.sketch && sketchPref == 1);
    perform(Redo);
    assert(stdBox->shape.sketch);
    // Switch across supported tools: both shared Color (black=7) and Sketch persist automatically.
    perform(Line);
    assert(currentStyle().color == 7);
    gesture(screen, CGPointMake(300, 160), CGPointMake(460, 160));
    Mark *skLine = d->last;
    assert(skLine->shape.tool == Line && skLine->shape.sketch && skLine->shape.style.color == 7 && skLine->shape.seed);
    perform(Arrow);
    assert(currentStyle().color == 7);
    gesture(screen, CGPointMake(300, 220), CGPointMake(460, 260));
    Mark *skArrow = d->last;
    assert(skArrow->shape.tool == Arrow && skArrow->shape.sketch);
    perform(Oval);
    gesture(screen, CGPointMake(500, 150), CGPointMake(620, 240));
    Mark *skOval = d->last;
    assert(skOval->shape.tool == Oval && skOval->shape.sketch);
    perform(Number);
    clickCanvas(screen, CGPointMake(660, 200));
    Mark *skNum = d->last;
    assert(skNum->shape.tool == Number && skNum->shape.sketch);
    // Unsupported tools ignore Sketch.
    perform(Pixelate);
    gesture(screen, CGPointMake(500, 300), CGPointMake(620, 380));
    Mark *pix = d->last;
    assert(pix->shape.tool == Pixelate && !pix->shape.sketch);
    perform(Spotlight);
    gesture(screen, CGPointMake(140, 300), CGPointMake(260, 380));
    Mark *spot = d->last;
    assert(spot->shape.tool == Spotlight && !spot->shape.sketch);
    // Curved Pencil and Highlight strokes must retain their curve height in Sketch mode.
    perform(Pencil);
    pencilPref = Freehand;
    mouseEvent(screen->window, LeftDown, CGPointMake(160, 260));
    mouseEvent(screen->window, Dragged, CGPointMake(220, 340));
    mouseEvent(screen->window, Dragged, CGPointMake(280, 360));
    mouseEvent(screen->window, Dragged, CGPointMake(340, 260));
    mouseEvent(screen->window, LeftUp, CGPointMake(340, 260));
    Mark *skPencil = d->last;
    assert(skPencil->shape.tool == Pencil && skPencil->shape.sketch);
    perform(Highlight);
    mouseEvent(screen->window, LeftDown, CGPointMake(160, 280));
    mouseEvent(screen->window, Dragged, CGPointMake(240, 350));
    mouseEvent(screen->window, Dragged, CGPointMake(320, 280));
    mouseEvent(screen->window, LeftUp, CGPointMake(320, 280));
    Mark *skHigh = d->last;
    assert(skHigh->shape.tool == Highlight && skHigh->shape.sketch);
    // MeasurePixels ruler ignores Sketch toggles and never pushes no-op undo entries.
    perform(Pencil);
    pencilPref = MeasurePixels;
    gesture(screen, CGPointMake(360, 290), CGPointMake(460, 290));
    Mark *ruler = d->last;
    assert(measuring(ruler->shape) && !ruler->shape.sketch);
    d->selected = ruler;
    Change *beforeRuler = d->undo;
    applyStyle(StyleSketch, 0);
    assert(!ruler->shape.sketch && d->undo == beforeRuler);
    pencilPref = Freehand;
    // Render twice and move: verify deterministic cached CGPathRef reuse and curve preservation.
    CGImageRef img1 = exportImage(screen, editor.crop);
    CGPathRef cachedBox = stdBox->sketchCache.path;
    CGPathRef cachedArrow = skArrow->sketchCache.path;
    CGPathRef cachedFill = skArrow->sketchCache.fill;
    CGPathRef cachedOval = skOval->sketchCache.path;
    assert(cachedBox && cachedArrow && cachedFill && cachedOval);
    assert(skPencil->sketchCache.path && CGPathGetPathBoundingBox(skPencil->sketchCache.path).size.height >= 60);
    assert(skHigh->sketchCache.path && CGPathGetPathBoundingBox(skHigh->sketchCache.path).size.height >= 40);
    stdBox->shape.box = CGRectOffset(stdBox->shape.box, 12, 8);
    CGImageRef img2 = exportImage(screen, editor.crop);
    assert(stdBox->sketchCache.path == cachedBox);
    assert(skArrow->sketchCache.path == cachedArrow && skArrow->sketchCache.fill == cachedFill);
    assert(skOval->sketchCache.path == cachedOval);
    CGImageRelease(img1);
    CGImageRelease(img2);
    // Picking a color while on SelectTool (Grip) syncs across drawing tools.
    d->selected = NULL;
    perform(SelectTool);
    assert(currentStyle().color == 7);
    perform(Color);
    assert(editor.palette);
    CGRect greenBtn = controlRect(ButtonCount + 3);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(greenBtn), CGRectGetMidY(greenBtn)));
    CGRect stdBtn = controlRect(StyleStandard);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(stdBtn), CGRectGetMidY(stdBtn)));
    assert(!sketchPref && skLine->shape.sketch && skArrow->shape.sketch);
    perform(Box);
    assert(currentStyle().color == 3);
    perform(Number);
    assert(currentStyle().color == 3);
    memset(styles, 0, sizeof styles);
    perform(SelectTool);
    clearDrawing(d);
    redraw(screen);
}
static void checkFill(Surface *screen) {
    Drawing *d = &editor.drawing;
    assert(!fillPref && currentFill() == FillNone);
    // Fill row is hidden for non-closed tools.
    perform(Line);
    assert(!showFill() && paletteRect().size.height == 184);
    perform(Arrow);
    assert(!showFill() && paletteRect().size.height == 184);
    // Fill row appears for supported closed shapes.
    perform(Box);
    assert(showFill() && paletteRect().size.height == 228);
    perform(Color);
    assert(editor.palette);
    for (int i = 0; i < FillCount; i++) {
        CGRect c = controlRect(FillButton + i);
        assert(CGRectContainsRect(paletteRect(), c));
        assert(buttonAt(CGPointMake(CGRectGetMidX(c), CGRectGetMidY(c))) == FillButton + i);
    }
    // Select Solid fill (red=0) and draw a Box; verify interior pixel and interior hit-test.
    CGRect solidBtn = controlRect(FillButton + FillSolid);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(solidBtn), CGRectGetMidY(solidBtn)));
    assert(fillPref == FillSolid);
    perform(Color);
    gesture(screen, CGPointMake(140, 140), CGPointMake(260, 220));
    Mark *solidBox = d->last;
    assert(solidBox && solidBox->shape.tool == Box && solidBox->shape.fill == FillSolid);
    assert(hitMark(d, CGPointMake(200, 180)) == solidBox);
    // Object and stroke erasers must hit filled interiors, and erasing only the border must keep the body.
    CGPathRef centerSweep = eraserSweep(CGPointMake(200, 180), CGPointMake(200, 180), 8);
    assert(touchesEraser(solidBox->shape, centerSweep, CGPathGetBoundingBox(centerSweep), false));
    assert(touchesEraser(solidBox->shape, centerSweep, CGPathGetBoundingBox(centerSweep), true));
    CGPathRelease(centerSweep);
    Shape borderCopy = solidBox->shape;
    CGPathRef edgeSweep = eraserSweep(CGPointMake(140, 140), CGPointMake(260, 140), 6);
    eraseInk(&borderCopy, edgeSweep);
    assert(borderCopy.tool == Box && borderCopy.erased);
    CGPathRelease(edgeSweep);
    releaseShape(borderCopy);
    // Translucent fill on Oval.
    perform(Oval);
    assert(showFill());
    perform(Color);
    CGRect transBtn = controlRect(FillButton + FillTranslucent);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(transBtn), CGRectGetMidY(transBtn)));
    perform(Color);
    gesture(screen, CGPointMake(300, 140), CGPointMake(420, 220));
    Mark *transOval = d->last;
    assert(transOval && transOval->shape.tool == Oval && transOval->shape.fill == FillTranslucent);
    assert(hitMark(d, CGPointMake(360, 180)) == transOval);
    // Hatched fill on Diamond in Sketch mode: verify cached hatch path reuse.
    perform(Diamond);
    perform(Color);
    CGRect sketchBtn = controlRect(StyleSketch);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(sketchBtn), CGRectGetMidY(sketchBtn)));
    CGRect hatchBtn = controlRect(FillButton + FillHatched);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(hatchBtn), CGRectGetMidY(hatchBtn)));
    perform(Color);
    gesture(screen, CGPointMake(460, 140), CGPointMake(580, 240));
    Mark *hatchDiamond = d->last;
    assert(hatchDiamond && hatchDiamond->shape.tool == Diamond && hatchDiamond->shape.fill == FillHatched &&
           hatchDiamond->shape.sketch);
    assert(hitMark(d, CGPointMake(520, 190)) == hatchDiamond);
    hatchDiamond->shape.angle = M_PI / 6;
    assert(hitMark(d, CGPointMake(520, 190)) == hatchDiamond);
    hatchDiamond->shape.angle = 0;
    CGImageRef img = exportImage(screen, editor.crop);
    unsigned char solidPx[4], transPx[4];
    sample(img, 200, 160, solidPx); // inside solid red box (crop starts at 100,100; 2x retina)
    sample(img, 520, 160, transPx); // inside translucent red oval
    assert(solidPx[0] > 200 && solidPx[2] < 120);
    assert(transPx[0] > 50 && transPx[2] > 140);
    CGPathRef cachedHatch = hatchDiamond->sketchCache.fill;
    assert(cachedHatch);
    hatchDiamond->shape.box = CGRectOffset(hatchDiamond->shape.box, 8, 4);
    CGImageRef img2 = exportImage(screen, editor.crop);
    assert(hatchDiamond->sketchCache.fill == cachedHatch);
    CGImageRelease(img);
    CGImageRelease(img2);
    // Individual edit + undo/redo on selected mark.
    d->selected = solidBox;
    selectionAction(EditStyle);
    assert(editor.palette && showFill());
    CGRect noneBtn = controlRect(FillButton + FillNone);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(noneBtn), CGRectGetMidY(noneBtn)));
    assert(solidBox->shape.fill == FillNone && fillPref == FillHatched);
    assert(!hitMark(d, CGPointMake(200, 180)));
    perform(Undo);
    assert(solidBox->shape.fill == FillSolid);
    perform(Redo);
    assert(solidBox->shape.fill == FillNone);
    // Reset defaults.
    d->selected = NULL;
    sketchPref = 0;
    fillPref = FillNone;
    memset(styles, 0, sizeof styles);
    perform(SelectTool);
    clearDrawing(d);
    redraw(screen);
}
