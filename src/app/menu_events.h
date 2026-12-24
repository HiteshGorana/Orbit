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
        uint64_t generation = windowGeneration;
        CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
          if (generation != windowGeneration || quitting || captureRunning())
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

static id selectionItem, taskSelectionItem, undoItem;
static unsigned menuGeneration;
static pid_t selectionPID;

static void saveSelectionAction(id self, SEL action, id sender) {
    (void)self;
    id text = GET(sender, "representedObject");
    if (text && !quitting && !sessionLocked && !captureRunning() &&
        selectionPID == MSG(pid_t, expansionApp(), "processIdentifier")) {
        if (action == sel_registerName("selectionTask:")) {
            if (tasks.edit)
                return;
            char *line = strdup(MSG(const char *, text, "UTF8String"));
            if (!line)
                return;
            for (char *c = line; *c; c++)
                if (*c == '\r' || *c == '\n')
                    *c = ' ';
            if (!tasks.visible)
                taskOpen(NULL, NULL, NULL);
            taskBegin(NULL, line);
            free(line);
        } else
            promptOpenNewWithContent("", MSG(const char *, text, "UTF8String"));
    }
}

static void refreshMenuContext(void) {
    unsigned generation = ++menuGeneration;
    ONE(void, selectionItem, "setRepresentedObject:", id, NULL);
    ONE(void, taskSelectionItem, "setRepresentedObject:", id, NULL);
    ONE(void, selectionItem, "setHidden:", BOOL, YES);
    ONE(void, taskSelectionItem, "setHidden:", BOOL, YES);
    ONE(void, undoItem, "setHidden:", BOOL, YES);
    pid_t pid = MSG(pid_t, expansionApp(), "processIdentifier");
    if (pid <= 0 || pid == getpid() || sessionLocked || IsSecureEventInputEnabled())
        return;
    ExpansionTarget undo = expansion.undo;
    bool checkUndo = expansion.original && undo.pid == pid;
    if (checkUndo) {
        CFRetain(undo.field);
        CFRetain(undo.expected);
    }
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      AXUIElementRef focus = pmFocusedElement(pid);
      CFTypeRef subrole = expansionAttr(focus, kAXSubroleAttribute);
      bool secure = subrole && CFEqual(subrole, CFSTR("AXSecureTextField"));
      if (subrole)
          CFRelease(subrole);
      char *text = secure ? NULL : pmSelectedText(focus);
      bool valid = checkUndo && focus && !secure && expansionMatches(&undo, focus);
      if (focus)
          CFRelease(focus);
      CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
        if (generation == menuGeneration && !quitting && !sessionLocked && !IsSecureEventInputEnabled() &&
            pid == MSG(pid_t, expansionApp(), "processIdentifier")) {
            if (text && text[strspn(text, " \t\r\n")] && strlen(text) <= PromptContentMax) {
                selectionPID = pid;
                ONE(void, selectionItem, "setRepresentedObject:", id, STR(text));
                ONE(void, taskSelectionItem, "setRepresentedObject:", id, STR(text));
                ONE(void, selectionItem, "setHidden:", BOOL, NO);
                ONE(void, taskSelectionItem, "setHidden:", BOOL, NO);
            }
            if (valid && expansion.original && expansion.undo.expected == undo.expected)
                ONE(void, undoItem, "setHidden:", BOOL, NO);
        }
        if (checkUndo) {
            CFRelease(undo.field);
            CFRelease(undo.expected);
        }
        free(text);
      });
      CFRunLoopWakeUp(CFRunLoopGetMain());
    });
}

static void menuWillOpen(id self, SEL action, id menu) {
    (void)action;
    if (menu == GET(item, "menu")) {
        // A replicated status item can forward a menu request without the original event.
        bool secondary = (MSG(unsigned long, CLS("NSEvent"), "pressedMouseButtons") & 2) != 0 ||
                         (MSG(unsigned long, CLS("NSEvent"), "modifierFlags") & (1UL << 18)) != 0;
        if (pomo.settings[TimerVisible] && secondary) {
            MSG(void, menu, "cancelTrackingWithoutAnimation");
            dispatch_async(dispatch_get_main_queue(), ^{
              if (!quitting && pomo.settings[TimerVisible])
                  openTimer(self, GET(item, "button"));
            });
            return;
        }
        dismissTimerPopover();
        refreshMenuContext();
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
        unsigned generation = ++menuGeneration;
        // AppKit dispatches the selected action after menuDidClose.
        dispatch_async(dispatch_get_main_queue(), ^{
          if (generation == menuGeneration) {
              ONE(void, selectionItem, "setRepresentedObject:", id, NULL);
              ONE(void, taskSelectionItem, "setRepresentedObject:", id, NULL);
          }
        });
    }
}
