#pragma once

static void welcomeAction(id self, SEL selector, id sender) {
    (void)self;
    (void)selector;
    (void)sender;
    runOnboarding((SetupRequest){.mode = SetupReplay, .config = &cfg});
}
static void showMenuHint(void) {
    id button = GET(item, "button");
    if (quitting || !GET(button, "window"))
        return;
    id popover = GET(CLS("NSPopover"), "new");
    id controller = GET(CLS("NSViewController"), "new");
    id view = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 300, 86));
    panelLabel(view, STR(ORBIT_NAME " is running"), CGRectMake(18, 50, 270, 22), uiInkColor(1), 16);
    panelLabel(view, STR("Click here for workspaces and settings."), CGRectMake(18, 22, 270, 20), uiInkColor(.8), 13);
    ONE(void, controller, "setView:", id, view);
    ONE(void, popover, "setContentViewController:", id, controller);
    ONE(void, popover, "setBehavior:", long, 1);
    ((void (*)(id, SEL, CGRect, id, long))objc_msgSend)(
        popover, sel_registerName("showRelativeToRect:ofView:preferredEdge:"), rect(button, "bounds"), button, 1);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 6 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      MSG(void, popover, "close");
      MSG(void, popover, "release");
    });
    MSG(void, controller, "release");
    MSG(void, view, "release");
}
