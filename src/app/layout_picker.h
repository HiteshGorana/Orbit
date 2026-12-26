#pragma once

static struct {
    OrbitPanel chrome, tip;
    uint64_t tipGeneration, openGen;
    id tint, mark, options[LayoutCount], labelAttrs[2];
    id prevApp, keyMonitor, outsideMonitor, resignObserver, resignKeyObserver;
    int selected, hover, orientation;
    bool visible, suspendedKeys;
} layoutPicker;

static const char *const layoutNames[] = {"Tiling", "Smart", "Center", "Manual", "Master"};
static const int layoutOrder[LayoutCount] = {LayoutManual, LayoutTiling, LayoutMaster, LayoutSmart, LayoutCenter};
static const char *const masterLabels[MasterCount] = {"Master Left", "Master Right", "Master Top", "Master Bottom",
                                                      "Master Centered"};
static const char *layoutUnavailable(void) {
    if (tilingPaused)
        return "Resume tiling to change layouts.";
    if (MSG(unsigned long, GET(CLS("NSScreen"), "screens"), "count") != 1)
        return "Window Layout requires a single display.";
    return NULL;
}

static void layoutWindow(CGRect frame, id fill) {
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"),
        fill ? frame : CGRectInset(frame, .75, .75), 3., 3.);
    if (fill) {
        MSG(void, fill, "setFill");
        MSG(void, path, "fill");
    } else {
        ONE(void, path, "setLineWidth:", double, 1.5);
        MSG(void, path, "stroke");
    }
}

static void layoutOptionDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    int i = (int)MSG(long, self, "tag");
    bool active = desktopLayout() == i;
    bool selected = layoutPicker.selected == i;
    bool enabled = MSG(BOOL, self, "isEnabled");
    CGRect bounds = rect(self, "bounds");
    bool contrast = orbitHighContrast();
    if (active)
        orbitPanelFill(bounds, clipRgba(.38, .65, .92, contrast ? .48 : .34), 12);
    else if (enabled && layoutPicker.hover == i)
        orbitPanelFill(bounds, uiInkColor(.09), 12);
    id ink = uiInkColor(active || contrast ? 1. : .94);
    MSG(void, ink, "setStroke");
    if (selected && !active && enabled)
        orbitPanelFill(CGRectMake(32, 65, 32, 2), ink, 1);
    if (i == LayoutManual) {
        // Omit the occluded edges of the rear window so the overlap stays transparent.
        id context = GET(CLS("NSGraphicsContext"), "currentContext");
        CGContextRef cg = MSG(CGContextRef, context, "CGContext");
        CGContextSaveGState(cg);
        CGContextAddRect(cg, bounds);
        CGContextAddRect(cg, CGRectMake(39, 19, 30, 19));
        CGContextEOClip(cg);
        layoutWindow(CGRectMake(27, 10, 30, 19), NULL);
        CGContextRestoreGState(cg);
        layoutWindow(CGRectMake(39, 19, 30, 19), NULL);
    } else if (i == LayoutTiling) {
        layoutWindow(CGRectMake(24, 10, 20, 28), NULL);
        layoutWindow(CGRectMake(47, 10, 25, 12.5), NULL);
        layoutWindow(CGRectMake(47, 25.5, 25, 12.5), NULL);
    } else if (i == LayoutMaster) {
        int side = layoutPicker.orientation;
        if (side == MasterCentered) {
            layoutWindow(CGRectMake(36, 10, 24, 28), ink);
            for (int j = 0; j < 2; j++) {
                layoutWindow(CGRectMake(24, 10 + j * 15, 10, 13), NULL);
                layoutWindow(CGRectMake(62, 10 + j * 15, 10, 13), NULL);
            }
        } else if (side == MasterTop || side == MasterBottom) {
            layoutWindow(CGRectMake(24, side == MasterTop ? 10 : 21, 48, 17), ink);
            for (int j = 0; j < 3; j++)
                layoutWindow(CGRectMake(24 + j * 17, side == MasterTop ? 29 : 10, 14, 9), NULL);
        } else {
            layoutWindow(CGRectMake(side == MasterLeft ? 24 : 42, 10, 30, 28), ink);
            for (int j = 0; j < 3; j++)
                layoutWindow(CGRectMake(side == MasterLeft ? 56 : 24, 10 + j * 10, 16, 8), NULL);
        }
    } else if (i == LayoutSmart) {
        layoutWindow(CGRectMake(24, 10, 16, 28), ink);
        layoutWindow(CGRectMake(43, 10, 14, 28), NULL);
        layoutWindow(CGRectMake(60, 10, 12, 28), NULL);
    } else {
        id muted = uiInkColor(contrast ? .55 : .32);
        layoutWindow(CGRectMake(24, 12, 13, 24), muted);
        layoutWindow(CGRectMake(40, 10, 16, 28), ink);
        layoutWindow(CGRectMake(59, 12, 13, 24), muted);
    }
    id attrs = layoutPicker.labelAttrs[active || contrast];
    CGSize size = ONE(CGSize, STR(layoutNames[i]), "sizeWithAttributes:", id, attrs);
    clipDrawText(layoutNames[i], CGRectMake(round(48 - size.width / 2), 43, size.width + 2, 18), attrs, false);
}

static void layoutShortcut(const char *cmd, char *out, size_t size);

static void layoutTipHide(void) {
    layoutPicker.tipGeneration++;
    if (layoutPicker.tip.panel)
        ONE(void, layoutPicker.tip.panel, "orderOut:", id, NULL);
}

static void layoutTipUpdate(void) {
    id button = layoutPicker.options[LayoutMaster];
    if (!layoutPicker.visible || !MSG(BOOL, button, "isEnabled") ||
        (layoutPicker.selected != LayoutMaster && layoutPicker.hover != LayoutMaster)) {
        layoutTipHide();
        return;
    }
    char rotate[80] = {0}, promote[80] = {0}, text[256];
    layoutShortcut("master rotate", rotate, sizeof rotate);
    layoutShortcut("master promote", promote, sizeof promote);
    snprintf(text, sizeof text, "%s  ·  Space to rotate%s%s", masterLabels[layoutPicker.orientation], rotate, promote);
    ONE(void, button, "setAccessibilityHelp:", id, STR(text));
    uint64_t generation = ++layoutPicker.tipGeneration;
    bool shown = layoutPicker.tip.panel && MSG(BOOL, layoutPicker.tip.panel, "isVisible");
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, shown ? 0 : 550 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (generation != layoutPicker.tipGeneration || !layoutPicker.visible || layoutUnavailable())
          return;
      OrbitPanel *tip = &layoutPicker.tip;
      if (!tip->panel) {
          *tip = makeOrbitSurface(CGRectMake(0, 0, 300, SwFootH));
          ONE(void, tip->panel, "setIgnoresMouseEvents:", BOOL, YES);
          ONE(void, tip->panel, "setBecomesKeyOnlyIfNeeded:", BOOL, YES);
          ONE(void, tip->panel, "setAppearance:", id, GET(layoutPicker.chrome.panel, "appearance"));
          tip->hintLabel = panelLabel(tip->fxView, STR(""), CGRectZero, uiInkColor(.92), 11.);
          ONE(void, tip->hintLabel, "setAlignment:", long, 1);
      }
      ONE(void, tip->hintLabel, "setStringValue:", id, GET(button, "accessibilityHelp"));
      MSG(void, tip->hintLabel, "sizeToFit");
      CGSize size = rect(tip->hintLabel, "frame").size;
      CGRect panel = rect(layoutPicker.chrome.panel, "frame");
      double width = ceil(size.width) + 24;
      double mid = panel.origin.x + CGRectGetMidX(rect(button, "frame"));
      CGRect bounds = CGRectMake(round(mid - width / 2), panel.origin.y - SwFootH - 6, width, SwFootH);
      ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(tip->panel, sel_registerName("setFrame:display:"), bounds, YES);
      ONE(void, tip->hintLabel, "setFrame:", CGRect,
          CGRectMake(12, round((SwFootH - size.height) / 2), width - 24, size.height));
      refreshOrbitPanel(*tip);
      ONE(void, tip->panel, "orderFront:", id, NULL);
    });
}
static void layoutRefresh(void) {
    layoutTipUpdate();
    ONE(void, layoutPicker.options[LayoutMaster], "setAccessibilityLabel:", id,
        STR(masterLabels[layoutPicker.orientation]));
    for (int i = 0; i < LayoutCount; i++) {
        id button = layoutPicker.options[i];
        ONE(void, button, "setAccessibilityValue:", id,
            STR(i == desktopLayout()         ? (layoutPicker.selected == i ? "Current, selected" : "Current")
                : layoutPicker.selected == i ? "Selected"
                                             : ""));
        ONE(void, button, "setNeedsDisplay:", BOOL, YES);
    }
}

static void layoutHover(id self, SEL cmd, id event) {
    (void)event;
    int hover = cmd == sel_registerName("mouseExited:") ? -1 : (int)MSG(long, self, "tag");
    if (hover != layoutPicker.hover) {
        layoutPicker.hover = hover;
        layoutTipUpdate();
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void closeLayoutPicker(bool restoreApp) {
    if (!layoutPicker.visible)
        return;
    layoutPicker.visible = false;
    layoutPicker.openGen++;
    layoutTipHide();
    if (layoutPicker.keyMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, layoutPicker.keyMonitor);
        layoutPicker.keyMonitor = NULL;
    }
    if (layoutPicker.outsideMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, layoutPicker.outsideMonitor);
        layoutPicker.outsideMonitor = NULL;
    }
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    if (layoutPicker.resignObserver) {
        ONE(void, center, "removeObserver:", id, layoutPicker.resignObserver);
        layoutPicker.resignObserver = NULL;
    }
    if (layoutPicker.resignKeyObserver) {
        ONE(void, center, "removeObserver:", id, layoutPicker.resignKeyObserver);
        layoutPicker.resignKeyObserver = NULL;
    }
    if (layoutPicker.chrome.panel)
        ONE(void, layoutPicker.chrome.panel, "orderOut:", id, NULL);
    if (layoutPicker.suspendedKeys) {
        layoutPicker.suspendedKeys = false;
        if (!quitting && !sessionLocked && !captureRunning()) {
            char name[sizeof boundMode];
            strlcpy(name, boundMode, sizeof name);
            mode(name);
        }
    }
    id prev = layoutPicker.prevApp;
    layoutPicker.prevApp = NULL;
    if (prev) {
        if (restoreApp && !quitting)
            ONE(BOOL, prev, "activateWithOptions:", unsigned long, 1UL << 1);
        MSG(void, prev, "release");
    }
}

static void layoutFinish(bool apply) {
    if (!layoutPicker.visible)
        return;
    if (apply && !layoutUnavailable()) {
        if (layoutPicker.selected == LayoutMaster)
            setMasterLayout(layoutPicker.orientation);
        else if (layoutPicker.selected != desktopLayout())
            setDesktopLayout(layoutPicker.selected);
    }
    closeLayoutPicker(true);
}

static void layoutClick(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    layoutPicker.selected = (int)MSG(long, sender, "tag");
    layoutFinish(true);
}

static void layoutEnsurePanel(void) {
    if (layoutPicker.chrome.panel)
        return;
    CGRect frame = CGRectMake(0, 0, 600, 92);
    layoutPicker.chrome = makeOrbitSurface(frame);
    id fx = layoutPicker.chrome.fxView;
    ONE(void, layoutPicker.chrome.panel, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    ONE(void, GET(fx, "layer"), "setCornerRadius:", double, 20.);
    // Layer clipping alone leaves the behind-window material rectangular in the shadow.
    id mask = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), frame.size, NO,
        ^BOOL(CGRect bounds) {
          orbitPanelFill(bounds, GET(CLS("NSColor"), "whiteColor"), 20.);
          return YES;
        });
    ONE(void, fx, "setMaskImage:", id, mask);
    id tint = GET(CLS("NSView"), "new");
    ONE(void, tint, "setWantsLayer:", BOOL, YES);
    ONE(void, tint, "setFrame:", CGRect, frame);
    ONE(void, fx, "addSubview:", id, tint);
    layoutPicker.tint = tint;
    MSG(void, tint, "release");
    // Render the mark at 34 pt so its visible tiles match the 28 pt layout diagrams.
    id mark = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, orbitMarkImage(34., true));
    ONE(void, mark, "setFrame:", CGRect, CGRectMake(18, 29, 34, 34));
    ONE(void, fx, "addSubview:", id, mark);
    layoutPicker.mark = mark;
    id pipe = GET(CLS("NSView"), "new");
    ONE(void, pipe, "setWantsLayer:", BOOL, YES);
    ONE(void, pipe, "setFrame:", CGRect, CGRectMake(70, 21, 1, 50));
    ONE(void, fx, "addSubview:", id, pipe);
    layoutPicker.chrome.headerPipe = pipe;
    MSG(void, pipe, "release");
    layoutPicker.labelAttrs[0] = clipAttrsRetained(14., .23, uiInkColor(.86), false);
    layoutPicker.labelAttrs[1] = clipAttrsRetained(14., .23, uiInkColor(1.), false);
    Class cls = objc_allocateClassPair(CLS("NSButton"), "OrbitLayoutOption", 0);
    class_addMethod(cls, sel_registerName("drawRect:"), (IMP)layoutOptionDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(cls, sel_registerName("chooseLayout:"), (IMP)layoutClick, "v@:@");
    class_addMethod(cls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
    class_addMethod(cls, sel_registerName("mouseEntered:"), (IMP)layoutHover, "v@:@");
    class_addMethod(cls, sel_registerName("mouseExited:"), (IMP)layoutHover, "v@:@");
    objc_registerClassPair(cls);
    // Manual precedes the three original layouts in display and accessibility order.
    for (int slot = 0; slot < LayoutCount; slot++) {
        int i = layoutOrder[slot];
        id button = ONE(id, GET(cls, "alloc"), "initWithFrame:", CGRect, CGRectMake(86 + slot * 102, 10, 96, 72));
        ONE(void, button, "setTag:", long, i);
        ONE(void, button, "setBordered:", BOOL, NO);
        ONE(void, button, "setFocusRingType:", long, 1);
        ONE(void, button, "setTarget:", id, button);
        ONE(void, button, "setAction:", SEL, sel_registerName("chooseLayout:"));
        ONE(void, button, "setAccessibilityLabel:", id, STR(layoutNames[i]));
        ONE(void, fx, "addSubview:", id, button);
        layoutPicker.options[i] = button;
        MSG(void, button, "release");
    }
}

static bool layoutHandleKey(unsigned short code, unsigned long mods, bool repeat) {
    if (code == kVK_Escape)
        layoutFinish(false);
    else if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        if (!repeat && !layoutUnavailable())
            layoutFinish(true);
    } else if (code == kVK_Space) {
        if (!repeat && !layoutUnavailable()) {
            layoutPicker.selected = LayoutMaster;
            layoutPicker.orientation = (layoutPicker.orientation + 1) % MasterCount;
            layoutRefresh();
        }
    } else if (code == kVK_LeftArrow || code == kVK_RightArrow || code == kVK_Tab) {
        if (!layoutUnavailable()) {
            bool back = code == kVK_LeftArrow || (code == kVK_Tab && (mods & (1UL << 17)));
            for (int slot = 0; slot < LayoutCount; slot++)
                if (layoutOrder[slot] == layoutPicker.selected) {
                    layoutPicker.selected = layoutOrder[(slot + (back ? LayoutCount - 1 : 1)) % LayoutCount];
                    break;
                }
            layoutRefresh();
        }
    } else
        return false;
    return true;
}

static void openLayoutPicker(void) {
    if (managementDisabled || quitting || sessionLocked || captureRunning())
        return;
    taskClose();
    clipClosePanel(false);
    pmClosePanel(false);
    closeRules();
    id prev = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
    if (prev && MSG(pid_t, prev, "processIdentifier") != getpid())
        layoutPicker.prevApp = MSG(id, prev, "retain");

    // Suspend configured global shortcuts so Escape and navigation go to this panel even in service mode.
    clearKeysFrom(0);
    layoutPicker.suspendedKeys = true;
    layoutEnsurePanel();
    layoutPicker.orientation = masterOrientation();
    layoutPicker.selected = desktopLayout();
    layoutPicker.hover = -1;
    layoutPicker.visible = true;
    uint64_t gen = ++layoutPicker.openGen;
    ONE(void, layoutPicker.mark, "setAccessibilityLabel:", id, STR("Window Layout"));
    bool solid = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldReduceTransparency");
    id tint = clipRgba(.19, .20, .21, solid || orbitHighContrast() ? 1. : .72);
    ONE(void, GET(layoutPicker.tint, "layer"), "setBackgroundColor:", CGColorRef, MSG(CGColorRef, tint, "CGColor"));
    const char *tips[] = {"Restore the tiling tree.", "Scroll just enough to reveal the focused window.",
                          "Center the focused window.", "Move, resize and overlap windows freely on this desktop.",
                          "Press Space to rotate the master and stack."};
    const char *reason = layoutUnavailable();
    for (int i = 0; i < LayoutCount; i++) {
        ONE(void, layoutPicker.options[i], "setEnabled:", BOOL, !reason);
        ONE(void, layoutPicker.options[i], "setAlphaValue:", double, reason ? .65 : 1.);
        ONE(void, layoutPicker.options[i], "setToolTip:", id,
            i == LayoutMaster && !reason ? NULL : STR(reason ? reason : tips[i]));
        ONE(void, layoutPicker.options[i], "setAccessibilityHelp:", id, STR(reason ? reason : tips[i]));
    }
    ONE(void, layoutPicker.chrome.fxView, "setToolTip:", id, reason ? STR(reason) : NULL);
    layoutRefresh();
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    CGSize size = rect(layoutPicker.chrome.fxView, "bounds").size;
    ONE(void, layoutPicker.chrome.panel, "setFrameOrigin:", CGPoint,
        CGPointMake(round(CGRectGetMidX(vis) - size.width / 2), round(CGRectGetMidY(vis) - size.height / 2)));
    refreshOrbitPanel(layoutPicker.chrome);
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, layoutPicker.chrome.panel, "makeKeyAndOrderFront:", id, NULL);

    layoutPicker.keyMonitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          id panel = layoutPicker.chrome.panel;
          if (!layoutPicker.visible || layoutPicker.openGen != gen || GET(app, "keyWindow") != panel ||
              GET(ev, "window") != panel)
              return ev;
          return layoutHandleKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags"),
                                 MSG(BOOL, ev, "isARepeat"))
                     ? NULL
                     : ev;
        });

    layoutPicker.outsideMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (layoutPicker.visible && layoutPicker.openGen == gen)
              closeLayoutPicker(false);
        });

    void (^dismiss)(id) = ^(id note) {
      id source = GET(note, "object");
      if (source != app && source != layoutPicker.chrome.panel)
          return;
      if (layoutPicker.visible && layoutPicker.openGen == gen)
          closeLayoutPicker(false);
    };
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    SEL observe = sel_registerName("addObserverForName:object:queue:usingBlock:");
    id queue = GET(CLS("NSOperationQueue"), "mainQueue");
    layoutPicker.resignObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSApplicationDidResignActiveNotification, app, queue, dismiss);
    layoutPicker.resignKeyObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSWindowDidResignKeyNotification, NULL, queue, dismiss);
}

static void toggleLayoutPicker(void) {
    if (layoutPicker.visible)
        layoutFinish(false);
    else
        openLayoutPicker();
}

static void layoutPickerAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    toggleLayoutPicker();
}
