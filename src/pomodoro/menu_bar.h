#pragma once

// A subview in NSStatusBarButton makes AppKit continuously redraw menu bar
// replicas. Keep one native attributed title and anchor the toolbar to its suffix.
static double timerWidth;
static void setTimerTitle(id button) {
    id title = ONE(id, GET(CLS("NSMutableAttributedString"), "alloc"), "initWithString:", id, STR(indicatorTitle));
    id attrs = GET(CLS("NSMutableDictionary"), "dictionary");
    id thin = ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"),
                                                              sel_registerName("systemFontOfSize:weight:"), 13., -.4);
    ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), thin, NSFontAttributeName);
    id muted = ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), 1., 1., 1., .24);
    ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), muted,
                                              NSForegroundColorAttributeName);
    timerWidth = 0;
    if (countdown[0]) {
        id divider = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                             sel_registerName("initWithString:attributes:"),
                                                             STR("  │  "), attrs);
        ONE(void, title, "appendAttributedString:", id, divider);
        MSG(void, divider, "release");
        ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), timerFont(13),
                                                  NSFontAttributeName);
        ((void (*)(id, SEL, id, id))objc_msgSend)(attrs, sel_registerName("setObject:forKey:"), timerColor(),
                                                  NSForegroundColorAttributeName);
        id suffix = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                            sel_registerName("initWithString:attributes:"),
                                                            STR(countdown), attrs);
        timerWidth = ceil(MSG(CGSize, suffix, "size").width);
        ONE(void, title, "appendAttributedString:", id, suffix);
        MSG(void, suffix, "release");
    }
    ONE(void, button, "setAttributedTitle:", id, title);
    MSG(void, title, "release");
}
static CGRect timerRect(id button) {
    CGRect frame = rect(button, "bounds");
    frame.origin.x = fmax(0, frame.size.width - timerWidth);
    frame.size.width = timerWidth;
    return frame;
}
// A menu bar app can remain inactive across clicks in other applications.
static const unsigned long timerMouseDowns = (1UL << 1) | (1UL << 3) | (1UL << 25);
static void timerOutsideClick(unsigned generation) {
    if (generation == pomo.generation)
        MSG(void, pomo.popover, "close");
}
static void openTimer(id self, id sender) {
    if (MSG(BOOL, pomo.popover, "isShown")) {
        MSG(void, pomo.popover, "close");
        return;
    }
    if (!pomo.popover)
        buildTimerToolbar(self);
    expandTimer(self, false);
    timerControls();
    ONE(void, pomo.time, "setStringValue:", id, STR(countdown));
    ((void (*)(id, SEL, CGRect, id, long))objc_msgSend)(
        pomo.popover, sel_registerName("showRelativeToRect:ofView:preferredEdge:"), timerRect(sender), sender, 1);
    if (MSG(BOOL, pomo.popover, "isShown") && !pomo.outsideMonitor) {
        unsigned generation = ++pomo.generation;
        pomo.outsideMonitor = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
            (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), timerMouseDowns,
            ^(id event) {
              (void)event;
              timerOutsideClick(generation);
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
        if (pomo.popover && window != GET(pomo.time, "window") && MSG(long, window, "level") != kCGPopUpMenuWindowLevel)
            MSG(void, pomo.popover, "close");
        return event;
    }
    openTimer(target, button);
    return NULL;
}
