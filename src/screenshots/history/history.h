// Screenshot history shares the capture window, event monitor and toolbar drawing helpers.
enum {
    SelectAllShots = ShotLimit,
    TrashShots,
    ExitHistory,
    ClearShots,
    StackShots,
    SideShots,
    GridShots,
    PreviewShots,
    CopyShots,
    HistoryControls
};
#include "screenshots/history/history_composition.h"

typedef struct {
    Shot shots[ShotLimit];
    int count, order[ShotLimit], selected, layout, pending;
    bool open, preview, busy;
    double scroll;
    int peek; // One-based while Space is held.
    CGImageRef enlarged;
    CFStringRef error;
} Gallery;
static Gallery gallery;
static _Atomic unsigned peekGeneration;
static void endPeek(void) {
    peekGeneration++;
    CGImageRelease(gallery.enlarged);
    gallery.enlarged = NULL;
    gallery.peek = 0;
}
static void clearGallery(void) {
    endPeek();
    for (int i = 0; i < gallery.count; i++)
        CGImageRelease(gallery.shots[i].thumbnail);
    gallery = (Gallery){0};
}
static dispatch_queue_t shotQueue(void) {
    static dispatch_queue_t queue;
    if (!queue)
        queue = dispatch_queue_create("local.orbit.history", DISPATCH_QUEUE_SERIAL);
    return queue;
}
static void copyShots(void);
static void invalidateHistory(int n);
static void reloadGallery(void) {
    unsigned token = ++generation;
    int layout = gallery.layout;
    clearGallery();
    gallery.open = true;
    gallery.layout = layout;
    int count = listShots(gallery.shots);
    if (count < 0) {
        gallery.error = CFSTR("Could not read screenshot history.");
        return;
    }
    gallery.pending = gallery.count = count;
    for (int i = 0; i < gallery.count; i++) {
        int slot = gallery.shots[i].slot;
        dispatch_async(shotQueue(), ^{
          if (token != generation)
              return;
          CGSize size = CGSizeZero;
          CGImageRef thumb = loadShot(slot, 320, &size);
          dispatch_async(dispatch_get_main_queue(), ^{
            if (token != generation || !gallery.open) {
                CGImageRelease(thumb);
                return;
            }
            gallery.shots[i].thumbnail = thumb;
            gallery.shots[i].size = size;
            if (!thumb)
                gallery.error = CFSTR("Some screenshots could not be loaded.");
            if (!--gallery.pending && gallery.busy)
                copyShots();
            if (!thumb || gallery.busy || gallery.preview || gallery.peek)
                redraw(editor.active);
            else
                invalidateHistory(i);
          });
        });
    }
}
static int shotRank(int index) {
    for (int i = 0; i < gallery.selected; i++)
        if (gallery.order[i] == index)
            return i + 1;
    return 0;
}
static Montage montage(void) { return composeShots(gallery.shots, gallery.order, gallery.selected, gallery.layout); }

#include "screenshots/history/history_layout.h"
#include "screenshots/history/history_render.h"

static void copyShots(void) {
    gallery.busy = true;
    if (gallery.pending)
        return;
    Montage m = montage();
    if (!m.count) {
        gallery.busy = false;
        gallery.error = CFSTR("Could not load selected images.");
        // A deferred copy can finish inside a tile-only thumbnail update.
        redraw(editor.active);
        return;
    }
    unsigned token = generation;
    dispatch_async(shotQueue(), ^{
      id pool = GET(CLS("NSAutoreleasePool"), "new");
      CFDataRef data = combinedPNG(m, token);
      MSG(void, pool, "drain");
      dispatch_async(dispatch_get_main_queue(), ^{
        if (token == generation && gallery.open) {
            if (data && putPNG(editor.board, data))
                cancelCapture();
            else {
                gallery.busy = false;
                gallery.error = CFSTR("Could not copy. Try fewer screenshots.");
                redraw(editor.active);
            }
        }
        if (data)
            CFRelease(data);
      });
    });
}
static void historyAction(int n) {
    if (n == ExitHistory) {
        cancelCapture();
        return;
    }
    if (gallery.busy || !gallery.count)
        return;
    gallery.error = NULL;
    if (n >= 0 && n < gallery.count) {
        int rank = shotRank(n);
        if (rank) {
            for (int j = rank; j < gallery.selected; j++)
                gallery.order[j - 1] = gallery.order[j];
            gallery.selected--;
        } else
            gallery.order[gallery.selected++] = n;
    } else if (n == SelectAllShots) {
        for (int i = 0; i < gallery.count; i++)
            if (!shotRank(i))
                gallery.order[gallery.selected++] = i;
    } else if (n == ClearShots) {
        gallery.preview = false;
        gallery.selected = 0;
    } else if (n >= StackShots && n <= GridShots)
        gallery.layout = n;
    else if (gallery.selected && n == PreviewShots)
        gallery.preview = !gallery.preview;
    else if (gallery.selected && n == CopyShots)
        copyShots();
    else if (gallery.selected && n == TrashShots) {
        bool failed = false;
        for (int i = 0; i < gallery.selected; i++) {
            if (!deleteShot(gallery.shots[gallery.order[i]].slot))
                failed = true;
        }
        reloadGallery();
        if (failed)
            gallery.error = CFSTR("Could not delete some screenshots.");
    }
    gallery.scroll = 0;
    if (gallery.count != historyLayout.count || gallery.preview != historyLayout.preview ||
        (gallery.selected > 1 ? 2 : gallery.selected) != historyLayout.actions) {
        layoutHistory();
        syncHistory();
    }
    editor.hover = -1;
    redraw(editor.active);
}
static void beginPeek(int index) {
    if (index < 0 || index >= gallery.count || gallery.preview || gallery.busy || gallery.peek)
        return;
    gallery.peek = index + 1;
    redraw(editor.active);
    Shot shot = gallery.shots[index];
    if (shot.thumbnail && fmax(shot.size.width, shot.size.height) <= 320)
        return;
    unsigned token = ++peekGeneration;
    int slot = shot.slot;
    double scale = historyTransform.a;
    int limit = ceil(460 * scale * MSG(double, editor.active->window, "backingScaleFactor"));
    dispatch_async(shotQueue(), ^{
      if (token != peekGeneration)
          return;
      CGSize size = CGSizeZero;
      CGImageRef image = loadShot(slot, limit, &size);
      dispatch_async(dispatch_get_main_queue(), ^{
        if (token != peekGeneration) {
            CGImageRelease(image);
            return;
        }
        gallery.enlarged = image;
        redraw(editor.active);
      });
    });
}
static void dismissPeek(void) {
    if (gallery.peek) {
        endPeek();
        redraw(editor.active);
    }
}
static id historyEvent(id event) {
    long type = MSG(long, event, "type");
    if (type == KeyUp) {
        if (MSG(unsigned short, event, "keyCode") != kVK_Space)
            return event;
        dismissPeek();
        return NULL;
    }
    if (type == KeyDown) {
        unsigned short key = MSG(unsigned short, event, "keyCode");
        bool command = MSG(unsigned long, event, "modifierFlags") & kCGEventFlagMaskCommand;
        if (key == kVK_Space && !command && !MSG(BOOL, event, "isARepeat")) {
            CGPoint mouse = MSG(CGPoint, editor.active->window, "mouseLocationOutsideOfEventStream");
            beginPeek(historyHit(historyPoint(mouse)));
        } else if (key == kVK_Escape)
            historyAction(ExitHistory);
        else if (gallery.peek)
            return NULL;
        else if (command && key == kVK_ANSI_C)
            historyAction(CopyShots);
        else if (command && key == kVK_ANSI_A)
            historyAction(SelectAllShots);
        else if (key == kVK_Delete || key == kVK_ForwardDelete)
            historyAction(TrashShots);
        return NULL;
    }
    if (GET(event, "window") != editor.active->window)
        return event;
    CGPoint p = MSG(CGPoint, event, "locationInWindow");
    p = historyPoint(p);
    if (gallery.peek)
        return NULL;
    if (type == HistoryWheel && gallery.preview) {
        Montage m = montage();
        if (m.count) {
            double x = MSG(double, event, "scrollingDeltaX"), y = MSG(double, event, "scrollingDeltaY");
            double delta = fabs(x) > fabs(y) ? x : y;
            double before = gallery.scroll;
            gallery.scroll -= delta * (MSG(BOOL, event, "hasPreciseScrollingDeltas") ? 1 : 24) / historyTransform.a;
            previewBox(m.size, &gallery.scroll);
            if (before != gallery.scroll)
                ONE(void, editor.active->view, "setNeedsDisplayInRect:", CGRect, historyFrame(previewArea));
        }
        return NULL;
    }
    int hit = historyHit(p);
    if (type == LeftDown) {
        if (hit >= 0)
            historyAction(hit == SelectAllShots && gallery.selected == gallery.count ? ClearShots : hit);
        else if (gallery.preview && CGRectContainsPoint(previewArea, p))
            historyAction(PreviewShots);
    } else if (type == Moved && editor.hover != hit) {
        invalidateHistory(editor.hover);
        editor.hover = hit;
        invalidateHistory(hit);
    }
    return NULL;
}

void beginHistory(void (*finished)(void)) {
    if (captureActive())
        return;
    id screens = GET(CLS("NSScreen"), "screens");
    CGPoint mouse = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    id screen = GET(CLS("NSScreen"), "mainScreen");
    for (unsigned long i = 0; i < MSG(unsigned long, screens, "count"); i++) {
        id candidate = ONE(id, screens, "objectAtIndex:", unsigned long, i);
        if (CGRectContainsPoint(rect(candidate, "frame"), mouse))
            screen = candidate;
    }
    Surface *panel = screen ? calloc(1, sizeof *panel) : NULL;
    if (!panel) {
        finished();
        return;
    }
    CGRect visible = rect(screen, "visibleFrame");
    panel->frame = rect(screen, "frame");
    panel->bounds = (CGRect){CGPointZero, panel->frame.size};
    historyLayout.visible = CGRectOffset(visible, -panel->frame.origin.x, -panel->frame.origin.y);
    editor = (Editor){.finished = finished, .active = panel, .screens = panel, .count = 1, .hover = -1};
    gallery.layout = StackShots;
    reloadGallery();
    layoutHistory();
    editor.icon = GET(indicatorImage(), "retain");
    prepareEditor();
    showEditor();
}
