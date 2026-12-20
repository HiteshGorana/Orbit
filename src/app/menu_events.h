#pragma once

static CFMachPortRef menuKeyTap;
static CFRunLoopSourceRef menuKeySource;

static CGEventRef menuKeyCallback(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *refcon) {
    (void)proxy;
    (void)refcon;
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        if (menuKeyTap)
            CGEventTapEnable(menuKeyTap, true);
        return event;
    }
    if (type != kCGEventKeyDown || CGEventGetIntegerValueField(event, kCGKeyboardEventAutorepeat))
        return event;
    int64_t keyCode = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode);
    CGEventFlags mods = CGEventGetFlags(event) & (kCGEventFlagMaskControl | kCGEventFlagMaskAlternate |
                                                  kCGEventFlagMaskCommand | kCGEventFlagMaskShift);
    for (size_t i = 0; i < sizeof builtinKeys / sizeof *builtinKeys; i++) {
        if (!*builtinKeys[i].ref)
            continue;
        const Binding *b = builtinKeys[i].binding;
        CGEventFlags want = ((b->mods & cmdKey) ? kCGEventFlagMaskCommand : 0) |
                            ((b->mods & shiftKey) ? kCGEventFlagMaskShift : 0) |
                            ((b->mods & optionKey) ? kCGEventFlagMaskAlternate : 0) |
                            ((b->mods & controlKey) ? kCGEventFlagMaskControl : 0);
        if (keyCode != (int64_t)b->key || mods != want)
            continue;
        lastMenuBuiltin = b;
        lastMenuBuiltinNs = clock_gettime_nsec_np(CLOCK_MONOTONIC);
        CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
          if (quitting || captureRunning())
              return;
          MSG(void, GET(item, "menu"), "cancelTrackingWithoutAnimation");
          runBuiltin(b);
        });
        CFRunLoopWakeUp(CFRunLoopGetMain());
        break;
    }
    return event;
}

static void stopMenuKeyTap(void) {
    if (menuKeySource) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), menuKeySource, kCFRunLoopCommonModes);
        CFRelease(menuKeySource);
        menuKeySource = NULL;
    }
    if (menuKeyTap) {
        CFMachPortInvalidate(menuKeyTap);
        CFRelease(menuKeyTap);
        menuKeyTap = NULL;
    }
}

static void menuWillOpen(id self, SEL action, id menu) {
    (void)action;
    if (menu == GET(item, "menu")) {
        // A replicated status item can forward a menu request without the original event.
        bool secondary = (MSG(unsigned long, CLS("NSEvent"), "pressedMouseButtons") & 2) != 0 ||
                         (MSG(unsigned long, CLS("NSEvent"), "modifierFlags") & (1UL << 18)) != 0;
        if (countdown[0] && secondary) {
            MSG(void, menu, "cancelTrackingWithoutAnimation");
            dispatch_async(dispatch_get_main_queue(), ^{
              if (!quitting && countdown[0])
                  openTimer(self, GET(item, "button"));
            });
            return;
        }
        dismissTimerPopover();
        if (!menuKeyTap) {
            menuKeyTap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionListenOnly,
                                          CGEventMaskBit(kCGEventKeyDown), menuKeyCallback, NULL);
            if (menuKeyTap) {
                menuKeySource = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, menuKeyTap, 0);
                CFRunLoopAddSource(CFRunLoopGetMain(), menuKeySource, kCFRunLoopCommonModes);
                CGEventTapEnable(menuKeyTap, true);
            }
        }
        return;
    }
    if (!GET(menu, "supermenu"))
        return;
    // AppKit chooses the opening side and creates the menu window after this callback.
    CFRunLoopPerformBlock(CFRunLoopGetMain(), (CFStringRef)NSEventTrackingRunLoopMode, ^{
      CGRect parent = rect(GET(menu, "supermenu"), "accessibilityFrame");
      CGRect child = rect(menu, "accessibilityFrame");
      if (CGRectIsEmpty(parent) || CGRectIsEmpty(child))
          return;
      id windows = GET(app, "windows");
      for (long i = 0; i < MSG(long, windows, "count"); i++) {
          id window = ONE(id, windows, "objectAtIndex:", long, i);
          if (!MSG(BOOL, window, "isVisible") || MSG(long, window, "level") != kCGPopUpMenuWindowLevel ||
              !CGRectEqualToRect(rect(window, "frame"), child))
              continue;
          id screen = GET(window, "screen");
          if (!screen)
              return;
          id root = GET(GET(menu, "supermenu"), "supermenu");
          CGRect ancestor = root ? rect(root, "accessibilityFrame") : CGRectZero;
          double x = submenuX(parent, child, rect(screen, "visibleFrame"), ancestor);
          if (x != child.origin.x)
              ONE(void, window, "setFrameOrigin:", CGPoint, CGPointMake(x, child.origin.y));
          return;
      }
    });
}
static void menuDidClose(id self, SEL action, id menu) {
    (void)self;
    (void)action;
    if (menu == GET(item, "menu")) {
        stopMenuKeyTap();
    }
}
