// Exercise native windows and the event path without capturing user content
// or writing to the general pasteboard.
#include <ImageIO/ImageIO.h>
#include <CoreText/CoreText.h>
#include <sys/stat.h>
#include <errno.h>
static int failLine, failSlotRead;
#define CTLineCreateWithAttributedString(s) (failLine && !--failLine ? NULL : CTLineCreateWithAttributedString(s))
#define lstat(path, st) (failSlotRead ? (failSlotRead = 0, errno = EIO, -1) : lstat(path, st))
enum ExportFault { NoFault, LabelFailure, ProviderFailure, ImageFailure, EncodeFailure, BoardFailure };
static enum ExportFault exportFault;
#define CGDataProviderCreateWithData(...)                                                                              \
    (exportFault == ProviderFailure ? NULL : CGDataProviderCreateWithData(__VA_ARGS__))
#define CGImageCreate(...) (exportFault == ImageFailure ? NULL : CGImageCreate(__VA_ARGS__))
#define CGImageDestinationFinalize(dest) (exportFault != EncodeFailure && CGImageDestinationFinalize(dest))
#include "screenshots/capture.c"
#undef lstat
#undef CTLineCreateWithAttributedString
#undef CGImageDestinationFinalize
#undef CGImageCreate
#undef CGDataProviderCreateWithData
#include <assert.h>

static void endDrag(void) { finishDrag(false); }
static int completions;
static void finished(void) { completions++; }

static CGImageRef fixture(double scale) {
    CGContextRef ctx = bitmap(900 * scale, 600 * scale);
    CGContextScaleCTM(ctx, scale, scale);
    ink(ctx, 6, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, 900, 600));
    ink(ctx, 4, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, 900, 200));
    ink(ctx, 7, 1);
    for (int i = 0; i < 100; i += 4)
        CGContextFillRect(ctx, CGRectMake(400 + i, 250, 2, 100));
    CGImageRef image = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return image;
}
static void sample(CGImageRef image, int x, int y, unsigned char pixel[4]) {
    CGContextRef ctx = bitmap(1, 1);
    CGContextDrawImage(ctx, CGRectMake(-x, -y, CGImageGetWidth(image), CGImageGetHeight(image)), image);
    memcpy(pixel, CGBitmapContextGetData(ctx), 4);
    CGContextRelease(ctx);
}
static void checkHandwriting(int scale, int face) {
    Surface screen = {.bounds = CGRectMake(0, 0, 512, 256), .scale = scale};
    Mark text = {.shape = {.tool = Text,
                           .text = CFSTR("hitesh"),
                           .textFormat = face,
                           .textSize = 159,
                           .angle = .22,
                           .style = {0, 2, 100},
                           .box = CGRectMake(56, 58, 400, 140)}};
    AnnotationScene scene = {.first = &text, .crop = screen.bounds};
    CGSize pixels = CGSizeMake(512 * scale, 256 * scale);
    CGContextRef preview = bitmap(pixels.width, pixels.height);
    CGContextScaleCTM(preview, scale, scale);
    CGContextRef output = selectionBitmap(screen.bounds.size, pixels, screen.bounds);
    for (int pass = 0; pass < 2; pass++) {
        CGContextRef ctx = pass ? output : preview;
        ink(ctx, 6, 1);
        CGContextFillRect(ctx, screen.bounds);
        renderAnnotations(ctx, &screen, &scene, pass, CGRectInfinite);
    }
    CGImageRef image = CGBitmapContextCreateImage(output);
    CFDataRef png = encodePNG(image);
    CGImageSourceRef source = CGImageSourceCreateWithData(png, NULL);
    CGImageRef decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    assert(CGImageGetWidth(decoded) == pixels.width && CGImageGetHeight(decoded) == pixels.height);
    CGContextClearRect(output, screen.bounds);
    CGContextDrawImage(output, screen.bounds, decoded);
    size_t bytes = CGBitmapContextGetBytesPerRow(preview) * CGBitmapContextGetHeight(preview);
    unsigned char *data = CGBitmapContextGetData(preview);
    assert(!memcmp(data, CGBitmapContextGetData(output), bytes));
    size_t inkPixels = 0, edges = 0;
    for (size_t i = 1; i < bytes; i += 4) {
        inkPixels += data[i] < 110;
        edges += data[i] > 110 && data[i] < 245;
    }
    assert(inkPixels > 1000 && edges > 100);
    CGImageRelease(decoded);
    CFRelease(source);
    CFRelease(png);
    CGImageRelease(image);
    CGContextRelease(output);
    CGContextRelease(preview);
}
static void checkAnnotationScene(int scale) {
    Surface screen = {.bounds = CGRectMake(0, 0, 100, 60)};
    Mark lineMark = {.shape = {.tool = Line, .style = {0, 2, 100}, .box = CGRectMake(5, 30, 90, 0)}};
    Mark mask = {.shape = {.tool = Pixelate, .privacy.mode = Redact, .box = CGRectMake(40.8, 20, 10, 20)},
                 .next = &lineMark};
    AnnotationScene scene = {.first = &mask, .editing = &lineMark, .crop = screen.bounds};
    for (int pass = 0; pass < 3; pass++) {
        CGContextRef ctx = bitmap(100 * scale, 60 * scale);
        CGContextScaleCTM(ctx, scale, scale);
        ink(ctx, 6, 1);
        CGContextFillRect(ctx, screen.bounds);
        // Hide the edited mark in preview, include it on export, then finish editing.
        if (pass == 2)
            scene.editing = NULL;
        renderAnnotations(ctx, &screen, &scene, pass == 1, CGRectInfinite);
        CGImageRef image = CGBitmapContextCreateImage(ctx);
        CGContextRelease(ctx);
        unsigned char pixel[4];
        sample(image, 20 * scale, 30 * scale, pixel);
        assert(pixel[0] == 255 && (pass == 0 ? pixel[1] == 255 : pixel[1] < 120));
        // The fractional edge stays opaque even under a later stroke.
        sample(image, (int)floor(40.8 * scale), 30 * scale, pixel);
        assert(!pixel[0] && !pixel[1] && !pixel[2] && pixel[3] == 255);
        CGImageRelease(image);
    }
}
static void gesture(Surface *screen, CGPoint a, CGPoint b) {
    pressAt(screen, a, false);
    drag(b, false);
    endDrag();
}
static void checkToolbarAppearance(void) {
    int previous = editor.hover;
    editor.hover = Oval;
    updateTint(Oval);
    for (int i = 0; i < 3; i++) {
        id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                            STR(i == 1 ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
        ONE(void, editor.active->window, "setAppearance:", id, appearance);
        MSG(void, editor.active->view, "display");
        id views[] = {editor.choices[Oval - Box], editor.buttons[Box], editor.buttons[Separator],
                      editor.buttons[Separator2]};
        for (int j = 0; j < 4; j++) {
            id view = views[j];
            void (^check)(void) = ^{
              id color = GET(CLS("NSColor"), "separatorColor");
              if (j < 2)
                  color = ONE(id, GET(CLS("NSColor"), j ? "systemBlueColor" : "labelColor"),
                              "colorWithAlphaComponent:", double, j ? .26 : .09);
              CGColorRef actual = MSG(CGColorRef, GET(view, "layer"), "backgroundColor");
              assert(actual && CGColorEqualToColor(actual, MSG(CGColorRef, color, "CGColor")));
            };
            ONE(void, GET(view, "effectiveAppearance"), "performAsCurrentDrawingAppearance:", id, (id)check);
        }
    }
    ONE(void, editor.active->window, "setAppearance:", id, NULL);
    editor.hover = previous;
    updateTint(Oval);
}
static void controls(void) {
    for (int i = 0; i < ButtonCount; i++) {
        if (i > Box && i <= Star)
            continue;
        if (tools[i].symbol) {
            assert(GET(editor.buttons[i], "image"));
            assert(GET(editor.buttons[i], "toolTip"));
        }
        CGRect box = buttonRect(i);
        if (!isDivider(i) && i != Grip)
            assert(box.size.width == 38 && box.size.height == 38);
        assert(buttonAt(CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box))) == (i == Box ? Shapes : i));
    }
    assert(CGRectGetMaxX(buttonRect(Pencil)) == CGRectGetMinX(buttonRect(Highlight)));
    assert(CGRectGetMaxX(buttonRect(Eraser)) < CGRectGetMinX(buttonRect(Crop)));
    CGRect original = editor.bar, crop = editor.crop;
    editor.bar.origin.y = 180;
    editor.crop = CGRectMake(0, 230, 900, 300);
    assert(CGRectGetMaxY(shapeRect()) < editor.bar.origin.y);
    editor.bar = original;
    editor.crop = crop;
    assert(GET(editor.toolbar, "superview") == editor.active->view);
    assert(CFStringFind((CFStringRef)GET(editor.buttons[Copy], "toolTip"), CFSTR("⌘C"), 0).location != kCFNotFound);
    for (int i = Box; i <= Star; i++) {
        perform(Shapes);
        assert(editor.shapes && editor.shapePanel && CGRectContainsRect(editor.active->bounds, shapeRect()));
        assert(GET(editor.choices[i - Box], "image"));
        CGRect choice = shapeChoice(i);
        pressAt(editor.active, CGPointMake(CGRectGetMidX(choice), CGRectGetMidY(choice)), false);
        assert((int)editor.tool == i && !editor.shapes && !editor.shapePanel);
        perform(i);
    }
    CGRect bar = editor.bar;
    perform(Shapes);
    // Refreshing unchanged controls must reuse their native views.
    id toolbar = editor.toolbar, panel = editor.shapePanel;
    id button = editor.buttons[Box], choice = editor.choices[Oval - Box];
    unsigned long count = MSG(unsigned long, GET(editor.active->view, "subviews"), "count");
    syncToolbar();
    assert(editor.toolbar == toolbar && editor.shapePanel == panel);
    assert(editor.buttons[Box] == button && editor.choices[Oval - Box] == choice);
    assert(MSG(unsigned long, GET(editor.active->view, "subviews"), "count") == count);
    checkToolbarAppearance();
    perform(Grip);
    assert(!editor.shapePanel && !editor.shapes);
    editor.start = bar.origin;
    drag(CGPointMake(100, 8), false);
    endDrag();
    assert(CGRectEqualToRect(rect(editor.toolbar, "frame"), editor.bar));
    assert(editor.bar.origin.x == 100 && editor.bar.origin.y == 8);
    assert(CGRectGetMinY(shapeRect()) > CGRectGetMaxY(editor.bar));
    perform(Color);
    assert(editor.palette);
    perform(ButtonCount + 2);
    assert(editor.palette && currentStyle().color == 2);
    perform(Color);
    memset(styles, 0, sizeof styles);
}
static void checkKeyChars(long type, unsigned short code, unsigned long mods, const char *chars) {
    id event =
        ((id (*)(id, SEL, long, CGPoint, unsigned long, double, long, id, id, id, BOOL, unsigned short))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:"
                             "charactersIgnoringModifiers:isARepeat:keyCode:"),
            type, CGPointZero, mods, 0, MSG(long, editor.active->window, "windowNumber"), NULL, STR(chars), STR(chars),
            NO, code);
    assert(!route(event));
}
static void checkKeyEvent(long type, unsigned short code, unsigned long mods) { checkKeyChars(type, code, mods, ""); }
static void checkKey(unsigned short code, unsigned long mods) { checkKeyEvent(KeyDown, code, mods); }
static void checkStrokeResize(Surface *screen, CGPoint midpoint, CGPoint corner) {
    Mark *stroke = editor.drawing.last;
    CGRect original = stroke->shape.box;
    pressAt(screen, midpoint, false);
    endDrag();
    assert(editor.drawing.selected == stroke);
    gesture(screen, handle(original, 4), corner);
    CGRect resized = between(original.origin, corner);
    if (!resized.size.height)
        resized.size.height = original.size.height;
    CGPoint center = CGPointMake(CGRectGetMidX(resized), CGRectGetMidY(resized));
    assert(CGRectEqualToRect(stroke->shape.box, resized));
    assert(hitMark(&editor.drawing, center) == stroke);
    perform(Undo);
    assert(CGRectEqualToRect(stroke->shape.box, original));
    assert(hitMark(&editor.drawing, midpoint) == stroke);
    perform(Redo);
    assert(CGRectEqualToRect(stroke->shape.box, resized));
    assert(hitMark(&editor.drawing, center) == stroke);
}
static void mouseEvent(id window, long type, CGPoint p) {
    long number = MSG(long, window, "windowNumber");
    id event = ((id (*)(id, SEL, long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
        (id)CLS("NSEvent"),
        sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:"
                         "windowNumber:context:eventNumber:clickCount:pressure:"),
        type, p, 0, 0, number, NULL, 1, 1, 1.f);
    route(event);
}
static void clickWindow(id window, CGPoint p) {
    mouseEvent(window, LeftDown, p);
    mouseEvent(window, LeftUp, p);
}
static void clickCanvas(Surface *screen, CGPoint p) { clickWindow(screen->window, p); }
static void checkMoveGesture(Surface *screen) {
    Drawing *drawing = &editor.drawing;
    assert(!drawing->first && !drawing->undo);
    CGRect initial = CGRectMake(100, 100, 80, 60);
    Mark *mark = addMark(drawing, (Shape){.tool = Box, .box = initial, .style = {0, 1, 100}});
    Change *created = drawing->undo;
    CGPoint start = CGPointMake(100, 130);
    clickCanvas(screen, start);
    assert(drawing->selected == mark && drawing->undo == created);
    // Press away from the selected mark's resize handles.
    mouseEvent(screen->window, LeftDown, CGPointMake(100, 115));
    assert(editor.gesture == MoveMark);
    mouseEvent(screen->window, Dragged, CGPointMake(110, 125));
    Change *move = drawing->undo;
    assert(move != created && move->next == created);
    mouseEvent(screen->window, Dragged, CGPointMake(130, 135));
    mouseEvent(screen->window, LeftUp, CGPointMake(130, 135));
    assert(editor.gesture == Idle && drawing->undo == move);
    assert(CGRectEqualToRect(mark->shape.box, CGRectOffset(initial, 30, 20)));
    perform(Undo);
    assert(CGRectEqualToRect(mark->shape.box, initial));
    perform(Redo);
    assert(CGRectEqualToRect(mark->shape.box, CGRectOffset(initial, 30, 20)));
    clearDrawing(drawing);
    redraw(screen);
}
static void checkStylePanel(CGRect frame) {
    id panel = editor.stylePanel, content = editor.styleContent;
    assert(panel && content && GET(content, "superview") == panel);
    assert(MSG(long, panel, "material") == MSG(long, editor.toolbar, "material"));
    assert(MSG(long, panel, "blendingMode") == MSG(long, editor.toolbar, "blendingMode"));
    assert(MSG(double, GET(panel, "layer"), "cornerRadius") == 22);
    assert(CGRectEqualToRect(rect(panel, "frame"), frame));
    assert(CGRectEqualToRect(rect(content, "bounds"), frame));
    syncToolbar();
    assert(editor.stylePanel == panel && editor.styleContent == content);
}
static void checkStyles(Surface *screen) {
    perform(Highlight);
    assert(currentStyle().color == 2 && currentStyle().opacity == 35);
    pressAt(screen, CGPointMake(60, 220), false);
    drag(CGPointMake(180, 230), true);
    endDrag();
    Mark *mark = editor.drawing.last;
    assert(mark->shape.box.size.height == 0);
    assert(hitMark(&editor.drawing, CGPointMake(100, 229)) == mark);
    CGImageRef image = exportImage(screen, editor.crop);
    unsigned char pixel[4];
    sample(image, 70, 180, pixel);
    assert(pixel[0] == 255 && pixel[1] > 245 && abs(pixel[2] - 168) <= 1);
    CGImageRelease(image);
    clickCanvas(screen, CGPointMake(100, 220));
    assert(editor.drawing.selected == mark);
    perform(Color);
    checkStylePanel(paletteRect());
    assert(CGRectGetMinY(paletteRect()) > CGRectGetMaxY(editor.bar));
    for (int i = ButtonCount; i <= Slider; i++) {
        CGRect control = controlRect(i);
        assert(buttonAt(CGPointMake(CGRectGetMidX(control), CGRectGetMidY(control))) == i);
    }
    MSG(void, screen->window, "display");
    CGRect wide = controlRect(StrokeButton + 2);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(wide), CGRectGetMidY(wide)));
    assert(mark->shape.style.width == 2);
    Change *previous = editor.drawing.undo;
    CGRect track = controlRect(Slider);
    pressAt(screen, CGPointMake(CGRectGetMidX(track), CGRectGetMidY(track)), false);
    assert(mark->shape.style.opacity == 50);
    drag(CGPointMake(CGRectGetMaxX(track), 0), false);
    assert(mark->shape.style.opacity == 100);
    drag(CGPointMake(track.origin.x + 96, 0), false);
    endDrag();
    assert(mark->shape.style.opacity == 60 && editor.drawing.undo->next == previous);
    perform(Undo);
    assert(mark->shape.style.opacity == 35 && mark->shape.style.width == 2);
    perform(Redo);
    assert(mark->shape.style.opacity == 60);
    perform(Pencil);
    assert(currentStyle().opacity == 100 && currentStyle().width == 1);
    pressAt(screen, CGPointMake(50, 90), false);
    drag(CGPointMake(100, 170), false);
    drag(CGPointMake(150, 90), false);
    endDrag();
    assert(CGRectGetMaxY(editor.drawing.last->shape.box) < 170);
    assert(hitMark(&editor.drawing, CGPointMake(100, 150)) == editor.drawing.last);
    perform(Highlight);
    assert(currentStyle().opacity == 60 && currentStyle().width == 2);
    perform(Oval);
    pressAt(screen, CGPointMake(210, 90), false);
    drag(CGPointMake(270, 130), true);
    endDrag();
    CGRect circle = editor.drawing.last->shape.box;
    assert(circle.size.width == 60 && circle.size.height == 60);
    CGPoint a = CGPointMake(200, 100);
    CGPoint tip = constrained(Arrow, a, CGPointMake(290, 160), editor.crop);
    assert(tip.x - a.x == tip.y - a.y);
    perform(Pencil);
    pressAt(screen, CGPointMake(50, 60), false);
    drag(CGPointMake(70, 85), false);
    drag(CGPointMake(110, 65), true);
    drag(CGPointMake(140, 80), false);
    endDrag();
    Mark *stroke = editor.drawing.last;
    assert(hitMark(&editor.drawing, CGPointMake(80, 60)) == stroke);
    assert(CGPointEqualToPoint(CGPathGetCurrentPoint(stroke->shape.path), CGPointMake(140, 80)));

    perform(Arrow);
    CGPoint start = CGPointMake(180, 145), corner = CGPointMake(260, 205);
    gesture(screen, start, corner);
    Mark *arrowMark = editor.drawing.last;
    clickCanvas(screen, start);
    assert(editor.drawing.selected == arrowMark);
    pressAt(screen, corner, false);
    drag(CGPointMake(260, 150), true);
    endDrag();
    assert(CGRectEqualToRect(arrowMark->shape.box, CGRectMake(180, 145, 80, 0)));

    perform(Color);
    clickCanvas(screen, CGPointMake(CGRectGetMidX(track), CGRectGetMidY(track)));
    assert(arrowMark->shape.style.opacity == 50);
    image = exportImage(screen, editor.crop);
    sample(image, 180, 105, pixel);
    assert(abs(pixel[0] - 147) <= 2 && abs(pixel[2] - 176) <= 2);
    CGImageRelease(image);
    perform(Color);
    pressAt(screen, CGPointMake(260, 145), false);
    drag(CGPointMake(185, 205), true);
    endDrag();
    assert(CGRectEqualToRect(arrowMark->shape.box, CGRectMake(180, 145, 0, 60)));

    perform(Pixelate);
    clickCanvas(screen, CGPointMake(210, 110));
    assert(styleTool() == Oval);
    perform(Color);
    assert(editor.palette);
    checkKey(kVK_Delete, 0);
    assert(!editor.palette && !editor.drawing.selected && styleTool() == Pixelate);
    editor.bar.origin.y = 550;
    perform(Shapes);
    assert(CGRectGetMaxY(shapeRect()) < editor.bar.origin.y);
    assert(CGRectEqualToRect(rect(editor.shapePanel, "frame"), shapeRect()));
    perform(Shapes);
    assert(CGRectGetMaxY(paletteRect()) < editor.bar.origin.y);
    checkKey(kVK_ANSI_X, 0);
}
#include "capture/scrolling.h"
#include "capture/drawing_tools.h"
#include "capture/selection_eraser.h"
#include "capture/crop_effects_sketch.h"
#include "capture/editor.h"
#include "capture/history.h"
static void checkOverlayReadout(void) {
    Surface screen = {.bounds = CGRectMake(0, 0, 900, 600), .scale = 1, .image = fixture(1)};
    CGContextRef ctx = bitmap(900, 600);
    CGPathRef mask = dimMaskPath(screen.bounds, CGRectMake(200, 200, 500, 200));
    assert(CGPathContainsPoint(mask, NULL, CGPointMake(10, 10), true));
    assert(!CGPathContainsPoint(mask, NULL, CGPointMake(450, 300), true));
    CGPathRelease(mask);
    editor.pointer = CGPointMake(300, 300);
    drawReadout(ctx, &screen, CGRectMake(0, 0, 10, 10));
    assert(!editor.readoutAttributes);
    drawReadout(ctx, &screen, readoutRect(&screen));
    CFDictionaryRef attributes = editor.readoutAttributes;
    assert(attributes);
    editor.pointer.x += 20;
    drawReadout(ctx, &screen, readoutRect(&screen));
    assert(editor.readoutAttributes == attributes);
    CFRelease(attributes);
    editor.readoutAttributes = NULL;
    editor.pointer = CGPointZero;
    CGContextRelease(ctx);
    CGImageRelease(screen.image);
}

static void checkStyleTransfer(void) {
    unsigned char data[256];
    styles[Pencil] = (InkStyle){4, 2, 70};
    styles[Highlight] = (InkStyle){1, 0, 45};
    markerPrefs.style = Ring;
    markerPrefs.size = 2;
    privacyPrefs.mode = Blur;
    privacyPrefs.strength[Blur] = 84;
    pencilPref = DottedPen;
    arrowPref = ElbowArrow;
    eraserPrefs.stroke = 1;
    eraserPrefs.size = 48;
    unsigned char originalFormat = defaultFormat, originalSize = defaultSize;
    defaultFormat = BoldFace | ItalicFace;
    defaultSize = 42;
    sketchPref = 1;
    fillPref = FillHatched;
    size_t size = captureStyles(data, sizeof data);
    defaultFormat = originalFormat;
    defaultSize = originalSize;
    sketchPref = 0;
    fillPref = FillNone;
    eraserPrefs.stroke = eraserPrefs.size = 0;
    pencilPref = Freehand;
    arrowPref = FilledArrow;
    privacyPrefs.mode = Mosaic;
    privacyPrefs.strength[Blur] = 50;
    assert(size == StyleBytes && !captureStyles(data, size - 1));
    memset(styles, 0, sizeof styles);
    restoreCaptureStyles(data, size - 1);
    assert(!styles[Pencil].opacity);
    assert(defaultFormat == originalFormat && defaultSize == originalSize);
    markerPrefs.style = SolidCircle;
    markerPrefs.size = 1;
    unsigned char corrupt[StyleBytes];
    for (int fill = 0x7f; fill <= 0xff; fill += 0x80) {
        memset(corrupt, fill, sizeof corrupt);
        restoreCaptureStyles(corrupt, sizeof corrupt);
        for (int i = 0; i <= Eraser; i++) {
            assert((unsigned)styles[i].color < ColorCount && (unsigned)styles[i].width < 3);
            assert((unsigned)styles[i].opacity <= 100);
        }
        assert((unsigned)markerPrefs.style <= PlainNumber && (unsigned)markerPrefs.size < 3);
        assert(fillPref < FillCount);
    }
    restoreCaptureStyles(data, size);
    assert(!styles[Grip].opacity);
    assert(defaultFormat == (BoldFace | ItalicFace) && defaultSize == 42 && sketchPref == 1 && fillPref == FillHatched);
    defaultFormat = originalFormat;
    defaultSize = originalSize;
    sketchPref = 0;
    fillPref = FillNone;
    assert(eraserPrefs.stroke == 1 && eraserPrefs.size == 48);
    eraserPrefs.stroke = 0;
    eraserPrefs.size = 24;
    assert(pencilPref == DottedPen);
    pencilPref = Freehand;
    assert(arrowPref == ElbowArrow);
    arrowPref = FilledArrow;
    assert(markerPrefs.style == Ring && markerPrefs.size == 2);
    assert(privacyPrefs.mode == Blur && privacyPrefs.strength[Blur] == 84);
    privacyPrefs.mode = Mosaic;
    privacyPrefs.strength[Blur] = 50;
    markerPrefs.style = SolidCircle;
    markerPrefs.size = 1;
    assert(!memcmp(data, styles, sizeof styles));
    memset(styles, 0, sizeof styles);
}

int main(void) {
    checkStyleTransfer();
    for (int scale = 1; scale <= 2; scale++) {
        checkHandwriting(scale, ExcaliFace);
        checkHandwriting(scale, PatrickFace);
    }
    checkAnnotationScene(1);
    checkAnnotationScene(2);
    checkEffectPixels(1);
    checkEffectPixels(2);
    char home[] = "/tmp/orbit-history.XXXXXX", library[PATH_MAX], support[PATH_MAX], folder[PATH_MAX];
    assert(mkdtemp(home));
    snprintf(library, sizeof library, "%s/Library", home);
    snprintf(support, sizeof support, "%s/Library/Application Support", home);
    snprintf(folder, sizeof folder, "%s/Library/Application Support/Orbit", home);
    assert(!mkdir(library, 0700) && !mkdir(support, 0700) && initShotFolder(home));
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    id app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    if (__builtin_available(macOS 14.0, *)) {
        id bundle = ONE(id, CLS("NSBundle"), "bundleWithPath:", id,
                        STR("/System/Library/Frameworks/ScreenCaptureKit.framework"));
        assert(MSG(BOOL, bundle, "load") && CLS("SCScreenshotManager"));
        assert(class_getClassMethod(CLS("SCScreenshotManager"),
                                    sel_registerName("captureImageWithFilter:configuration:completionHandler:")));
    }
    checkComposition();
    checkOverlayReadout();
    editor = (Editor){.finished = finished, .screens = calloc(2, sizeof(Surface)), .count = 2, .hover = -1};
    editor.icon = ONE(id, CLS("NSImage"), "imageNamed:", id, STR("NSInfo"));
    unsigned token = ++generation;
    for (int i = 0; i < 2; i++) {
        Surface *screen = &editor.screens[i];
        screen->scale = 1 + i;
        screen->bounds = CGRectMake(0, 0, 900, 600);
        screen->frame = CGRectOffset(screen->bounds, -20000 + i * 900, 0);
    }
    prepareEditor();
    // Simulate a display under the pointer while keeping the actual windows offscreen.
    CGRect offscreen = editor.screens[0].frame;
    CGPoint mouse = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    editor.screens[0].frame.origin = CGPointMake(mouse.x - 450, mouse.y - 300);
    startSelection();
    id prepared = editor.screens[0].window;
    assert(!singleDisplayConfig());
    assert(prepared && editor.screens[1].window && editor.monitor);
    assert(editor.aim == editor.screens);
    // AppKit can restore the arrow during activation without sending a mouse move.
    MSG(void, GET(CLS("NSCursor"), "arrowCursor"), "set");
    ((void (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSNotificationCenter"), "defaultCenter"),
                                              sel_registerName("postNotificationName:object:"),
                                              STR("NSApplicationDidBecomeActiveNotification"), app);
    id cursor = captureCursor();
    assert(cursor && GET(CLS("NSCursor"), "currentCursor") == cursor);
    CGSize cursorSize = MSG(CGSize, GET(cursor, "image"), "size");
    assert(CGSizeEqualToSize(cursorSize, CGSizeMake(25, 25)));
    assert(CGPointEqualToPoint(MSG(CGPoint, cursor, "hotSpot"), CGPointMake(12.5, 12.5)));
    editor.screens[0].frame = offscreen;
    // The second display finishes first. Late replies from the previous
    // session must neither start acquisition nor complete the first display.
    CGImageRef retina = fixture(2);
    received(token, 1, retina);
    captureDisplays(NULL, token - 1);
    received(token - 1, 0, retina);
    assert(editor.ready == 1 && editor.monitor && editor.awaitingFrames);
    for (size_t i = 0; i < editor.count; i++)
        assert(!MSG(BOOL, editor.screens[i].window, "isOpaque"));
    assert(!editor.screens[0].image && editor.screens[1].image == retina);
    CGImageRelease(retina);
    CGImageRef standard = fixture(1);
    received(token, 0, standard);
    assert(!editor.awaitingFrames && MSG(BOOL, prepared, "isOpaque"));
    CGImageRelease(standard);
    assert(editor.ready == 2 && editor.screens[1].window);
    assert(editor.monitor && editor.screens[0].window == prepared);
    // Mouse moves can arrive in the key window's coordinates across displays.
    Surface *first = editor.screens, *second = first + 1;
    mouseEvent(first->window, Moved, CGPointMake(1000, 300));
    assert(editor.aim == second && CGSizeEqualToSize(readoutValues(second), CGSizeMake(200, 600)));
    mouseEvent(second->window, Moved, CGPointMake(-100, 300));
    assert(editor.aim == first && CGSizeEqualToSize(readoutValues(first), CGSizeMake(800, 300)));
    CGRect saved = second->frame;
    second->frame = CGRectOffset(first->frame, -50, 600);
    mouseEvent(first->window, Moved, CGPointMake(50.5, 700));
    assert(editor.aim == second && CGSizeEqualToSize(readoutValues(second), CGSizeMake(201, 1000)));
    second->frame = saved;
    CGPoint edgeLocal;
    assert(surfaceAtPoint(CGPointMake(CGRectGetMaxX(second->frame), CGRectGetMaxY(second->frame)), &edgeLocal) ==
           second);
    assert(CGPointEqualToPoint(edgeLocal, CGPointMake(second->frame.size.width, second->frame.size.height)));
    // Windowless fallback must still complete LeftDown -> Dragged -> LeftUp without stranding SelectArea.
    CGRect firstSaved = first->frame;
    CGPoint realMouse = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    first->frame = CGRectMake(realMouse.x - 100, realMouse.y - 100, 900, 600);
    mouseEvent(NULL, LeftDown, CGPointZero);
    assert(editor.gesture == SelectArea && editor.active == first);
    mouseEvent(NULL, Dragged, CGPointZero);
    assert(editor.gesture == SelectArea);
    mouseEvent(NULL, LeftUp, CGPointZero);
    assert(editor.gesture == Idle && CGRectIsEmpty(editor.crop));
    first->frame = firstSaved;
    for (int i = 0; i < 2; i++) {
        Surface *screen = &editor.screens[i];
        mouseEvent(screen->window, Moved, CGPointMake(212, 400.5));
        assert(editor.aim == screen);
        assert(CGSizeEqualToSize(readoutValues(screen), i ? CGSizeMake(424, 399) : CGSizeMake(212, 199)));
        MSG(void, screen->view, "displayIfNeeded");
        mouseEvent(screen->window, Moved, CGPointMake(899, 1));
        assert(CGRectContainsRect(screen->bounds, readoutRect(screen)));
        clickCanvas(screen, CGPointMake(400, 300));
        assert(editor.aim == screen && CGRectIsEmpty(editor.crop));
    }
    mouseEvent(editor.screens->window, LeftDown, CGPointMake(330, 240));
    mouseEvent(editor.screens->window, Dragged, CGPointMake(30, 40));
    assert(editor.aim == editor.screens && editor.gesture == SelectArea);
    assert(CGSizeEqualToSize(readoutValues(editor.aim), CGSizeMake(300, 200)));
    MSG(void, editor.aim->view, "displayIfNeeded");
    mouseEvent(editor.screens->window, LeftUp, CGPointMake(30, 40));
    assert(!editor.aim && editor.gesture == Idle);
    assert(!MSG(BOOL, editor.active->dimLayer, "isHidden") && MSG(CGPathRef, editor.active->dimLayer, "path"));
    CGRect beforeShift = rect(editor.active->overlay, "frame");
    MSG(void, editor.active->overlay, "displayIfNeeded");
    ONE(void, editor.active->overlay, "setFrameOrigin:", CGPoint,
        CGPointMake(beforeShift.origin.x + 1, beforeShift.origin.y));
    ONE(void, editor.active->overlay, "setNeedsDisplay:", BOOL, NO);
    MSG(void, GET(editor.active->overlay, "layer"), "displayIfNeeded");
    syncSurface(editor.active);
    assert(MSG(BOOL, editor.active->overlay, "needsDisplay") ||
           MSG(BOOL, GET(editor.active->overlay, "layer"), "needsDisplay"));
    assert(pixelRect(editor.active, editor.crop).size.width == 300);
    checkMoveGesture(editor.screens);
    checkStyles(editor.screens);
    id board = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    MSG(void, editor.board, "release");
    editor.board = GET(board, "retain");
    checkEditor(&editor.screens[1]);
    unsigned long captureBehavior = MSG(unsigned long, editor.active->window, "collectionBehavior");
    checkKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
    assert(!captureActive() && !editor.screens && !editor.monitor && completions == 0);
    assert(copyNotice && MSG(BOOL, copyNotice, "ignoresMouseEvents"));
    assert(MSG(unsigned long, copyNotice, "collectionBehavior") == captureBehavior);
    for (int i = 0; i < 20 && !completions; i++)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, .05, false);
    assert(!copyNotice && completions == 1);
    id png = ONE(id, board, "dataForType:", id, STR("public.png"));
    CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)png, NULL);
    assert(source);
    CGImageRef decoded = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    assert(CGImageGetWidth(decoded) == 1400 && CGImageGetHeight(decoded) == 800);
    CGImageRelease(decoded);
    CFRelease(source);
    MSG(void, board, "releaseGlobally");
    editor = (Editor){.finished = finished, .screens = calloc(1, sizeof(Surface)), .count = 1, .hover = -1};
    editor.screens->bounds = CGRectMake(0, 0, 900, 600);
    editor.screens->frame = CGRectOffset(editor.screens->bounds, -20000, 0);
    editor.screens->scale = 1;
    CGImageRef image = fixture(1);
    prepareEditor();
    startSelection();
    if (__builtin_available(macOS 26.0, *)) {
        Surface *screen = editor.screens;
        CGRect savedFrame = screen->frame;
        assert(!singleDisplayConfig());
        screen->frame = screen->bounds;
        screen->scale = 2;
        id config = singleDisplayConfig();
        assert(config && !MSG(BOOL, config, "showsCursor"));
        assert(MSG(long, config, "width") == 1800 && MSG(long, config, "height") == 1200);
        assert(MSG(long, config, "dynamicRange") == 0);
        MSG(void, config, "release");
        screen->frame = savedFrame;
        screen->scale = 1;
    }
    receivedSingleDisplay(generation - 1, NULL);
    assert(!editor.ready && editor.monitor && editor.awaitingFrames);
    mouseEvent(editor.screens->window, LeftDown, CGPointMake(100, 100));
    mouseEvent(editor.screens->window, Dragged, CGPointMake(720, 460));
    mouseEvent(editor.screens->window, LeftUp, CGPointMake(720, 460));
    assert(!editor.toolbar && CGRectEqualToRect(editor.crop, CGRectMake(100, 100, 620, 360)));
    receivedSingleDisplay(++generation, image);
    assert(editor.ready == 1 && editor.monitor);
    CGImageRelease(image);
    assert(editor.toolbar && CGRectEqualToRect(editor.crop, CGRectMake(100, 100, 620, 360)));
    choosePencil(MeasurePixels);
    gesture(editor.active, CGPointMake(160, 270), CGPointMake(310, 270));
    assert(pixelLength(editor.drawing.last->shape, editor.active) == 150);
    clearDrawing(&editor.drawing);
    pencilPref = Freehand;
    perform(Text);
    assert(!editor.drawing.selected);
    pressAt(editor.active, CGPointMake(180, 220), false);
    assert(editor.draft);
    CGRect savedCrop = editor.crop;
    editor.crop = CGRectMake(180, 220, 10, 10);
    startText(CGPointMake(185, 225), NULL);
    assert(!CGRectIsNull(draftInner()) && !CGRectIsEmpty(draftInner()));
    MSG(void, editor.active->window, "display");
    clickCanvas(editor.active, CGPointMake(185, 225));
    assert(editor.draft);
    editor.crop = savedCrop;
    checkKey(kVK_Escape, 0);
    assert(!captureActive() && !editor.screens && !editor.monitor && !editor.draft && !editor.field &&
           completions == 2);
    received(token, 1, NULL);
    cancelCapture();
    assert(completions == 2);
    // Escape must discard a queued copy and any late frame.
    editor = (Editor){.finished = finished, .screens = calloc(1, sizeof(Surface)), .count = 1, .hover = -1};
    editor.screens->bounds = CGRectMake(0, 0, 900, 600);
    editor.screens->frame = offscreen;
    editor.screens->scale = 1;
    token = ++generation;
    prepareEditor();
    startSelection();
    mouseEvent(editor.screens->window, LeftDown, CGPointMake(30, 40));
    mouseEvent(editor.screens->window, LeftUp, CGPointMake(150, 140));
    assert(CGRectEqualToRect(editor.crop, CGRectMake(30, 40, 120, 100)));
    checkKey(kVK_ANSI_C, kCGEventFlagMaskCommand);
    assert(editor.copyWhenReady && !copyNotice);
    checkKey(kVK_Escape, 0);
    receivedSingleDisplay(token, NULL);
    assert(!captureActive() && !editor.monitor && !editor.activationObserver && !copyNotice && completions == 3);
    checkGallery(home, library);
    assert(!mkdir(shotFolder, 0700));
    checkAmbiguousScroll();
    checkScrollLines();
    checkScrollContrast();
    for (int i = 0; i < 4; i++)
        checkScrollChrome(i & 1, i & 2);
    checkScrollOutput(false, false);
    checkScrollOutput(false, true);
    checkScrollOutput(true, false);
    checkScrollOutput(true, true);
    Shot shots[ShotLimit];
    assert(listShots(shots) == 4);
    char path[PATH_MAX];
    for (int i = 0; i < 4; i++)
        assert(shotPath(shots[i].slot, path) && !unlink(path));
    assert(!rmdir(shotFolder));
    assert(!rmdir(folder) && !rmdir(support) && !rmdir(library) && !rmdir(home));
    MSG(void, pool, "drain");
    puts("Capture geometry, rendering, editing, history and cleanup passed");
}
