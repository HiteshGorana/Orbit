#pragma once

// Release the full-screen editor immediately. Only the passive confirmation
// stays in the capture worker until its completion callback exits the process.
static void tearDownCapture(void);
static id copyNotice;
static void copied(void) {
    Surface *screen = editor.active;
    CGRect frame = CGRectMake(CGRectGetMidX(editor.bar) - 52, editor.bar.origin.y + 4, 104, 36);
    frame = CGRectOffset(frame, screen->frame.origin.x, screen->frame.origin.y);
    copyNotice = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO); // Nonactivating
    id notice = copyNotice;
    ONE(void, notice, "setReleasedWhenClosed:", BOOL, NO);
    ONE(void, notice, "setIgnoresMouseEvents:", BOOL, YES);
    ONE(void, notice, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, notice, "setOpaque:", BOOL, NO);
    ONE(void, notice, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, notice, "setLevel:", long, MSG(long, screen->window, "level"));
    ONE(void, notice, "setCollectionBehavior:", unsigned long,
        MSG(unsigned long, screen->window, "collectionBehavior"));
    CGRect bounds = CGRectMake(0, 0, 104, 36);
    id panel = makeGlass(GET(notice, "contentView"), bounds, 18, true);
    centeredLabel(panel, bounds, "✓  Copied");
    MSG(void, notice, "orderFrontRegardless");
    void (*finished)(void) = editor.finished;
    tearDownCapture();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 450 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      MSG(void, notice, "close");
      MSG(void, notice, "release");
      copyNotice = NULL;
      finished();
    });
}
