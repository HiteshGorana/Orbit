#pragma once

static id clipMakeSeparator(void) {
    id sep = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, ClipW, 1));
    ONE(void, sep, "setWantsLayer:", BOOL, YES);
    return sep;
}

static void clipCloseClicked(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    clipClosePanel(true);
}

static BOOL clipPanelCanBecomeKey(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}
static BOOL clipPanelCanBecomeMain(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return NO;
}
static BOOL clipAcceptsFirstMouse(id self, SEL cmd, id event) {
    (void)self;
    (void)cmd;
    (void)event;
    return YES;
}
