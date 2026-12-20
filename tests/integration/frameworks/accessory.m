// Qt runs as a plugin so it won't promote its fixture to a regular app.
#import <AppKit/AppKit.h>
void accessory(void) {
    if (![NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory])
        abort();
}

void ignoreMouse(void) {
    for (NSWindow *window in NSApp.windows)
        window.ignoresMouseEvents = YES;
}
