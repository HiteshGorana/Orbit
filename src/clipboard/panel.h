#pragma once

static void clipEnsurePanel(void) {
    if (clip.panel)
        return;
    // Borderless nonactivating NSPanel returns NO from canBecomeKeyWindow unless overridden.
    Class delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitClipDelegate", 0);
    class_addMethod(delCls, sel_registerName("controlTextDidChange:"), (IMP)clipSearchChanged, "v@:@");
    class_addMethod(delCls, sel_registerName("closePanel:"), (IMP)clipCloseClicked, "v@:@");
    class_addMethod(delCls, sel_registerName("groupAction:"), (IMP)clipGroupAction, "v@:@");
    class_addMethod(delCls, sel_registerName("filterAction:"), (IMP)clipFilterAction, "v@:@");
    class_addMethod(delCls, sel_registerName("moreActions:"), (IMP)clipMoreActions, "v@:@");
    class_addMethod(delCls, sel_registerName("itemAction:"), (IMP)clipItemAction, "v@:@");
    class_addMethod(delCls, sel_registerName("previewBack:"), (IMP)clipBackClicked, "v@:@");
    objc_registerClassPair(delCls);
    clip.target = GET(delCls, "new");
    Class viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitClipListView", 0);
    class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)clipListDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(viewCls, sel_registerName("mouseDown:"), (IMP)clipListMouseDown, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseMoved:"), (IMP)clipListMouseMoved, "v@:@");
    class_addMethod(viewCls, sel_registerName("mouseExited:"), (IMP)clipListMouseExited, "v@:@");
    class_addMethod(viewCls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
    class_addMethod(viewCls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
    class_addMethod(viewCls, sel_registerName("scrollWheel:"), (IMP)clipListScroll, "v@:@");
    class_addMethod(viewCls, sel_registerName("scrollHistory:"), (IMP)clipScrollerChanged, "v@:@");
    class_addMethod(viewCls, sel_registerName("rightMouseDown:"), (IMP)clipListMouseDown, "v@:@");
    class_addMethod(viewCls, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)clipAppearanceChanged, "v@:");
    class_addMethod(viewCls, sel_registerName("accessibilityValue"), (IMP)clipListValue, "@@:");
    objc_registerClassPair(viewCls);
    clipSurface =
        makeOrbitPanel(viewCls, clip.target, sel_registerName("closePanel:"), "Search clipboard…", clipDefaultHint);
    clip.panel = clipSurface.panel;
    clip.searchField = clipSurface.searchField;
    clip.hintLabel = clipSurface.hintLabel;
    clip.listView = clipSurface.listView;
    id listView = clip.listView;
    styleOrbitSearch(clipSurface);
    clip.backButton = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("chevron.left", "Back", 11., .25), clip.target, sel_registerName("previewBack:"));
    ONE(void, clip.backButton, "setBordered:", BOOL, NO);
    ONE(void, clip.backButton, "setContentTintColor:", id, uiInkColor(.62));
    ONE(void, clip.backButton, "setToolTip:", id, STR("Back (Tab or Esc)"));
    ONE(void, clip.backButton, "setAccessibilityLabel:", id, STR("Back to clipboard history"));
    ONE(void, clipSurface.fxView, "addSubview:", id, clip.backButton);
    ONE(void, listView, "setAccessibilityElement:", BOOL, YES);
    ONE(void, listView, "setAccessibilityRole:", id, STR("AXGroup"));
    ONE(void, listView, "setAccessibilityLabel:", id, STR("Clipboard history"));
    ONE(void, clip.searchField, "setAccessibilityLabel:", id, STR("Search clipboard"));
    clip.moreButton = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("ellipsis", "More actions", 13., .25), clip.target, sel_registerName("moreActions:"));
    ONE(void, clip.moreButton, "setBordered:", BOOL, NO);
    ONE(void, clip.moreButton, "setToolTip:", id, STR("More actions"));
    ONE(void, clip.moreButton, "setFrame:", CGRect, CGRectMake(ClipW - 40, 2, 30, 24));
    ONE(void, clipSurface.fxView, "addSubview:", id, clip.moreButton);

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

    clipRefreshLayerColors();
}

static void toggleClipboard(void) {
    if (clip.visible) {
        clipClosePanel(true);
        return;
    }
    if (quitting || sessionLocked || captureRunning())
        return;
    taskClose();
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
