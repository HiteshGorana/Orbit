#include "screenshots/capture.h"
#include "shared/ui.h"
#include "screenshots/annotations/annotations.h"
#include "screenshots/annotations/sketch.h"
#include "screenshots/editor/crop.h"
#include "screenshots/toolbar/toolbar.h"
#include "screenshots/editor/readout.h"
#include <Carbon/Carbon.h>
#include "screenshots/annotations/text_format.h"
#include "screenshots/export/image_export.h"
#include <dispatch/dispatch.h>
#include <stdio.h>

typedef struct {
    CGRect frame, bounds;
    CGDirectDisplayID display;
    double scale;
    CGImageRef image, effects[2][17];
    id window, view, dimLayer, overlay;
    CGRect dimCrop;
    bool bgShown;
} Surface;
enum Gesture {
    Idle,
    SelectArea,
    MoveArea,
    ResizeArea,
    MoveBar,
    Draw,
    MoveMark,
    ResizeMark,
    RotateMark,
    ResizeDraft,
    AdjustOpacity,
    AdjustEffect,
    AdjustStrength,
    AdjustEraser,
    Erase
};
enum { ActionCount = 6 };
typedef struct {
    Surface *screens, *active, *aim;
    CGPoint pointer;
    CFDictionaryRef readoutAttributes;
    size_t count, ready;
    id monitor, activationObserver, field, previous, icon, board;
    CFMachPortRef tap;
    CFRunLoopSourceRef tapSource;
    double mainHeight;
    bool tapAimed;
    // Borrowed from the window. Reloading the gallery leaves these views in place.
    struct {
        id bar, body, select, copy, header, close, exit;
    } history;
    CFMutableStringRef draft;
    CGRect draftBox;
    double draftSize, draftStartSize;
    int draftFormat;
    id stylePanel, styleContent, effectButtons[3];
    enum Tool panelEffect;
    bool circular;
    int lensSize, zoom, dim;
    id formatPanel, formatButtons[5], formatValues[2];
    id cropPanel, ratioPanel, cropButtons[4 + RatioCount], ratioLabel;
    CGRect cropStart, ratioBase;
    int ratio;
    bool cropping, choosingRatio;
    bool trackingMenu, awaitingFrames, copyWhenReady;
    CFIndex caret;
    bool draftAll;
    id contextPanel, actions[ActionCount], swatch, layerPanel, rows[LayerCount];
    int contextColor, toolbarColor;
    bool layers, contextLocked;
    id markerPanel, markerIcons[4], segments, startField, resetButton;
    bool markers, editingStart, editingNumber;
    unsigned sequence;
    uint32_t sketchSeed;
    int startNumber;
    id eraserSlider;
    Mark *eraseTarget;
    Change *eraseGroup;
    bool erasePreview;
    id strokePanel, strokeIcons[ArrowCount];
    enum Tool strokeMenu, displayedMenu;
    id toolbar, shapePanel, buttons[ButtonCount], choices[Star - Box + 1];
    void (*finished)(void);
    Drawing drawing;
    CGRect crop, bar, initial;
    CGPoint start, lastSample;
    double initialAngle, initialBend;
    enum Gesture gesture;
    enum Tool tool;
    int hover, handle;
    bool privacy, palette, shapes, placed, changed, straight;
    CFStringRef scrollError; // Static error message until the next gesture.
} Editor;
static Editor editor;
static _Atomic unsigned generation;

static const double colors[][3] = {{1, .36, .38}, {1, .62, .12}, {1, .94, .02}, {.25, .88, .45},
                                   {.15, .63, 1}, {.75, .48, 1}, {1, 1, 1},     {0, 0, 0}};
enum { ColorCount = sizeof colors / sizeof colors[0] };
#include "screenshots/editor/capture_styles.h"

static void syncToolbar(void);
static void syncSurface(Surface *screen);
static void redraw(Surface *screen) {
    if (!editor.awaitingFrames && screen == editor.active && screen)
        syncToolbar();
    if (screen->overlay) {
        syncSurface(screen);
        ONE(void, screen->overlay, "setNeedsDisplay:", BOOL, YES);
    } else
        ONE(void, screen->view, "setNeedsDisplay:", BOOL, YES);
}
static void invalidate(Surface *screen, CGRect region) {
    CGRect box = CGRectInset(region, -18, -18);
    if (screen->overlay) {
        syncSurface(screen);
        if (!MSG(BOOL, screen->overlay, "isHidden")) {
            CGPoint o = rect(screen->overlay, "frame").origin;
            ONE(void, screen->overlay, "setNeedsDisplayInRect:", CGRect, CGRectOffset(box, -o.x, -o.y));
        }
    } else
        ONE(void, screen->view, "setNeedsDisplayInRect:", CGRect, box);
}
static void ink(CGContextRef ctx, int color, double alpha) {
    const double *c = colors[color];
    CGContextSetRGBFillColor(ctx, c[0], c[1], c[2], alpha);
    CGContextSetRGBStrokeColor(ctx, c[0], c[1], c[2], alpha);
}
static void rounded(CGContextRef ctx, CGRect box, double radius) {
    CGPathRef path = CGPathCreateWithRoundedRect(box, radius, radius, NULL);
    CGContextAddPath(ctx, path);
    CGContextFillPath(ctx);
    CGPathRelease(path);
}
static void line(CGContextRef ctx, double x, double y, double u, double v) {
    CGContextMoveToPoint(ctx, x, y);
    CGContextAddLineToPoint(ctx, u, v);
    CGContextStrokePath(ctx);
}

#include "screenshots/annotations/annotation_render.h"

static AnnotationScene annotationScene(void) {
    Mark *selected = editor.drawing.selected;
    return (AnnotationScene){.first = editor.drawing.first,
                             .crop = editor.crop,
                             .editing = (editor.field && !editor.editingStart) || editor.draft ? selected : NULL,
                             .stroke = editor.gesture == Draw && selected ? selected->shape.path : NULL,
                             .start = editor.start,
                             .lastSample = editor.lastSample,
                             .straight = editor.straight};
}
static bool composite(CGContextRef ctx, Surface *screen, bool exporting, CGRect dirty) {
    CGContextDrawImage(ctx, screen->bounds, screen->image);
    if (screen != editor.active || (!exporting && !CGRectIntersectsRect(dirty, editor.crop)))
        return true;
    AnnotationScene scene = annotationScene();
    return renderAnnotations(ctx, screen, &scene, exporting, dirty);
}
static CGSize imagePixels(Surface *screen) {
    return CGSizeMake(CGImageGetWidth(screen->image), CGImageGetHeight(screen->image));
}
static CGRect pixelRect(Surface *screen, CGRect crop) {
    return selectionPixels(screen->bounds.size, imagePixels(screen), crop);
}
static CGImageRef exportImage(Surface *screen, CGRect crop) {
    CGContextRef ctx = selectionBitmap(screen->bounds.size, imagePixels(screen), crop);
    if (!ctx)
        return NULL;
    CGImageRef result = composite(ctx, screen, true, CGRectInfinite) ? CGBitmapContextCreateImage(ctx) : NULL;
    CGContextRelease(ctx);
    return result;
}
static bool putPNG(id board, CFDataRef data) {
    MSG(long, board, "clearContents");
    return ((BOOL (*)(id, SEL, CFDataRef, id))objc_msgSend)(board, sel_registerName("setData:forType:"), data,
                                                            STR("public.png"));
}
#include "screenshots/history/history_storage.h"

static bool copyImage(id board) {
    CGImageRef image = exportImage(editor.active, editor.crop);
    if (!image)
        return false;
    CFDataRef data = encodePNG(image);
    CGImageRelease(image);
    if (!data)
        return false;
    bool ok = putPNG(board, data);
    if (ok)
        storeShot(data);
    CFRelease(data);
    return ok;
}

#include "screenshots/toolbar/toolbar_controls.h"
#include "screenshots/editor/capture_views.h"
#include "screenshots/toolbar/toolbar_ui.h"

static Surface *surfaceFor(id window) {
    for (size_t i = 0; i < editor.count; i++)
        if (editor.screens[i].window == window)
            return &editor.screens[i];
    return NULL;
}
enum { LeftDown = 1, LeftUp = 2, Moved = 5, Dragged = 6, KeyDown = 10, KeyUp = 11, HistoryWheel = 22 };
static void prepareEditor(void);
static void showEditor(void);
#include "screenshots/history/history.h"
#include "screenshots/scrolling/scroll.h"

#include "screenshots/editor/eraser_marker.h"
#include "screenshots/annotations/text_edit.h"

#include "screenshots/editor/cursor.h"
#include "screenshots/editor/capture_overlay.h"

#include "screenshots/editor/copy_notice.h"
#include "screenshots/editor/capture_actions.h"
#include "screenshots/editor/capture_gestures.h"
#include "screenshots/editor/capture_input.h"

bool captureActive(void) { return editor.finished != NULL; }
#include "screenshots/editor/event_tap.h"
static void tearDownCapture(void) {
    stopCaptureTap();
    generation++;
    if (scrolling.window)
        endScroll(false);
    if (editor.aim)
        aimAt(NULL, CGPointZero);
    if (editor.readoutAttributes)
        CFRelease(editor.readoutAttributes);
    if (gallery.open)
        MSG(void, editor.icon, "release");
    clearGallery();
    editor.finished = NULL;
    if (editor.activationObserver)
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, editor.activationObserver);
    if (editor.monitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, editor.monitor);
    MSG(void, editor.field, "removeFromSuperview");
    MSG(void, editor.field, "release");
    if (editor.draft)
        CFRelease(editor.draft);
    for (size_t i = 0; i < editor.count; i++) {
        Surface *screen = &editor.screens[i];
        ONE(void, screen->window, "orderOut:", id, NULL);
        MSG(void, screen->window, "close");
        MSG(void, screen->window, "release");
        CGImageRelease(screen->image);
        releaseEffects(screen);
    }
    free(editor.screens);
    clearDrawing(&editor.drawing);
    if (editor.previous && MSG(BOOL, GET(CLS("NSApplication"), "sharedApplication"), "isActive"))
        ONE(BOOL, editor.previous, "activateWithOptions:", unsigned long, 0);
    MSG(void, editor.previous, "release");
    MSG(void, editor.board, "release");
    editor = (Editor){0};
}
void cancelCapture(void) {
    if (!captureActive())
        return;
    void (*finished)(void) = editor.finished;
    tearDownCapture();
    finished();
}
#include "screenshots/editor/presentation.h"
#include "screenshots/editor/capture_acquisition.h"
