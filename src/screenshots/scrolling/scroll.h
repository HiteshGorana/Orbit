#include <CoreMedia/CoreMedia.h>

#include "screenshots/scrolling/scroll_stitch.h"

typedef struct {
    EventHandlerRef handler;
    EventHotKeyRef keys[2];
    id window, arrow, dimensions, done, cancel, stream, output;
    const char *direction;
    ScrollPixels data;
    CVPixelBufferRef pending;
    bool busy, finishing, exporting;
} ScrollCaptureState;
static ScrollCaptureState scrolling;

static dispatch_queue_t scrollQueue(void) {
    static dispatch_queue_t queue;
    if (!queue)
        queue = dispatch_queue_create("local.orbit.scroll", DISPATCH_QUEUE_SERIAL);
    return queue;
}

static void endScroll(bool restore);
static void requestScrollFinish(void);

#include "screenshots/scrolling/scroll_controls.h"

static void endScroll(bool restore) {
    generation++;
    unregisterScrollKeys();
    ONE(void, scrolling.stream, "stopCaptureWithCompletionHandler:", id, NULL);
    MSG(void, scrolling.stream, "release");
    MSG(void, scrolling.output, "release");
    CVPixelBufferRelease(scrolling.pending);
    closeScrollController();
    CGContextRelease(scrolling.data.viewport);
    free(scrolling.data.pixels);
    scrolling = (ScrollCaptureState){0};
    if (restore) {
        for (size_t i = 0; i < editor.count; i++)
            if (&editor.screens[i] != editor.active)
                MSG(void, editor.screens[i].window, "orderFrontRegardless");
        id window = editor.active->window;
        ONE(void, window, "setIgnoresMouseEvents:", BOOL, NO);
        ONE(void, window, "setOpaque:", BOOL, YES);
        ONE(void, editor.toolbar, "setHidden:", BOOL, NO);
        ONE(void, editor.formatPanel, "setHidden:", BOOL, NO);
        ONE(void, editor.stylePanel, "setHidden:", BOOL, NO);
        redraw(editor.active);
        ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", BOOL, YES);
        ONE(void, window, "makeKeyAndOrderFront:", id, NULL);
    }
}
static void releaseScrollPixels(void *info, const void *data, size_t size) {
    (void)info;
    (void)size;
    free((void *)data);
}
static bool paintScrollAnnotations(const ScrollPixels *p, CGContextRef ctx, size_t w, size_t h) {
    if (!editor.drawing.first)
        return true;
    double x = p->reverse ? w - p->width : 0;
    double y = p->reverse ? 0 : h - p->height;
    CGRect pixels = pixelRect(editor.active, editor.crop);
    Surface live = {.bounds = editor.crop};
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx, CGRectMake(x, y, pixels.size.width, pixels.size.height));
    CGContextTranslateCTM(ctx, x - pixels.origin.x, y - pixels.origin.y);
    CGContextScaleCTM(ctx, CGImageGetWidth(editor.active->image) / editor.active->bounds.size.width,
                      CGImageGetHeight(editor.active->image) / editor.active->bounds.size.height);
    AnnotationScene scene = annotationScene();
    // Snapshot the unannotated viewport before applying either effect.
    for (Mark *m = scene.first; m; m = m->next) {
        if ((m->shape.tool == Pixelate && !isRedaction(m->shape)) || m->shape.tool == Magnifier) {
            CGImageRef stitched = CGBitmapContextCreateImage(ctx);
            CGRect region = CGRectMake(x, h - y - pixels.size.height, pixels.size.width, pixels.size.height);
            live.image = stitched ? CGImageCreateWithImageInRect(stitched, region) : NULL;
            CGImageRelease(stitched);
            if (!live.image) {
                CGContextRestoreGState(ctx);
                return false;
            }
            break;
        }
    }
    shadeSpotlights(ctx, &scene);
    bool ok = true;
    for (Mark *m = scene.first; m; m = m->next) {
        if (m->shape.tool && m->shape.tool != Spotlight &&
            !paint(ctx, measuring(m->shape) ? editor.active : &live, m, m->shape, &scene))
            ok = false;
    }
    CGImageRelease(live.image);
    releaseEffects(&live);
    redact(ctx, scene.first);
    CGContextRestoreGState(ctx);
    return ok;
}
// A successful handoff consumes the buffer even if image creation later fails.
// The caller must tear down the session before accepting any more frames.
static CGImageRef takeScrollImage(ScrollPixels *p) {
    size_t w = p->horizontal ? p->length : p->width;
    size_t h = p->horizontal ? p->height : p->length;
    CGImageRef image = NULL;
    if (!p->horizontal && !p->reverse) {
        // Vertical non-reverse pixels are already packed at stride w*4; wrap and transfer ownership directly.
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        bool ok = space != NULL;
        if (ok && editor.drawing.first) {
            CGContextRef ctx = CGBitmapContextCreate(p->pixels, w, h, 8, w * 4, space, kCGImageAlphaPremultipliedLast);
            ok = ctx && paintScrollAnnotations(p, ctx, w, h);
            CGContextRelease(ctx);
        }
        if (ok) {
            CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, p->pixels, h * w * 4, releaseScrollPixels);
            if (provider) {
                p->pixels = NULL;
                p->capacity = 0;
                image = CGImageCreate(w, h, 8, 32, w * 4, space, kCGImageAlphaPremultipliedLast, provider, NULL, false,
                                      kCGRenderingIntentDefault);
                CGDataProviderRelease(provider);
            }
        }
        CGColorSpaceRelease(space);
    } else {
        // Export only populated columns/rows, excluding reserved space on either side.
        CGContextRef ctx = bitmap(w, h);
        if (ctx) {
            unsigned char *dest = CGBitmapContextGetData(ctx);
            size_t stride = CGBitmapContextGetBytesPerRow(ctx);
            for (size_t y = 0; y < h; y++)
                memcpy(dest + y * stride, scrollOrigin(p) + y * scrollStride(p), w * 4);
            if (paintScrollAnnotations(p, ctx, w, h))
                image = CGBitmapContextCreateImage(ctx);
            CGContextRelease(ctx);
            if (image) {
                free(p->pixels);
                p->pixels = NULL;
                p->capacity = 0;
            }
        }
    }
    return image;
}
static void failScroll(CFStringRef message) {
    editor.scrollError = message;
    endScroll(true);
}
static void finishScroll(void) {
    if (!scrolling.data.grown || !scrolling.data.pixels) {
        failScroll(CFSTR("No overlap"));
        return;
    }
    scrolling.finishing = false;
    scrollStatus("Copying…");
    CGImageRef image = takeScrollImage(&scrolling.data);
    if (!image) {
        failScroll(CFSTR("Export failed"));
        return;
    }
    scrolling.exporting = true;
    unsigned token = generation;
    dispatch_async(scrollQueue(), ^{
      CFDataRef data = encodePNG(image);
      CGImageRelease(image);
      dispatch_async(dispatch_get_main_queue(), ^{
        if (token == generation) {
            scrolling.exporting = false;
            if (data && putPNG(editor.board, data)) {
                cancelCapture();
            } else
                failScroll(CFSTR("Copy failed"));
        }
        if (data)
            CFRelease(data);
      });
    });
}
#include "screenshots/scrolling/scroll_stream.h"

static bool startScrollController(void) {
    editor.scrollError = NULL;
    Surface *screen = editor.active;
    CGRect pixels = pixelRect(screen, editor.crop);
    scrolling.data.width = pixels.size.width;
    scrolling.data.height = pixels.size.height;
    // Only the first delivered live frame establishes the baseline.
    if (!prepareScroll(&scrolling.data)) {
        endScroll(false);
        return false;
    }
    redraw(screen);
    showScrollController();
    return true;
}
static void beginScroll(void) {
    if (!startScrollController()) {
        redraw(editor.active);
        return;
    }
    unsigned token = ++generation;
    registerScrollKeys();
    requestScrollStream(token);
}
static void requestScrollFinish(void) {
    if (scrolling.finishing || scrolling.exporting)
        return;
    if (!scrolling.busy) {
        finishScroll();
        return;
    }
    // Drain only frames already delivered. Never wait for another stream event.
    scrolling.finishing = true;
    scrollStatus("Finishing…");
}
