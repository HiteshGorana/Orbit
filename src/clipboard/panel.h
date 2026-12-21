#pragma once

static void clipEnsurePanel(void) {
    if (clip.panel)
        return;
    double initH = ClipHeaderH + ClipRowH + 8 + ClipFootH;
    CGRect frame = CGRectMake(0, 0, ClipW, initH);
    // Borderless nonactivating NSPanel returns NO from canBecomeKeyWindow unless overridden.
    Class panelCls = CLS("OrbitClipPanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitClipPanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)clipPanelCanBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)clipPanelCanBecomeMain, "c@:");
        objc_registerClassPair(panelCls);
    }
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, NO);
    ONE(void, panel, "setAcceptsMouseMovedEvents:", BOOL, YES);

    id fx = newGlassView(frame, UIPopover, BehindWindow, 14);
    id layer = GET(fx, "layer");
    ONE(void, layer, "setBorderWidth:", double, 0.5);
    ONE(void, panel, "setContentView:", id, fx);

    id iconView = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, indicatorImage());
    ONE(void, iconView, "setImageScaling:", long, 3);
    ONE(void, fx, "addSubview:", id, iconView);

    id pipe = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(40, 13, 1, 16));
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, pipe);

    id search = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect, CGRectMake(48, 0, ClipW - 82, 22));
    ONE(void, search, "setPlaceholderString:", id, STR("Search clipboard…"));
    ONE(void, search, "setBordered:", BOOL, NO);
    ONE(void, search, "setDrawsBackground:", BOOL, NO);
    ONE(void, search, "setEditable:", BOOL, YES);
    ONE(void, search, "setSelectable:", BOOL, YES);
    ONE(void, search, "setEnabled:", BOOL, YES);
    ONE(void, search, "setUsesSingleLineMode:", BOOL, YES);
    ONE(void, search, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, search, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        13.5, -0.05));
    ONE(void, search, "setFocusRingType:", long, 1);
    ONE(void, fx, "addSubview:", id, search);

    Class delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitClipDelegate", 0);
    class_addMethod(delCls, sel_registerName("controlTextDidChange:"), (IMP)clipSearchChanged, "v@:@");
    class_addMethod(delCls, sel_registerName("closePanel:"), (IMP)clipCloseClicked, "v@:@");
    class_addMethod(delCls, sel_registerName("groupAction:"), (IMP)clipGroupAction, "v@:@");
    objc_registerClassPair(delCls);
    clip.target = GET(delCls, "new");
    ONE(void, search, "setDelegate:", id, clip.target);

    id closeBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("xmark", "Close", 11., 0.25), clip.target, sel_registerName("closePanel:"));
    ONE(void, closeBtn, "setBordered:", BOOL, NO);
    ONE(void, closeBtn, "setBezelStyle:", long, 0);
    ONE(void, closeBtn, "setToolTip:", id, STR("Close (Esc)"));
    ONE(void, fx, "addSubview:", id, closeBtn);

    id hSep = clipMakeSeparator();
    ONE(void, fx, "addSubview:", id, hSep);

    Class viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitClipListView", 0);
    class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)clipListDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(viewCls, sel_registerName("mouseDown:"), (IMP)clipListMouseDown, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseMoved:"), (IMP)clipListMouseMoved, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseExited:"), (IMP)clipListMouseExited, "v@:@");
    class_addMethod(viewCls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
    class_addMethod(viewCls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
    class_addMethod(viewCls, sel_registerName("scrollWheel:"), (IMP)clipListScroll, "v@:@");
    class_addMethod(viewCls, sel_registerName("scrollHistory:"), (IMP)clipScrollerChanged, "v@:@");
    objc_registerClassPair(viewCls);
    id listView =
        ONE(id, GET(viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, ClipFootH, ClipW, ClipRowH + 8));
    ONE(void, fx, "addSubview:", id, listView);

    // A standalone legacy-style scroller stays visible even with auto-hiding system scrollbars.
    Class scrollerCls = objc_allocateClassPair(CLS("NSScroller"), "OrbitClipScroller", 0);
    SEL slot = sel_registerName("drawKnobSlotInRect:highlight:");
    class_addMethod(scrollerCls, slot, (IMP)clipDrawScrollTrack,
                    method_getTypeEncoding(class_getInstanceMethod(CLS("NSScroller"), slot)));
    class_addMethod(scrollerCls, sel_registerName("drawKnob"), (IMP)clipDrawScrollKnob, "v@:");
    objc_registerClassPair(scrollerCls);
    double height = ClipVisibleRows * ClipRowH;
    id scroller = ONE(id, GET(scrollerCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 12, height));
    ONE(void, scroller, "setScrollerStyle:", long, 0);
    ONE(void, scroller, "setControlSize:", long, 1);
    double width = ((double (*)(id, SEL, long, long))objc_msgSend)(
        (id)CLS("NSScroller"), sel_registerName("scrollerWidthForControlSize:scrollerStyle:"), 1, 0);
    ONE(void, scroller, "setFrame:", CGRect, CGRectMake(ClipW - width, 4, width, height));
    ONE(void, scroller, "setTarget:", id, listView);
    ONE(void, scroller, "setAction:", SEL, sel_registerName("scrollHistory:"));
    ONE(void, scroller, "setEnabled:", BOOL, YES);
    ONE(void, scroller, "setAccessibilityLabel:", id, STR("Clipboard history"));
    ONE(void, listView, "addSubview:", id, scroller);
    clip.scroller = scroller;
    MSG(void, scroller, "release");

    id fSep = clipMakeSeparator();
    ONE(void, fx, "addSubview:", id, fSep);

    id hint = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(clipDefaultHint));
    ONE(void, hint, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 10.));
    ONE(void, hint, "setTextColor:", id, uiInkColor(0.45));
    ONE(void, hint, "setAlignment:", long, 1);
    ONE(void, fx, "addSubview:", id, hint);

    MSG(void, fSep, "release");
    MSG(void, hSep, "release");
    MSG(void, pipe, "release");
    MSG(void, listView, "release");
    MSG(void, search, "release");
    MSG(void, fx, "release");

    clip.panel = panel;
    clip.fxView = fx;
    clip.searchIcon = iconView;
    clip.headerPipe = pipe;
    clip.searchField = search;
    clip.closeBtn = closeBtn;
    clip.headerSep = hSep;
    clip.listView = listView;
    clip.footSep = fSep;
    clip.hintLabel = hint;
    clipRefreshLayerColors();
}

static void toggleClipboard(void) {
    if (clip.visible) {
        clipClosePanel(true);
        return;
    }
    if (quitting || sessionLocked || captureRunning())
        return;
    switcherClosePanel(false);
    pmClosePanel(false);
    closeRules();
    clipCancelPaste();
    if (!clip.paused)
        clipScheduleCaptureIfChanged();
    clipEnsurePanel();
    id prev = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
    if (prev && MSG(pid_t, prev, "processIdentifier") != getpid())
        clip.prevApp = MSG(id, prev, "retain");

    // Suspend configured global shortcuts so Escape and typing go to this panel even in service mode.
    clearKeysFrom(0);
    clip.suspendedKeys = true;

    clip.query[0] = '\0';
    clip.selected = 0;
    clip.scrollOffset = 0;
    clip.scrollRemainder = 0;
    clip.hoverRow = -1;
    clip.userMoved = false;
    clip.preview = false;
    ONE(void, clip.searchField, "setStringValue:", id, STR(""));
    clipResetHint();
    clipRebuildFilter(0);

    double h = ClipHeaderH + clipContentHeight() + ClipFootH;
    CGRect f = clipPanelFrame(h);
    clip.anchorTopY = CGRectGetMaxY(f);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(clip.panel, sel_registerName("setFrame:display:"), f, YES);
    clipLayoutPanel();
    clipRefreshLayerColors();
    ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
    clip.visible = true;
    uint64_t gen = ++clip.openGen;
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, clip.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, clip.panel, "makeFirstResponder:", id, clip.searchField);

    clip.keyMonitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          return clipMonitorKey(ev, gen, GET(app, "keyWindow"));
        });

    clip.outsideMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (clip.visible && clip.openGen == gen)
              clipClosePanel(false);
        });

    void (^dismiss)(id) = ^(id note) {
      (void)note;
      if (clip.visible && clip.openGen == gen)
          clipClosePanel(false);
    };
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    SEL observe = sel_registerName("addObserverForName:object:queue:usingBlock:");
    id queue = GET(CLS("NSOperationQueue"), "mainQueue");
    clip.resignObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSApplicationDidResignActiveNotification, app, queue, dismiss);
    clip.resignKeyObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSWindowDidResignKeyNotification, clip.panel, queue, dismiss);
}

static void clipboardAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    toggleClipboard();
}
