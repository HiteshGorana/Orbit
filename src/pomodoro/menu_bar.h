#pragma once

// A subview in NSStatusBarButton makes AppKit continuously redraw menu bar
// replicas. Keep one native attributed title and anchor the toolbar to its suffix.
static double timerWidth;
static id timerStatusDot(bool paused, bool isBreak) {
    id attachment = GET(CLS("NSTextAttachment"), "new");
    if (paused) {
        id image = ((id (*)(id, SEL, id, id))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"),
            STR("pause.fill"), STR("Paused"));
        id config = ((id (*)(id, SEL, double, double))objc_msgSend)(
            (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), 9.5, .4);
        image = ONE(id, image, "imageWithSymbolConfiguration:", id, config);
        ONE(void, image, "setTemplate:", BOOL, YES);
        ONE(void, attachment, "setImage:", id, image);
        ONE(void, attachment, "setBounds:", CGRect, CGRectMake(0, -0.5, 9.5, 9.5));
    } else {
        double side = 7.;
        id dot = ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
            (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(side, side), NO,
            ^BOOL(CGRect bounds) {
              (void)bounds;
              MSG(void, timerAccent(isBreak), "setFill");
              id path = ONE(id, CLS("NSBezierPath"), "bezierPathWithOvalInRect:", CGRect,
                            CGRectMake(0.25, 0.25, side - 0.5, side - 0.5));
              MSG(void, path, "fill");
              return YES;
            });
        ONE(void, attachment, "setImage:", id, dot);
        ONE(void, attachment, "setBounds:", CGRect, CGRectMake(0, 1.0, side, side));
    }
    id str = ONE(id, CLS("NSAttributedString"), "attributedStringWithAttachment:", id, attachment);
    MSG(void, attachment, "release");
    return str;
}
static void setTimerTitle(id button) {
    if (!button)
        return;
    if (managementDisabled && !countdown[0] && !scratchpadVisible()) {
        timerWidth = 0;
        ONE(void, button, "setTitle:", id, STR(""));
        ONE(void, button, "setImagePosition:", long, 1);
        if (appliedLen != 0) {
            ONE(void, item, "setLength:", double, -1.);
            appliedLen = 0;
        }
        return;
    }
    if (managementDisabled)
        ONE(void, button, "setImagePosition:", long, 2);
    id title = ONE(id, GET(CLS("NSMutableAttributedString"), "alloc"), "initWithString:", id, STR(indicatorTitle));
    id attrs = GET(CLS("NSMutableDictionary"), "dictionary");
    id thin = ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"),
                                                              sel_registerName("systemFontOfSize:weight:"), 13., -.4);
    ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), thin, NSFontAttributeName);
    ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), uiInkColor(0.28),
                                              NSForegroundColorAttributeName);
    timerWidth = 0;
    id divider = ((id (*)(id, SEL, id, id))objc_msgSend)(
        GET(CLS("NSAttributedString"), "alloc"), sel_registerName("initWithString:attributes:"), STR("  │  "), attrs);
    if (countdown[0]) {
        ONE(void, title, "appendAttributedString:", id, divider);
        id indicatorGlyph = timerStatusDot(!pomo.source, pomo.mode != FocusTime);
        id space = ((id (*)(id, SEL, id, id))objc_msgSend)(
            GET(CLS("NSAttributedString"), "alloc"), sel_registerName("initWithString:attributes:"), STR("  "), attrs);
        ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), timerFont(13),
                                                  NSFontAttributeName);
        ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), timerColor(),
                                                  NSForegroundColorAttributeName);
        id digits = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                            sel_registerName("initWithString:attributes:"),
                                                            STR(countdown), attrs);
        timerWidth = ceil(MSG(CGSize, indicatorGlyph, "size").width + MSG(CGSize, space, "size").width +
                          MSG(CGSize, digits, "size").width);
        ONE(void, title, "appendAttributedString:", id, indicatorGlyph);
        ONE(void, title, "appendAttributedString:", id, space);
        ONE(void, title, "appendAttributedString:", id, digits);
        MSG(void, space, "release");
        MSG(void, digits, "release");
    }
    if (scratchpadVisible())
        scratchpadAppendIcon(title, divider);
    MSG(void, divider, "release");
    ONE(void, button, "setAttributedTitle:", id, title);
    MSG(void, title, "release");
    if (appliedLen != 0) {
        ONE(void, item, "setLength:", double, -1.);
        appliedLen = 0;
    }
}
static CGRect timerRect(id button) {
    CGRect frame = rect(button, "bounds");
    if (!countdown[0])
        return frame;
    frame.origin.x = fmax(0, frame.size.width - scratchpadWidth() - timerWidth);
    frame.size.width = timerWidth;
    return frame;
}
static void positionTimerPanel(id anchorButton) {
    id win = GET(anchorButton, "window");
    CGRect anchor = timerRect(anchorButton);
    CGRect inWin = ((CGRect (*)(id, SEL, CGRect, id))objc_msgSend)(
        anchorButton, sel_registerName("convertRect:toView:"), anchor, NULL);
    CGRect screenRect = win ? ONE(CGRect, win, "convertRectToScreen:", CGRect, inWin) : inWin;
    id screen = (win && GET(win, "screen")) ? GET(win, "screen") : GET(CLS("NSScreen"), "mainScreen");
    CGRect visible = screen ? rect(screen, "visibleFrame") : CGRectMake(0, 0, 1440, 900);
    double x = round(CGRectGetMidX(screenRect) - TimerWidth * 0.5);
    double minX = CGRectGetMinX(visible) + 8.;
    double maxX = CGRectGetMaxX(visible) - TimerWidth - 8.;
    if (x < minX)
        x = minX;
    if (x > maxX)
        x = maxX;
    double top = round(CGRectGetMinY(screenRect) - 6.);
    if (top > CGRectGetMaxY(visible) - 6.)
        top = CGRectGetMaxY(visible) - 6.;
    pomo.topY = top;
    setTimerPanelHeight(TimerHeight, TimerRadius);
    CGRect frame = rect(pomo.popover, "frame");
    frame.origin.x = x;
    frame.origin.y = round(top - frame.size.height);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(pomo.popover, sel_registerName("setFrame:display:"), frame, YES);
}
// A menu bar app can remain inactive across clicks in other applications.
static const unsigned long timerMouseDowns = (1UL << 1) | (1UL << 3) | (1UL << 25);
static void timerOutsideClick(unsigned generation) {
    if (generation == pomo.generation)
        dismissTimerPopover();
}
static void openTimer(id self, id sender) {
    if (timerShown()) {
        dismissTimerPopover();
        return;
    }
    if (!pomo.popover)
        buildTimerToolbar(self);
    expandTimer(self, false);
    timerControls();
    positionTimerPanel(sender);
    MSG(void, pomo.popover, "orderFrontRegardless");
    showTimerValue();
    if (!pomo.outsideMonitor) {
        unsigned generation = ++pomo.generation;
        pomo.outsideMonitor = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), timerMouseDowns,
            ^(id event) {
              (void)event;
              timerOutsideClick(generation);
            });
    }
    if (!pomo.keyMonitor) {
        pomo.keyMonitor = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 10,
            ^id(id event) {
              if (!timerShown())
                  return event;
              if (MSG(unsigned short, event, "keyCode") == 53) { // Escape
                  if (pomo.settingsView &&
                      ONE(BOOL, GET(pomo.popover, "firstResponder"), "isKindOfClass:", Class, CLS("NSTextView"))) {
                      finishTimerEditing();
                  } else {
                      dismissTimerPopover();
                  }
                  return NULL;
              }
              return event;
            });
    }
}
static id timerLocalClick(id target, id event) {
    // The local monitor sees each new press before AppKit starts continuous tracking.
    pomo.repeats = 0;
    id button = GET(item, "button");
    id window = GET(event, "window");
    long type = MSG(long, event, "type");
    bool secondary = type == 3 || (type == 1 && (MSG(unsigned long, event, "modifierFlags") & (1UL << 18)));
    if (!secondary || window != GET(button, "window")) {
        // Keep clicks in the toolbar and its native picker menus intact.
        if (pomo.popover && window != pomo.popover && MSG(long, window, "level") != kCGPopUpMenuWindowLevel)
            dismissTimerPopover();
        return event;
    }
    openTimer(target, button);
    return NULL;
}
