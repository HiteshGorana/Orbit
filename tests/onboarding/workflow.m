#import <AppKit/AppKit.h>
#include "onboarding/onboarding.h"
#include <assert.h>
#include <unistd.h>

static NSView *page(void) {
    NSView *view = NSApp.modalWindow.contentView.subviews.lastObject;
    assert(NSEqualRects(view.frame, NSMakeRect(0, 0, 584, 304)));
    return view;
}

static void click(NSString *title) {
    for (NSView *view in page().subviews) {
        if ([view isKindOfClass:NSButton.class]) {
            NSButton *button = (NSButton *)view;
            if ([button.title isEqual:title]) {
                assert(button.enabled);
                [button performClick:nil];
                return;
            }
        }
    }
    NSLog(@"Missing button %@", title);
    abort();
}

static void checkTitle(NSString *title, CGFloat y, CGFloat expectedWidth) {
    for (NSView *view in page().subviews) {
        if (![view isKindOfClass:NSTextField.class])
            continue;
        NSTextField *field = (NSTextField *)view;
        if (![field.stringValue isEqual:title])
            continue;
        assert(NSMidX(field.frame) == 292 && NSMinY(field.frame) == y);
        assert(field.alignment == NSTextAlignmentCenter && field.font.pointSize >= 22);
        assert(field.fittingSize.width <= NSWidth(field.frame));
        NSBitmapImageRep *rep = [field bitmapImageRepForCachingDisplayInRect:field.bounds];
        [field cacheDisplayInRect:field.bounds toBitmapImageRep:rep];
        NSInteger left = rep.pixelsWide, right = -1;
        for (NSInteger x = 0; x < rep.pixelsWide; x++)
            for (NSInteger row = 0; row < rep.pixelsHigh; row++)
                if ([rep colorAtX:x y:row].alphaComponent > .5) {
                    left = MIN(left, x);
                    right = MAX(right, x);
                }
        CGFloat scale = rep.pixelsWide / NSWidth(field.bounds);
        // Compare ink bounds in points, tolerating OS font and backing scale differences.
        assert(fabs((right - left + 1) / scale - expectedWidth) <= 8);
        assert(fabs((right + left + 1) / scale / 2 - NSMidX(field.bounds)) <= 2);
        assert(right > left);
        return;
    }
    abort();
}

static Config config;
static void walkthrough(void) {
    checkTitle(@"Welcome to Orbit", 216, 180);
    click(@"Move to Applications");
    checkTitle(@"Choose your settings", 245, 211);
    click(@"Continue");
    checkTitle(@"Allow window management", 230, 273);
    click(@"Simulate Access");
    checkTitle(@"Switch workspaces", 260, 193);
    click(@"‹  Back");
    checkTitle(@"Choose your settings", 245, 211);
    click(@"Continue");
    checkTitle(@"Switch workspaces", 260, 193);
    click(@"Show Me");
    checkTitle(@"Move a window", 260, 152);
    click(@"‹  Back");
    checkTitle(@"Switch workspaces", 260, 193);
    click(@"Show Me");
    click(@"Show Me");
    checkTitle(@"Switch back", 260, 122);
    click(@"Show Me");
    checkTitle(@"You’re ready to go.", 265, 184);
    NSSwitch *save = nil;
    for (NSView *view in page().subviews)
        if ([view isKindOfClass:NSSwitch.class] && [view.accessibilityLabel isEqual:@"Save clipboard history"])
            save = (NSSwitch *)view;
    assert(save && save.state == NSControlStateValueOn);
    save.state = NSControlStateValueOff;
    [save sendAction:save.action to:save.target];
    click(@"‹  Back");
    checkTitle(@"Switch back", 260, 122);
    click(@"Skip");
    checkTitle(@"You’re ready to go.", 252, 184);
    click(@"Start Orbit");
}

int main(void) {
    @autoreleasepool {
        alarm(20);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        const char *path = "tests/fixtures/example.toml";
        assert(load(path, &config));
        SetupRequest request = {.mode = SetupPreview, .config = &config, .configPath = path, .validFile = true};
        for (int i = 0; i < 2; i++) {
            [NSRunLoop.currentRunLoop performInModes:@[ NSModalPanelRunLoopMode ]
                                               block:^{
                                                 if (i == 0)
                                                     walkthrough();
                                                 else {
                                                     click(@"Use Here");
                                                     [NSApp.modalWindow performClose:nil];
                                                 }
                                               }];
            SetupResult result = runOnboarding(request);
            assert(result.accepted == (i == 0) && !result.preferStarter);
            if (result.accepted)
                assert(!result.saveClipboard);
            assert(!onboardingHandlesKey(NULL) && !NSApp.modalWindow);
            assert(practiceBinding(&config, "move-node-to-workspace", "2"));
        }
    }
    return 0;
}
