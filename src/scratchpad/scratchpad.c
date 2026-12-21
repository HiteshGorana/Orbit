#include "scratchpad/scratchpad.h"
#include "shared/ui.h"
#include <Carbon/Carbon.h>
#include <dispatch/dispatch.h>
#include "scratchpad/scratch_note.h"
#include <unistd.h>

enum {
    ScratchW = 396,
    ScratchH = 276,
    ScratchPadX = 18,
    ScratchTopPad = 32,
    ScratchBottomPad = 28,
    ScratchSaveDelayMs = 500
};

static struct {
    id button;
    void (*refresh)(void);
    double width;
    id panel;
    id textView;
    id countLabel;
    id clickMonitor;
    id prevApp;
    id keyMonitor;
    id target;
    bool visible;
    bool loaded;
    bool dirty;
    bool userMoved;
    dispatch_source_t saveTimer;
    bool retryAllowed;
} scratch;

static void scratchFlush(bool retry);
static void scratchClose(bool restoreApp);
static void scratchOpen(void);
static void scratchToggle(void);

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

static void scratchUpdateCounts(void) {
    ONE(void, scratch.countLabel, "setStringValue:", id, scratchNoteCounts(GET(scratch.textView, "string")));
}

static void scratchCheckLinks(void) {
    if (!scratch.textView)
        return;
    if (ONE(BOOL, scratch.textView, "respondsToSelector:", SEL, sel_registerName("checkTextInDocument:")))
        ONE(void, scratch.textView, "checkTextInDocument:", id, NULL);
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
        scratchUpdateCounts();
    } else {
        bool oversized = ONE(unsigned long, ns, "lengthOfBytesUsingEncoding:", unsigned long, 4) > ScratchMaxBytes;
        ONE(void, scratch.countLabel, "setStringValue:", id,
            STR(oversized ? "Not saved · 256 KB limit" : "Couldn’t save note"));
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
    scratchUpdateCounts();
    scratch.loaded = true;
    return true;
}

bool scratchpadVisible(void) { return scratch.visible; }

double scratchpadWidth(void) { return scratch.width; }

void scratchpadAppendIcon(id title, id divider) {
    id img = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR("note.text"),
        STR("Scratchpad"));
    id symbol = NULL;
    if (img) {
        id config = ((id (*)(id, SEL, double, double))objc_msgSend)(
            (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), 12.5, 0.26);
        img = ONE(id, img, "imageWithSymbolConfiguration:", id, config);
        ONE(void, img, "setTemplate:", BOOL, YES);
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
    scratchUpdateCounts();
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

static void (*scratchSnippet)(const char *);
void scratchpadSetSnippetHandler(void (*handler)(const char *)) { scratchSnippet = handler; }

static void scratchSaveSnippet(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratchSnippet || !scratch.textView)
        return;
    id text = GET(scratch.textView, "string");
    CFRange selection = MSG(CFRange, scratch.textView, "selectedRange");
    if (selection.length)
        text = ONE(id, text, "substringWithRange:", CFRange, selection);
    const char *utf8 = MSG(const char *, text, "UTF8String");
    char *copy = utf8 ? strdup(utf8) : NULL;
    if (copy && *copy) {
        scratchClose(false);
        scratchSnippet(copy);
    }
    free(copy);
}

static void scratchMenuClear(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (!scratch.loaded)
        return;
    ONE(void, scratch.textView, "selectAll:", id, NULL);
    ONE(void, scratch.textView, "delete:", id, NULL);
    scratchUpdateCounts();
    scratch.dirty = true;
    scratchFlush(false);
}

static void scratchMenuHide(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    scratchClose(true);
}

static void scratchMoreClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    id m = GET(CLS("NSMenu"), "new");
    ONE(void, m, "setAutoenablesItems:", BOOL, NO);
    const struct {
        const char *title, *sel;
    } items[] = {
        {"Save as Snippet…", "scratchSaveSnippet:"}, {"Copy All", "scratchpadCopy:"},
        {"Clear Note", "scratchpadClear:"},          {NULL, NULL},
        {"Hide Scratchpad", "scratchpadHide:"},
    };
    for (size_t i = 0; i < sizeof items / sizeof *items; i++) {
        if (!items[i].title) {
            ONE(void, m, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
            continue;
        }
        id e =
            ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(m, sel_registerName("addItemWithTitle:action:keyEquivalent:"),
                                                         STR(items[i].title), sel_registerName(items[i].sel), STR(""));
        ONE(void, e, "setTarget:", id, scratch.target);
        if (i == 0) {
            bool hasText = scratch.textView && MSG(unsigned long, GET(scratch.textView, "string"), "length") > 0;
            ONE(void, e, "setEnabled:", BOOL, hasText);
        }
    }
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

static void scratchBuildPanel(void) {
    if (scratch.panel)
        return;

    Class delCls = CLS("OrbitScratchpadDelegate");
    if (!delCls) {
        delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitScratchpadDelegate", 0);
        class_addMethod(delCls, sel_registerName("textDidChange:"), (IMP)scratchTextDidChange, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadMore:"), (IMP)scratchMoreClick, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchSaveSnippet:"), (IMP)scratchSaveSnippet, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadCopy:"), (IMP)scratchMenuCopy, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadClear:"), (IMP)scratchMenuClear, "v@:@");
        class_addMethod(delCls, sel_registerName("scratchpadHide:"), (IMP)scratchMenuHide, "v@:@");
        class_addMethod(delCls, sel_registerName("windowDidMove:"), (IMP)scratchWindowMoved, "v@:@");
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

    CGRect frame = CGRectMake(0, 0, ScratchW, ScratchH);
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO); // borderless, nonactivating, buffered
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, NO);
    ONE(void, panel, "setMovableByWindowBackground:", BOOL, YES);
    ONE(void, panel, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    ONE(void, panel, "setDelegate:", id, scratch.target);

    id fx = newGlassView(frame, UIHud, BehindWindow, 12);
    id layer = GET(fx, "layer");
    ONE(void, layer, "setBorderWidth:", double, 0.75);
    id border = uiInkColor(0.18);
    ONE(void, GET(panel, "effectiveAppearance"), "performAsCurrentDrawingAppearance:", void (^)(void), ^{
      ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
    });
    ONE(void, panel, "setContentView:", id, fx);
    MSG(void, fx, "release");

    // Subtle "..." menu button in top-right corner.
    id more = ONE(id, GET(CLS("NSButton"), "alloc"), "initWithFrame:", CGRect,
                  CGRectMake(ScratchW - 34, ScratchH - 28, 24, 18));
    ONE(void, more, "setBordered:", BOOL, NO);
    ONE(void, more, "setTitle:", id, STR("•••"));
    ONE(void, more, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        11., 0.23));
    ONE(void, more, "setContentTintColor:", id, uiInkColor(0.55));
    ONE(void, more, "setToolTip:", id, STR("Scratchpad options"));
    ONE(void, more, "setAccessibilityLabel:", id, STR("Scratchpad options"));
    ONE(void, more, "setTarget:", id, scratch.target);
    ONE(void, more, "setAction:", SEL, sel_registerName("scratchpadMore:"));
    ONE(void, fx, "addSubview:", id, more);
    MSG(void, more, "release");

    // Scrollable plain-text NSTextView with generous breathing room.
    CGRect svFrame = CGRectMake(0, ScratchBottomPad, ScratchW, ScratchH - ScratchTopPad - ScratchBottomPad);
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
    ONE(void, tv, "setAutomaticLinkDetectionEnabled:", BOOL, YES);
    ONE(void, tv, "setAutomaticDataDetectionEnabled:", BOOL, YES);
    id ink = ONE(id, GET(CLS("NSColor"), "whiteColor"), "colorWithAlphaComponent:", double, 0.92);
    id font = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 13.5, 0.);
    ONE(void, tv, "setTextColor:", id, ink);
    ONE(void, tv, "setInsertionPointColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, tv, "setFont:", id, font);
    extern id const NSFontAttributeName, NSForegroundColorAttributeName;
    id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName};
    id vals[] = {font, ink};
    id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
    ONE(void, tv, "setTypingAttributes:", id, attrs);
    ONE(void, tv, "setTextContainerInset:", CGSize, CGSizeMake(ScratchPadX, 4));
    ONE(void, tv, "setVerticallyResizable:", BOOL, YES);
    ONE(void, tv, "setHorizontallyResizable:", BOOL, NO);
    id container = GET(tv, "textContainer");
    ONE(void, container, "setWidthTracksTextView:", BOOL, YES);
    ONE(void, tv, "setDelegate:", id, scratch.target);
    ONE(void, sv, "setDocumentView:", id, tv);
    ONE(void, fx, "addSubview:", id, sv);
    MSG(void, tv, "release");
    MSG(void, sv, "release");

    // Subtle word & character count in bottom-right.
    id count = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(""));
    ONE(void, count, "setFrame:", CGRect, CGRectMake(ScratchPadX, 8, ScratchW - ScratchPadX * 2, 16));
    ONE(void, count, "setAlignment:", long, 2); // right
    ONE(void, count, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)(
            (id)CLS("NSFont"), sel_registerName("monospacedDigitSystemFontOfSize:weight:"), 10.5, 0.));
    ONE(void, count, "setTextColor:", id, uiInkColor(0.42));
    ONE(void, fx, "addSubview:", id, count);

    scratch.panel = panel;
    scratch.textView = tv;
    scratch.countLabel = count;
}

static void scratchPositionPanel(void) {
    if (!scratch.panel || scratch.userMoved)
        return;
    id screen = GET(CLS("NSScreen"), "mainScreen");
    if (scratch.width) {
        id btn = scratch.button;
        id win = GET(btn, "window");
        if (win) {
            id s = GET(win, "screen");
            if (s)
                screen = s;
            CGRect sf = rect(screen, "visibleFrame");
            CGRect bf = rect(win, "frame");
            double anchorX = CGRectGetMaxX(bf) - scratch.width * 0.5;
            double x = round(anchorX - ScratchW / 2.0);
            if (x + ScratchW > CGRectGetMaxX(sf) - 10)
                x = CGRectGetMaxX(sf) - ScratchW - 10;
            if (x < CGRectGetMinX(sf) + 10)
                x = CGRectGetMinX(sf) + 10;
            double y = CGRectGetMinY(bf) - ScratchH - 8;
            if (y < CGRectGetMinY(sf) + 10)
                y = CGRectGetMaxY(sf) - ScratchH - 12;
            ONE(void, scratch.panel, "setFrameOrigin:", CGPoint, CGPointMake(x, y));
            return;
        }
    }
    CGRect sf = rect(screen, "visibleFrame");
    double x = round(CGRectGetMaxX(sf) - ScratchW - 24);
    double y = round(CGRectGetMaxY(sf) - ScratchH - 24);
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
        ONE(void, scratch.countLabel, "setStringValue:", id, STR("Couldn’t open note"));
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
    }
    ONE(void, GET(CLS("NSApplication"), "sharedApplication"), "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, scratch.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, scratch.panel, "makeFirstResponder:", id, scratch.textView);
    scratchCheckLinks();
}

static void scratchClose(bool restoreApp) {
    scratchFlush(false);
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
