#include "scratchpad/scratchpad.h"
#include "scratchpad/scratch_note.h"
#include "shared/ui.h"
#include <Carbon/Carbon.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <objc/message.h>
#include <unistd.h>

enum {
    ScratchW = 640,
    ScratchH = 400,
    ScratchMinW = 360,
    ScratchMinH = 220,
    ScratchHeaderH = 42,
    ScratchPadX = 20,
    ScratchPadY = 20,
    ScratchSaveDelayMs = 500,
    ScratchSavedHoldMs = 1500
};

static struct {
    id button;
    void (*refresh)(void);
    double width;
    id panel;
    id fxView;
    id logoView;
    id headerPipe;
    id titleLabel;
    id moreBtn;
    id expandBtn;
    id closeBtn;
    id headerSep;
    id scrollView;
    id textView;
    id savedLabel;
    id clickMonitor;
    id prevApp;
    id keyMonitor;
    id target;
    bool visible;
    bool loaded;
    bool dirty;
    bool userMoved;
    bool expanded;
    bool keepOnTop;
    bool saveError;
    CGRect normalFrame;
    dispatch_source_t saveTimer;
    dispatch_source_t fadeTimer;
    bool retryAllowed;
} scratch;

static void scratchFlush(bool retry);
static void scratchClose(bool restoreApp);
static void scratchOpen(void);
static void scratchToggle(void);
static void scratchRefreshColors(void);
static void scratchLayout(void);
static void scratchSaveState(void);
static void scratchRestoreState(void);

static BOOL scratchCanBecomeKey(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}

static BOOL scratchCanBecomeMain(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}

static void scratchAppearanceChanged(id self, SEL cmd) {
    struct objc_super sup = {self, class_getSuperclass(object_getClass(self))};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&sup, cmd);
    scratchRefreshColors();
}

static id scratchSymbol(const char *name, const char *desc, double size, double weight) {
    id img = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR(name),
        STR(desc));
    if (!img)
        return NULL;
    id cfg = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), size, weight);
    img = ONE(id, img, "imageWithSymbolConfiguration:", id, cfg);
    ONE(void, img, "setTemplate:", BOOL, YES);
    return img;
}

static void scratchCancelFade(void) {
    if (scratch.fadeTimer) {
        dispatch_source_cancel(scratch.fadeTimer);
        dispatch_release(scratch.fadeTimer);
        scratch.fadeTimer = NULL;
    }
}

static void scratchShowSaved(const char *msg, bool isError) {
    if (!scratch.savedLabel)
        return;
    scratchCancelFade();
    scratch.saveError = isError;
    ONE(void, scratch.savedLabel, "setStringValue:", id, STR(msg));
    ONE(void, scratch.savedLabel, "setTextColor:", id,
        isError ? GET(CLS("NSColor"), "systemOrangeColor") : uiInkColor(0.40));
    ONE(void, scratch.savedLabel, "setAlphaValue:", double, 1.0);
    ONE(void, scratch.savedLabel, "setHidden:", BOOL, NO);
    if (isError || !scratch.visible)
        return;
    scratch.fadeTimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
    if (!scratch.fadeTimer)
        return;
    dispatch_source_set_event_handler(scratch.fadeTimer, ^{
      scratchCancelFade();
      if (!scratch.savedLabel || scratch.saveError)
          return;
      if (!uiMotionEnabled()) {
          ONE(void, scratch.savedLabel, "setAlphaValue:", double, 0.0);
          return;
      }
      ((void (*)(id, SEL, void (^)(id), void (^)(void)))objc_msgSend)(
          (id)CLS("NSAnimationContext"), sel_registerName("runAnimationGroup:completionHandler:"),
          ^(id ctx) {
            ONE(void, ctx, "setDuration:", double, 0.35);
            ONE(void, GET(scratch.savedLabel, "animator"), "setAlphaValue:", double, 0.0);
          },
          NULL);
    });
    dispatch_source_set_timer(scratch.fadeTimer, dispatch_time(DISPATCH_TIME_NOW, ScratchSavedHoldMs * NSEC_PER_MSEC),
                              DISPATCH_TIME_FOREVER, 0);
    dispatch_resume(scratch.fadeTimer);
}

static void scratchRefreshColors(void) {
    if (!scratch.panel || !scratch.fxView)
        return;
    id appearance = GET(scratch.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(scratch.fxView, "layer"), "setBorderColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      ONE(void, GET(scratch.headerSep, "layer"), "setBackgroundColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(0.07), "CGColor"));
      ONE(void, GET(scratch.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
          MSG(CGColorRef, uiInkColor(0.14), "CGColor"));
      ONE(void, scratch.titleLabel, "setTextColor:", id, uiInkColor(0.92));
      ONE(void, scratch.moreBtn, "setContentTintColor:", id, uiInkColor(0.55));
      ONE(void, scratch.expandBtn, "setContentTintColor:", id, uiInkColor(0.55));
      ONE(void, scratch.closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
      if (!scratch.saveError)
          ONE(void, scratch.savedLabel, "setTextColor:", id, uiInkColor(0.40));
      if (scratch.textView)
          ONE(void, scratch.textView, "setTextColor:", id, uiInkColor(0.92));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
}

static void scratchApplyLevel(void) {
    if (!scratch.panel)
        return;
    long level = scratch.keepOnTop ? CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey)
                                   : CGWindowLevelForKey(kCGNormalWindowLevelKey);
    ONE(void, scratch.panel, "setLevel:", long, level);
}

static void scratchUpdateExpandButton(void) {
    if (!scratch.expandBtn)
        return;
    const char *sym = scratch.expanded ? "arrow.down.right.and.arrow.up.left" : "arrow.up.left.and.arrow.down.right";
    const char *tip = scratch.expanded ? "Restore size" : "Expand";
    id img = scratchSymbol(sym, tip, 11.5, 0.25);
    if (img)
        ONE(void, scratch.expandBtn, "setImage:", id, img);
    ONE(void, scratch.expandBtn, "setToolTip:", id, STR(tip));
    ONE(void, scratch.expandBtn, "setAccessibilityLabel:", id, STR(tip));
}

static void scratchLayout(void) {
    if (!scratch.fxView)
        return;
    CGRect bounds = rect(scratch.fxView, "bounds");
    double w = bounds.size.width;
    double h = bounds.size.height;
    double hy = h - ScratchHeaderH;

    ONE(void, scratch.logoView, "setFrame:", CGRect, CGRectMake(14, hy + 12, 18, 18));
    ONE(void, scratch.headerPipe, "setFrame:", CGRect, CGRectMake(40, hy + 13, 1, 16));
    ONE(void, scratch.titleLabel, "setFrame:", CGRect, CGRectMake(50, hy + 11, fmax(40, w - 156), 20));
    ONE(void, scratch.closeBtn, "setFrame:", CGRect, CGRectMake(w - 34, hy + 10, 22, 22));
    ONE(void, scratch.expandBtn, "setFrame:", CGRect, CGRectMake(w - 64, hy + 10, 22, 22));
    ONE(void, scratch.moreBtn, "setFrame:", CGRect, CGRectMake(w - 94, hy + 10, 24, 22));
    ONE(void, scratch.headerSep, "setFrame:", CGRect, CGRectMake(0, hy, w, 1));
    ONE(void, scratch.scrollView, "setFrame:", CGRect, CGRectMake(0, 0, w, fmax(0, hy)));
    ONE(void, scratch.savedLabel, "setFrame:", CGRect,
        CGRectMake(fmax(ScratchPadX, w - ScratchPadX - 180), 12, 180, 16));
}

static bool scratchArmSave(unsigned delayMs, bool retry) {
    scratch.retryAllowed = retry;
    if (!scratch.saveTimer) {
        scratch.saveTimer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
        if (!scratch.saveTimer)
            return false;
        dispatch_source_set_event_handler(scratch.saveTimer, ^{
          scratchFlush(scratch.retryAllowed);
        });
        dispatch_resume(scratch.saveTimer);
    }
    dispatch_source_set_timer(scratch.saveTimer, dispatch_time(DISPATCH_TIME_NOW, delayMs * NSEC_PER_MSEC),
                              DISPATCH_TIME_FOREVER, 0);
    return true;
}

static void scratchFlush(bool retry) {
    if (scratch.saveTimer) {
        dispatch_source_cancel(scratch.saveTimer);
        dispatch_release(scratch.saveTimer);
        scratch.saveTimer = NULL;
    }
    if (!scratch.dirty || !scratch.textView)
        return;
    id ns = GET(scratch.textView, "string");
    if (scratchNoteSave(getenv("HOME"), ns)) {
        scratch.dirty = false;
        scratchShowSaved("Saved", false);
    } else {
        bool oversized = ONE(unsigned long, ns, "lengthOfBytesUsingEncoding:", unsigned long, 4) > ScratchMaxBytes;
        scratchShowSaved(oversized ? "Not saved · 256 KB limit" : "Couldn’t save note", true);
        if (retry && !oversized)
            scratchArmSave(1000, false);
    }
}

static void scratchScheduleSave(void) {
    scratch.dirty = true;
    if (!scratchArmSave(ScratchSaveDelayMs, true))
        scratchFlush(false);
}

// A failed read must never turn into a blank note that overwrites the original.
static bool scratchLoad(void) {
    if (scratch.loaded)
        return true;
    id str = scratchNoteLoad(getenv("HOME"));
    if (!str)
        return false;
    ONE(void, scratch.textView, "setString:", id, str);
    scratch.loaded = true;
    return true;
}

static void scratchSaveState(void) {
    id defs = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    if (!defs)
        return;
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(defs, sel_registerName("setBool:forKey:"), scratch.keepOnTop,
                                                STR("ScratchpadKeepOnTop"));
    if (scratch.panel) {
        CGRect f = scratch.expanded && scratch.normalFrame.size.width >= ScratchMinW ? scratch.normalFrame
                                                                                     : rect(scratch.panel, "frame");
        if (f.size.width >= ScratchMinW && f.size.height >= ScratchMinH) {
            ((void (*)(id, SEL, double, id))objc_msgSend)(defs, sel_registerName("setDouble:forKey:"), f.origin.x,
                                                          STR("ScratchpadFrameX"));
            ((void (*)(id, SEL, double, id))objc_msgSend)(defs, sel_registerName("setDouble:forKey:"), f.origin.y,
                                                          STR("ScratchpadFrameY"));
            ((void (*)(id, SEL, double, id))objc_msgSend)(defs, sel_registerName("setDouble:forKey:"), f.size.width,
                                                          STR("ScratchpadFrameW"));
            ((void (*)(id, SEL, double, id))objc_msgSend)(defs, sel_registerName("setDouble:forKey:"), f.size.height,
                                                          STR("ScratchpadFrameH"));
        }
    }
    if (scratch.textView) {
        CFRange sel = MSG(CFRange, scratch.textView, "selectedRange");
        ((void (*)(id, SEL, long, id))objc_msgSend)(defs, sel_registerName("setInteger:forKey:"), (long)sel.location,
                                                    STR("ScratchpadCursor"));
    }
    if (scratch.scrollView) {
        id clip = GET(scratch.scrollView, "contentView");
        CGRect vis = rect(clip, "documentVisibleRect");
        ((void (*)(id, SEL, double, id))objc_msgSend)(defs, sel_registerName("setDouble:forKey:"), vis.origin.y,
                                                      STR("ScratchpadScrollY"));
    }
}

static bool scratchFrameOnAnyScreen(CGRect f) {
    id screens = GET(CLS("NSScreen"), "screens");
    long n = MSG(long, screens, "count");
    for (long i = 0; i < n; i++) {
        CGRect sf = rect(ONE(id, screens, "objectAtIndex:", long, i), "visibleFrame");
        if (CGRectIntersectsRect(sf, f))
            return true;
    }
    return false;
}

static void scratchRestoreState(void) {
    id defs = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    if (!defs)
        return;
    if (ONE(id, defs, "objectForKey:", id, STR("ScratchpadKeepOnTop")))
        scratch.keepOnTop = ONE(BOOL, defs, "boolForKey:", id, STR("ScratchpadKeepOnTop"));
    else
        scratch.keepOnTop = true;
    scratchApplyLevel();

    double w = ONE(double, defs, "doubleForKey:", id, STR("ScratchpadFrameW"));
    double h = ONE(double, defs, "doubleForKey:", id, STR("ScratchpadFrameH"));
    if (w >= ScratchMinW && h >= ScratchMinH && !scratch.userMoved) {
        double x = ONE(double, defs, "doubleForKey:", id, STR("ScratchpadFrameX"));
        double y = ONE(double, defs, "doubleForKey:", id, STR("ScratchpadFrameY"));
        CGRect saved = CGRectMake(round(x), round(y), round(w), round(h));
        if (scratchFrameOnAnyScreen(saved)) {
            ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(scratch.panel, sel_registerName("setFrame:display:"), saved,
                                                            NO);
            scratch.userMoved = true;
        }
    }
}

static void scratchRestoreCursorAndScroll(void) {
    id defs = GET(CLS("NSUserDefaults"), "standardUserDefaults");
    if (!defs || !scratch.textView)
        return;
    unsigned long len = MSG(unsigned long, GET(scratch.textView, "string"), "length");
    long cursor = ONE(long, defs, "integerForKey:", id, STR("ScratchpadCursor"));
    if (cursor < 0)
        cursor = 0;
    if ((unsigned long)cursor > len)
        cursor = (long)len;
    ONE(void, scratch.textView, "setSelectedRange:", CFRange, ((CFRange){cursor, 0}));

    if (scratch.scrollView) {
        double sy = ONE(double, defs, "doubleForKey:", id, STR("ScratchpadScrollY"));
        if (sy > 0) {
            id lm = GET(scratch.textView, "layoutManager");
            id tc = GET(scratch.textView, "textContainer");
            ONE(void, lm, "ensureLayoutForTextContainer:", id, tc);
            CGRect docFrame = rect(scratch.textView, "frame");
            id clip = GET(scratch.scrollView, "contentView");
            CGRect vis = rect(clip, "bounds");
            double maxY = fmax(0, docFrame.size.height - vis.size.height);
            ONE(void, clip, "scrollToPoint:", CGPoint, CGPointMake(0, fmin(sy, maxY)));
            ONE(void, scratch.scrollView, "reflectScrolledClipView:", id, clip);
        }
    }
}

bool scratchpadVisible(void) { return scratch.visible; }

double scratchpadWidth(void) { return scratch.width; }

void scratchpadAppendIcon(id title, id divider) {
    id img = scratchSymbol("note.text", "Scratchpad", 12.5, 0.26);
    id symbol = NULL;
    if (img) {
        id attachment = GET(CLS("NSTextAttachment"), "new");
        ONE(void, attachment, "setImage:", id, img);
        CGSize size = MSG(CGSize, img, "size");
        ONE(void, attachment, "setBounds:", CGRect, CGRectMake(0, -2, size.width, size.height));
        symbol = ONE(id, CLS("NSAttributedString"), "attributedStringWithAttachment:", id, attachment);
        MSG(void, attachment, "release");
    } else {
        symbol = GET(ONE(id, GET(CLS("NSAttributedString"), "alloc"), "initWithString:", id, STR("✎")), "autorelease");
    }
    ONE(void, title, "appendAttributedString:", id, divider);
    ONE(void, title, "appendAttributedString:", id, symbol);
    scratch.width = ceil(MSG(CGSize, symbol, "size").width) + ceil(MSG(CGSize, divider, "size").width) * .5 + 8;
}

static void scratchEnsureStatusItem(void) {
    scratch.refresh();
    if (!scratch.clickMonitor) {
        scratch.clickMonitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 1,
            ^id(id event) { // NSEventMaskLeftMouseDown
              if (!scratch.width)
                  return event;
              id button = scratch.button;
              if (!button || GET(event, "window") != GET(button, "window"))
                  return event;
              if (MSG(unsigned long, event, "modifierFlags") & (1UL << 18)) // Control-click
                  return event;
              CGPoint p = MSG(CGPoint, event, "locationInWindow");
              CGPoint local = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(
                  button, sel_registerName("convertPoint:fromView:"), p, NULL);
              CGRect bounds = rect(button, "bounds");
              double rightEdge = bounds.size.width;
              if (local.x >= rightEdge - scratch.width && local.x < rightEdge) {
                  scratchToggle();
                  return NULL;
              }
              return event;
            });
    }
}

static void scratchHideStatusItem(void) {
    if (scratch.clickMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, scratch.clickMonitor);
        scratch.clickMonitor = NULL;
    }
    scratch.width = 0;
    scratch.refresh();
}

static void scratchTextDidChange(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    (void)note;
    if (!scratch.loaded)
        return;
    scratchScheduleSave();
}

static void scratchMenuCopy(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratch.textView)
        return;
    id str = GET(scratch.textView, "string");
    id pb = GET(CLS("NSPasteboard"), "generalPasteboard");
    MSG(long, pb, "clearContents");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), str ? str : STR(""),
                                              STR("public.utf8-plain-text"));
}

static void scratchMenuKeepOnTop(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    scratch.keepOnTop = !scratch.keepOnTop;
    scratchApplyLevel();
    scratchSaveState();
}

void scratchpadSetSnippetHandler(void (*handler)(const char *)) { (void)handler; }

static void scratchMenuClear(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratch.loaded)
        return;
    ONE(void, scratch.textView, "selectAll:", id, NULL);
    ONE(void, scratch.textView, "delete:", id, NULL);
    scratch.dirty = true;
    scratchFlush(false);
}

static void scratchMenuClearConfirm(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratch.loaded || !scratch.textView)
        return;
    if (!MSG(unsigned long, GET(scratch.textView, "string"), "length"))
        return;
    id alert = GET(CLS("NSAlert"), "new");
    ONE(void, alert, "setMessageText:", id, STR("Clear Scratchpad?"));
    ONE(void, alert, "setInformativeText:", id,
        STR("This removes all text from your scratchpad. You can undo with ⌘Z."));
    ONE(void, alert, "addButtonWithTitle:", id, STR("Clear"));
    ONE(void, alert, "addButtonWithTitle:", id, STR("Cancel"));
    ONE(void, alert, "setAlertStyle:", long, 2); // NSAlertStyleCritical / Warning
    if (scratch.panel && scratch.visible) {
        ONE(void, GET(alert, "window"), "setAppearance:", id, GET(scratch.panel, "effectiveAppearance"));
        ((void (*)(id, SEL, id, void (^)(long)))objc_msgSend)(
            alert, sel_registerName("beginSheetModalForWindow:completionHandler:"), scratch.panel, ^(long resp) {
              if (resp == 1000)
                  scratchMenuClear(NULL, NULL, NULL);
              if (scratch.panel && scratch.visible) {
                  ONE(void, scratch.panel, "makeKeyAndOrderFront:", id, NULL);
                  ONE(BOOL, scratch.panel, "makeFirstResponder:", id, scratch.textView);
              }
              MSG(void, alert, "release");
            });
        return;
    }
    long resp = MSG(long, alert, "runModal");
    MSG(void, alert, "release");
    if (resp == 1000)
        scratchMenuClear(NULL, NULL, NULL);
}

static void scratchMenuHide(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    scratchClose(true);
}

static void scratchExpandClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratch.panel)
        return;
    CGRect target;
    if (!scratch.expanded) {
        scratch.normalFrame = rect(scratch.panel, "frame");
        id screen = GET(scratch.panel, "screen");
        if (!screen)
            screen = GET(CLS("NSScreen"), "mainScreen");
        CGRect sf = rect(screen, "visibleFrame");
        double ew = round(fmin(sf.size.width - 64, 1080));
        double eh = round(fmin(sf.size.height - 64, 780));
        double ex = round(sf.origin.x + (sf.size.width - ew) * 0.5);
        double ey = round(sf.origin.y + (sf.size.height - eh) * 0.5);
        target = CGRectMake(ex, ey, ew, eh);
        scratch.expanded = true;
    } else {
        target = scratch.normalFrame;
        if (target.size.width < ScratchMinW || target.size.height < ScratchMinH)
            target = CGRectMake(target.origin.x, target.origin.y, ScratchW, ScratchH);
        scratch.expanded = false;
    }
    scratchUpdateExpandButton();
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(scratch.panel, sel_registerName("setFrame:display:"), target, YES);
    scratchLayout();
    if (scratch.textView)
        ONE(BOOL, scratch.panel, "makeFirstResponder:", id, scratch.textView);
}

static id scratchBuildMenu(void) {
    id m = GET(CLS("NSMenu"), "new");
    ONE(void, m, "setAutoenablesItems:", BOOL, NO);
    bool hasText = scratch.textView && MSG(unsigned long, GET(scratch.textView, "string"), "length") > 0;

    id copyItem =
        ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(m, sel_registerName("addItemWithTitle:action:keyEquivalent:"),
                                                     STR("Copy All"), sel_registerName("scratchpadCopy:"), STR(""));
    ONE(void, copyItem, "setTarget:", id, scratch.target);
    ONE(void, copyItem, "setEnabled:", BOOL, hasText);

    id topItem = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
        m, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR("Keep on Top"),
        sel_registerName("scratchpadKeepOnTop:"), STR(""));
    ONE(void, topItem, "setTarget:", id, scratch.target);
    ONE(void, topItem, "setState:", long, scratch.keepOnTop ? 1 : 0);

    ONE(void, m, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));

    id clearItem = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
        m, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR("Clear Scratchpad"),
        sel_registerName("scratchpadClearConfirm:"), STR(""));
    ONE(void, clearItem, "setTarget:", id, scratch.target);
    ONE(void, clearItem, "setEnabled:", BOOL, hasText);

    return m;
}

static void scratchMoreClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    id m = scratchBuildMenu();
    CGRect b = rect(sender, "bounds");
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(m,
                                                       sel_registerName("popUpMenuPositioningItem:atLocation:inView:"),
                                                       NULL, CGPointMake(0, CGRectGetHeight(b) + 2), sender);
    MSG(void, m, "release");
}

static void scratchWindowMoved(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    (void)note;
    if (scratch.visible && MSG(BOOL, scratch.panel, "isVisible"))
        scratch.userMoved = true;
}

static void scratchWindowResized(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    (void)note;
    scratchLayout();
}

static id scratchHeaderButton(id parent, const char *sym, const char *tip, double size, double weight, SEL action) {
    id img = scratchSymbol(sym, tip, size, weight);
    id btn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"), img, scratch.target, action);
    ONE(void, btn, "setBordered:", BOOL, NO);
    ONE(void, btn, "setBezelStyle:", long, 0);
    ONE(void, btn, "setToolTip:", id, STR(tip));
    ONE(void, btn, "setAccessibilityLabel:", id, STR(tip));
    ONE(void, parent, "addSubview:", id, btn);
    return btn;
}

static void scratchBuildPanel(void) {
    if (scratch.panel)
        return;

    Class delCls = CLS("OrbitScratchpadDelegate");
    if (!delCls) {
        delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitScratchpadDelegate", 0);
        class_addMethod(delCls, sel_registerName("textDidChange:"), (IMP)scratchTextDidChange, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadMore:"), (IMP)scratchMoreClick, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadExpand:"), (IMP)scratchExpandClick, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadCopy:"), (IMP)scratchMenuCopy, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadKeepOnTop:"), (IMP)scratchMenuKeepOnTop, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadClear:"), (IMP)scratchMenuClear, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadClearConfirm:"), (IMP)scratchMenuClearConfirm, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadHide:"), (IMP)scratchMenuHide, "v@:@");
        class_addMethod(delCls, sel_registerName("windowDidMove:"), (IMP)scratchWindowMoved, "v@:@");
        class_addMethod(delCls, sel_registerName("windowDidResize:"), (IMP)scratchWindowResized, "v@:@");
        objc_registerClassPair(delCls);
    }
    scratch.target = GET((id)delCls, "new");

    Class panelCls = CLS("OrbitScratchpadPanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitScratchpadPanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)scratchCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)scratchCanBecomeMain, "c@:");
        objc_registerClassPair(panelCls);
    }

    Class fxCls = CLS("OrbitScratchpadGlass");
    if (!fxCls) {
        fxCls = objc_allocateClassPair(CLS("NSVisualEffectView"), "OrbitScratchpadGlass", 0);
        class_addMethod(fxCls, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)scratchAppearanceChanged,
                        "v@:");
        objc_registerClassPair(fxCls);
    }

    CGRect frame = CGRectMake(0, 0, ScratchW, ScratchH);
    unsigned long style = (1UL << 7) | (1UL << 3); // nonactivating borderless panel + resizable
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, style, 2,
        NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, NO);
    ONE(void, panel, "setMovableByWindowBackground:", BOOL, YES);
    ONE(void, panel, "setMinSize:", CGSize, CGSizeMake(ScratchMinW, ScratchMinH));
    ONE(void, panel, "setDelegate:", id, scratch.target);

    id fx = ONE(id, GET((id)fxCls, "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, fx, "setMaterial:", long, UIPopover);
    ONE(void, fx, "setBlendingMode:", long, BehindWindow);
    ONE(void, fx, "setState:", long, 1);
    ONE(void, fx, "setWantsLayer:", BOOL, YES);
    id layer = GET(fx, "layer");
    ONE(void, layer, "setCornerRadius:", double, 14.);
    ONE(void, layer, "setMasksToBounds:", BOOL, YES);
    ONE(void, layer, "setBorderWidth:", double, 0.5);
    ONE(void, panel, "setContentView:", id, fx);
    MSG(void, fx, "release");

    // Header: Orbit logo, vertical divider, title, right-aligned More / Expand / Close, hairline separator.
    id logo = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImage());
    ONE(void, logo, "setImageScaling:", long, 3);
    ONE(void, fx, "addSubview:", id, logo);

    id pipe = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(40, 13, 1, 16));
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);
    MSG(void, pipe, "release");

    id title = panelLabel(fx, STR("Scratchpad"), CGRectMake(50, ScratchH - ScratchHeaderH + 11, 200, 20),
                          uiInkColor(0.92), 13.5);
    ONE(void, title, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, 0.0));

    id moreBtn = scratchHeaderButton(fx, "ellipsis", "More options", 13., 0.25, sel_registerName("scratchpadMore:"));
    id expandBtn = scratchHeaderButton(fx, "arrow.up.left.and.arrow.down.right", "Expand", 11.5, 0.25,
                                       sel_registerName("scratchpadExpand:"));
    id closeBtn = scratchHeaderButton(fx, "xmark", "Close (Esc)", 11., 0.25, sel_registerName("scratchpadHide:"));

    id hSep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, ScratchW, 1));
    ONE(void, hSep, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, hSep);
    MSG(void, hSep, "release");

    // Scrollable borderless plain-text editor (no permanent footer).
    CGRect svFrame = CGRectMake(0, 0, ScratchW, ScratchH - ScratchHeaderH);
    id sv = ONE(id, GET(CLS("NSScrollView"), "alloc"), "initWithFrame:", CGRect, svFrame);
    ONE(void, sv, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, sv, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, sv, "setDrawsBackground:", BOOL, NO);
    ONE(void, sv, "setBorderType:", long, 0);

    CGRect tvFrame = CGRectMake(0, 0, ScratchW, svFrame.size.height);
    id tv = ONE(id, GET(CLS("NSTextView"), "alloc"), "initWithFrame:", CGRect, tvFrame);
    ONE(void, tv, "setEditable:", BOOL, YES);
    ONE(void, tv, "setSelectable:", BOOL, YES);
    ONE(void, tv, "setRichText:", BOOL, NO);
    ONE(void, tv, "setImportsGraphics:", BOOL, NO);
    ONE(void, tv, "setAllowsUndo:", BOOL, YES);
    ONE(void, tv, "setDrawsBackground:", BOOL, NO);
    ONE(void, tv, "setAutomaticQuoteSubstitutionEnabled:", BOOL, NO);
    ONE(void, tv, "setAutomaticDashSubstitutionEnabled:", BOOL, NO);
    ONE(void, tv, "setAutomaticTextReplacementEnabled:", BOOL, NO);
    ONE(void, tv, "setAutomaticLinkDetectionEnabled:", BOOL, NO);
    ONE(void, tv, "setAutomaticDataDetectionEnabled:", BOOL, NO);

    id ink = uiInkColor(0.92);
    id font = ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"),
                                                              sel_registerName("systemFontOfSize:weight:"), 15.0, 0.0);
    id para = GET(CLS("NSMutableParagraphStyle"), "new");
    ONE(void, para, "setLineSpacing:", double, 5.0);

    ONE(void, tv, "setTextColor:", id, ink);
    ONE(void, tv, "setInsertionPointColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, tv, "setFont:", id, font);
    ONE(void, tv, "setDefaultParagraphStyle:", id, para);

    extern id const NSFontAttributeName, NSForegroundColorAttributeName, NSParagraphStyleAttributeName;
    id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName, NSParagraphStyleAttributeName};
    id vals[] = {font, ink, para};
    id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);
    ONE(void, tv, "setTypingAttributes:", id, attrs);
    MSG(void, para, "release");

    ONE(void, tv, "setTextContainerInset:", CGSize, CGSizeMake(ScratchPadX, ScratchPadY));
    id container = GET(tv, "textContainer");
    ONE(void, container, "setLineFragmentPadding:", double, 0.0);
    ONE(void, container, "setWidthTracksTextView:", BOOL, YES);
    ONE(void, tv, "setVerticallyResizable:", BOOL, YES);
    ONE(void, tv, "setHorizontallyResizable:", BOOL, NO);
    ONE(void, tv, "setAutoresizingMask:", unsigned long, 1UL << 1); // NSViewWidthSizable
    ONE(void, tv, "setDelegate:", id, scratch.target);
    ONE(void, sv, "setDocumentView:", id, tv);
    ONE(void, fx, "addSubview:", id, sv);
    MSG(void, tv, "release");
    MSG(void, sv, "release");

    // Subtle fading "Saved" indicator in bottom-right corner.
    id saved =
        panelLabel(fx, STR("Saved"), CGRectMake(ScratchW - ScratchPadX - 180, 12, 180, 16), uiInkColor(0.40), 11.0);
    ONE(void, saved, "setAlignment:", long, 2);
    ONE(void, saved, "setAlphaValue:", double, 0.0);
    ONE(void, saved, "setWantsLayer:", BOOL, YES);

    scratch.panel = panel;
    scratch.fxView = fx;
    scratch.logoView = logo;
    scratch.headerPipe = pipe;
    scratch.titleLabel = title;
    scratch.moreBtn = moreBtn;
    scratch.expandBtn = expandBtn;
    scratch.closeBtn = closeBtn;
    scratch.headerSep = hSep;
    scratch.scrollView = sv;
    scratch.textView = tv;
    scratch.savedLabel = saved;
    scratch.keepOnTop = true;

    scratchRestoreState();
    scratchLayout();
    scratchRefreshColors();
}

static void scratchPositionPanel(void) {
    if (!scratch.panel || scratch.userMoved)
        return;
    id screen = GET(CLS("NSScreen"), "mainScreen");
    id btn = scratch.button;
    id win = btn ? GET(btn, "window") : NULL;
    if (win) {
        id s = GET(win, "screen");
        if (s)
            screen = s;
    }
    CGRect sf = rect(screen, "visibleFrame");
    CGRect pf = rect(scratch.panel, "frame");
    double x = round(sf.origin.x + (sf.size.width - pf.size.width) * 0.5);
    double y = round(sf.origin.y + (sf.size.height - pf.size.height) * 0.56);
    ONE(void, scratch.panel, "setFrameOrigin:", CGPoint, CGPointMake(x, y));
}

static void scratchInstallKeyMonitor(void) {
    if (scratch.keyMonitor)
        return;
    scratch.keyMonitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 10,
        ^id(id event) { // NSEventMaskKeyDown
          if (!scratch.visible || !scratch.panel)
              return event;
          if (GET(event, "window") != scratch.panel)
              return event;
          // Let IME finish composition before intercepting Escape.
          if (scratch.textView && MSG(BOOL, scratch.textView, "hasMarkedText"))
              return event;
          unsigned short code = MSG(unsigned short, event, "keyCode");
          unsigned long mods = MSG(unsigned long, event, "modifierFlags") & 0x001E0000UL;
          if (code == kVK_Escape && !mods) {
              scratchClose(true);
              return NULL;
          }
          // Orbit has no Edit main menu, so dispatch standard Command shortcuts directly.
          const unsigned long cmd = 1UL << 20, shift = 1UL << 17;
          if (scratch.textView && (mods == cmd || mods == (cmd | shift))) {
              id chars = GET(event, "charactersIgnoringModifiers");
              const char *u = chars ? MSG(const char *, GET(chars, "lowercaseString"), "UTF8String") : NULL;
              char ch = (u && u[0] && !u[1]) ? u[0] : 0;
              if (mods == cmd) {
                  const char *sel = NULL;
                  switch (ch) {
                  case 'a':
                      sel = "selectAll:";
                      break;
                  case 'c':
                      sel = "copy:";
                      break;
                  case 'x':
                      sel = "cut:";
                      break;
                  case 'v':
                      sel = "pasteAsPlainText:";
                      break;
                  case 'z': {
                      id um = GET(scratch.textView, "undoManager");
                      if (um && MSG(BOOL, um, "canUndo"))
                          MSG(void, um, "undo");
                      return NULL;
                  }
                  }
                  if (sel) {
                      ONE(void, scratch.textView, sel, id, NULL);
                      return NULL;
                  }
              } else if (ch == 'z') {
                  id um = GET(scratch.textView, "undoManager");
                  if (um && MSG(BOOL, um, "canRedo"))
                      MSG(void, um, "redo");
                  return NULL;
              }
          }
          return event;
        });
}

static void scratchOpen(void) {
    scratchBuildPanel();
    bool loaded = scratchLoad();
    ONE(void, scratch.textView, "setEditable:", BOOL, loaded);
    if (!loaded)
        scratchShowSaved("Couldn’t open note", true);
    if (!scratch.visible) {
        if (!scratch.prevApp) {
            id front = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
            if (front && MSG(pid_t, front, "processIdentifier") != getpid()) {
                MSG(id, front, "retain");
                scratch.prevApp = front;
            }
        }
        scratch.visible = true;
        scratchEnsureStatusItem();
        scratchPositionPanel();
        scratchInstallKeyMonitor();
        scratchRefreshColors();
    }
    ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, scratch.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, scratch.panel, "makeFirstResponder:", id, scratch.textView);
    if (loaded)
        scratchRestoreCursorAndScroll();
}

static void scratchClose(bool restoreApp) {
    scratchCancelFade();
    scratchFlush(false);
    scratchSaveState();
    if (scratch.savedLabel && !scratch.saveError)
        ONE(void, scratch.savedLabel, "setAlphaValue:", double, 0.0);
    if (!scratch.visible)
        return;
    scratch.visible = false;
    if (scratch.keyMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, scratch.keyMonitor);
        scratch.keyMonitor = NULL;
    }
    if (scratch.panel)
        ONE(void, scratch.panel, "orderOut:", id, NULL);
    scratchHideStatusItem();
    id prev = scratch.prevApp;
    scratch.prevApp = NULL;
    if (prev) {
        if (restoreApp)
            ONE(BOOL, prev, "activateWithOptions:", unsigned long, 0);
        MSG(void, prev, "release");
    }
}

static void scratchToggle(void) {
    if (!scratch.visible) {
        scratchOpen();
        return;
    }
    if (scratch.panel && MSG(BOOL, scratch.panel, "isKeyWindow"))
        scratchClose(true);
    else
        scratchOpen();
}

void scratchpadToggle(id button, void (*refresh)(void)) {
    scratch.button = button;
    scratch.refresh = refresh;
    scratchToggle();
}

void scratchpadClose(void) { scratchClose(false); }
