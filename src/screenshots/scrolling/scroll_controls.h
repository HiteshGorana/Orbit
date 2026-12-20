#pragma once

static void scrollStatus(const char *title) {
    ScrollPixels *p = &scrolling.data;
    bool recovery = !title && p->unmatched;
    bool reverse = p->reverse != recovery;
    const char *symbol =
        p->horizontal ? (reverse ? "arrow.left" : "arrow.right") : (reverse ? "arrow.up" : "arrow.down");
    id tint = GET(CLS("NSColor"), recovery ? "systemOrangeColor" : "systemBlueColor");
    if (!scrolling.direction || strcmp(scrolling.direction, symbol)) {
        scrolling.direction = symbol;
        id image = toolSymbol(scrolling.arrow, symbol, "Scroll direction", 15);
        ONE(void, scrolling.arrow, "setImage:", id, image);
    }
    ONE(void, scrolling.arrow, "setContentTintColor:", id, tint);
    char size[64];
    if (recovery)
        title = "Scroll back slowly";
    if (!title) {
        snprintf(size, sizeof size, "%zu × %zu", p->horizontal ? p->length : p->width,
                 p->horizontal ? p->height : p->length);
        title = size;
    }
    ONE(void, scrolling.dimensions, "setTextColor:", id, recovery ? tint : GET(CLS("NSColor"), "labelColor"));
    ONE(void, scrolling.dimensions, "setStringValue:", id, STR(title));
}

static void showScrollController(void) {
    Surface *screen = editor.active;
    CGRect frame = CGRectMake(CGRectGetMidX(editor.bar) - 132, editor.bar.origin.y, 264, 44);
    frame = moveBox(frame, CGPointZero, CGRectInset(screen->bounds, 6, 6));
    frame = CGRectOffset(frame, screen->frame.origin.x, screen->frame.origin.y);
    id display = GET(screen->window, "screen");
    if (display) {
        CGRect visible = CGRectIntersection(screen->frame, rect(display, "visibleFrame"));
        if (visible.size.width >= frame.size.width && visible.size.height >= frame.size.height)
            frame = moveBox(frame, CGPointZero, visible);
    }
    id window = scrolling.window = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("OrbitCaptureWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        frame, 0, 2, NO);
    ONE(void, window, "setReleasedWhenClosed:", BOOL, NO);
    ONE(void, window, "setAnimationBehavior:", long, 2);
    ONE(void, window, "setCollectionBehavior:", unsigned long,
        MSG(unsigned long, screen->window, "collectionBehavior"));
    ONE(void, window, "setOpaque:", BOOL, NO);
    ONE(void, window, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    id panel = popupPanel(GET(window, "contentView"), (CGRect){CGPointZero, frame.size});
    ONE(void, panel, "setBlendingMode:", long, 0);
    id grip = toolView(panel, CGRectMake(5, 4, 28, 36), Grip, false);
    ONE(void, grip, "setAlphaValue:", double, .48);
    scrolling.arrow = toolView(panel, CGRectMake(33, 4, 26, 36), Separator, false);
    id field = scrolling.dimensions = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(""));
    ONE(void, field, "setFrame:", CGRect, CGRectMake(60, 13, 118, 18));
    ONE(void, field, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13));
    ONE(void, field, "setAlignment:", long, TARGET_ABI_USES_IOS_VALUES ? 1 : 2);
    ONE(void, panel, "addSubview:", id, field);
    scrollStatus(NULL);
    setTint(toolView(panel, CGRectMake(182, 11, 1, 22), Separator, false), DividerTint);
    scrolling.done = toolView(panel, CGRectMake(187, 4, 36, 36), Separator, false);
    id check = toolSymbol(scrolling.done, "checkmark", "Done", 16);
    ONE(void, scrolling.done, "setImage:", id, check);
    ONE(void, scrolling.done, "setContentTintColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, scrolling.done, "setToolTip:", id, STR("Done  ↩"));
    scrolling.cancel = toolView(panel, CGRectMake(223, 4, 36, 36), Close, false);
    ONE(void, scrolling.cancel, "setContentTintColor:", id, GET(CLS("NSColor"), "secondaryLabelColor"));
    for (size_t i = 0; i < editor.count; i++)
        if (&editor.screens[i] != screen)
            ONE(void, editor.screens[i].window, "orderOut:", id, NULL);
    ONE(void, editor.toolbar, "setHidden:", BOOL, YES);
    ONE(void, editor.formatPanel, "setHidden:", BOOL, YES);
    ONE(void, editor.stylePanel, "setHidden:", BOOL, YES);
    ONE(void, screen->window, "setOpaque:", BOOL, NO);
    ONE(void, screen->window, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, screen->window, "setIgnoresMouseEvents:", BOOL, YES);
    syncSurface(screen);
    ONE(void, screen->overlay ? screen->overlay : screen->view, "setNeedsDisplay:", BOOL, YES);
    // Keep the controls above their overlay on the same Space, including fullscreen.
    ((void (*)(id, SEL, id, long))objc_msgSend)(screen->window, sel_registerName("addChildWindow:ordered:"), window, 1);
    MSG(void, window, "orderFrontRegardless");
    ONE(void, window, "makeKeyAndOrderFront:", id, NULL);
}

static void closeScrollController(void) {
    ONE(void, GET(scrolling.window, "parentWindow"), "removeChildWindow:", id, scrolling.window);
    MSG(void, scrolling.window, "close");
    MSG(void, scrolling.window, "release");
}

static void unregisterScrollKeys(void) {
    for (int i = 0; i < 2; i++)
        if (scrolling.keys[i])
            UnregisterEventHotKey(scrolling.keys[i]);
    if (scrolling.handler)
        RemoveEventHandler(scrolling.handler);
}

static OSStatus scrollHotKey(EventHandlerCallRef next, EventRef event, void *context) {
    (void)next;
    (void)context;
    EventHotKeyID key;
    if (!scrolling.window ||
        GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof key, NULL, &key) ||
        key.signature != 0x41534352 || key.id / 2 != generation)
        return eventNotHandledErr;
    if (key.id & 1)
        endScroll(true);
    else
        requestScrollFinish();
    return noErr;
}
// Reserve only the two unmodified keys during a live capture. A global
// NSEvent monitor would also deliver Return to the user's document.
static void registerScrollKeys(void) {
    EventTypeSpec spec = {kEventClassKeyboard, kEventHotKeyPressed};
    if (InstallApplicationEventHandler(scrollHotKey, 1, &spec, NULL, &scrolling.handler))
        return;
    for (unsigned i = 0; i < 2; i++) {
        EventHotKeyID key = {0x41534352, generation * 2 + i};
        EventHotKeyRef ref = NULL;
        if (!RegisterEventHotKey(i ? kVK_Escape : kVK_Return, 0, key, GetApplicationEventTarget(), 0, &ref))
            scrolling.keys[i] = ref;
    }
}

static id scrollEvent(id event) {
    long type = MSG(long, event, "type");
    if (type == KeyDown) {
        unsigned short key = MSG(unsigned short, event, "keyCode");
        if (key == kVK_Escape)
            endScroll(true);
        else if (key == kVK_Return)
            requestScrollFinish();
        else
            return event;
    } else if (type == LeftDown && GET(event, "window") == scrolling.window) {
        CGPoint point = MSG(CGPoint, event, "locationInWindow");
        if (CGRectContainsPoint(rect(scrolling.cancel, "frame"), point))
            endScroll(true);
        else if (CGRectContainsPoint(rect(scrolling.done, "frame"), point))
            requestScrollFinish();
        else
            ONE(void, scrolling.window, "performWindowDragWithEvent:", id, event);
    } else
        return event;
    return NULL;
}
