#pragma once

// All of this state belongs to the manager main run loop. Only the event tap touches
// the streaming matcher. AX, templates and AppKit work run after event delivery.
typedef struct {
    AXUIElementRef field;
    CFRange range;
    CFStringRef expected;
    pid_t pid;
    CFIndex caret;
} ExpansionTarget;

static struct {
    TriggerIndex index;
    TriggerBuffer buffer;
    CFMachPortRef tap;
    AXObserverRef observer;
    AXUIElementRef field;
    pid_t pid;
    bool layout, started, secure, scoped;
    uint64_t generation;
    ExpansionTarget form, undo;
    CFStringRef original;
    pid_t axPids[64];
    unsigned axPidCount, axPidNext;
} expansion;

static void expansionClear(ExpansionTarget *target) {
    if (target->field)
        CFRelease(target->field);
    if (target->expected)
        CFRelease(target->expected);
    *target = (ExpansionTarget){0};
}

static void expansionForget(void) {
    expansionClear(&expansion.undo);
    if (expansion.original)
        CFRelease(expansion.original);
    expansion.original = NULL;
    expansion.axPidCount = expansion.axPidNext = 0;
}

static void expansionReset(void) {
    expansion.generation++;
    expansion.buffer = (TriggerBuffer){0};
}

static id expansionApp(void) { return GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication"); }

static CFTypeRef expansionAttr(AXUIElementRef field, CFStringRef key) {
    CFTypeRef result = NULL;
    if (field)
        AXUIElementCopyAttributeValue(field, key, &result);
    return result;
}

static bool expansionValidateField(AXUIElementRef field) {
    if (!field)
        return false;
    AXUIElementSetMessagingTimeout(field, 0.08);
    CFTypeRef role = expansionAttr(field, kAXRoleAttribute);
    CFTypeRef sub = expansionAttr(field, kAXSubroleAttribute);
    Boolean editable = false;
    bool isSecure = sub && CFEqual(sub, CFSTR("AXSecureTextField"));
    if (isSecure)
        expansion.secure = true;
    bool allowed =
        role && (CFEqual(role, kAXTextAreaRole) || CFEqual(role, kAXTextFieldRole) || CFEqual(role, kAXComboBoxRole)) &&
        !isSecure && AXUIElementIsAttributeSettable(field, kAXSelectedTextAttribute, &editable) == kAXErrorSuccess &&
        editable;
    if (role)
        CFRelease(role);
    if (sub)
        CFRelease(sub);
    if (allowed)
        expansion.secure = false;
    return allowed;
}

static AXUIElementRef expansionFocus(pid_t pid) {
    if (pid <= 0 || pid == getpid() || sessionLocked || quitting || IsSecureEventInputEnabled() ||
        MSG(pid_t, expansionApp(), "processIdentifier") != pid || !AXIsProcessTrusted())
        return NULL;
    AXUIElementRef application = AXUIElementCreateApplication(pid);
    if (!application)
        return NULL;
    AXUIElementSetMessagingTimeout(application, 0.08);
    AXUIElementRef field = (AXUIElementRef)expansionAttr(application, kAXFocusedUIElementAttribute);
    CFRelease(application);
    if (!field)
        return NULL;
    if (!expansionValidateField(field)) {
        CFRelease(field);
        return NULL;
    }
    return field;
}

static void expansionRefreshFocus(void) {
    expansion.secure = false;
    AXUIElementRef field = expansionFocus(expansion.pid);
    if (!field || !expansion.field || !CFEqual(field, expansion.field))
        expansionReset();
    if (expansion.field)
        CFRelease(expansion.field);
    expansion.field = field;
}

static void expansionFocusChanged(AXObserverRef observer, AXUIElementRef element, CFStringRef name, void *context) {
    (void)name;
    (void)context;
    if (observer != expansion.observer)
        return;
    if (element && expansion.field && CFEqual(element, expansion.field))
        return;
    if (!element) {
        expansionRefreshFocus();
        return;
    }
    expansion.secure = false;
    expansionReset();
    if (expansion.field)
        CFRelease(expansion.field);
    expansion.field = (!sessionLocked && !quitting && !IsSecureEventInputEnabled() && expansionValidateField(element))
                          ? (AXUIElementRef)CFRetain(element)
                          : NULL;
}

static void expansionDetach(void) {
    expansionReset();
    if (expansion.observer) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(expansion.observer),
                              kCFRunLoopCommonModes);
        CFRelease(expansion.observer);
        expansion.observer = NULL;
    }
    if (expansion.field)
        CFRelease(expansion.field);
    expansion.field = NULL;
    expansion.secure = false;
    expansion.pid = 0;
}

static bool expansionIsChromiumBrowser(id app) {
    const char *bid = app ? MSG(const char *, GET(app, "bundleIdentifier"), "UTF8String") : NULL;
    if (!bid)
        return false;
    static const char *const prefixes[] = {
        "com.google.Chrome",          "org.chromium.Chromium",   "com.brave.Browser",
        "company.thebrowser.Browser", "company.thebrowser.dia",  "com.microsoft.edgemac",
        "com.vivaldi.Vivaldi",        "com.operasoftware.Opera", "ai.perplexity.comet",
    };
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++)
        if (strncmp(bid, prefixes[i], strlen(prefixes[i])) == 0)
            return true;
    return false;
}

static void expansionEnableManualAX(pid_t pid, id front) {
    if (pid <= 0 || pid == getpid())
        return;
    for (unsigned i = 0; i < expansion.axPidCount; i++)
        if (expansion.axPids[i] == pid)
            return;
    unsigned slot = expansion.axPidCount < 64 ? expansion.axPidCount++ : expansion.axPidNext++ % 64;
    expansion.axPids[slot] = pid;
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    if (!app)
        return;
    AXUIElementSetMessagingTimeout(app, 0.05);
    // Electron honors AXManualAccessibility; Chromium ignores it (-25205) and uses AXEnhancedUserInterface.
    AXError err = AXUIElementSetAttributeValue(app, CFSTR("AXManualAccessibility"), kCFBooleanTrue);
    if (err == kAXErrorAttributeUnsupported && expansionIsChromiumBrowser(front))
        AXUIElementSetAttributeValue(app, CFSTR("AXEnhancedUserInterface"), kCFBooleanTrue);
    CFRelease(app);
}

// Reuse index capacity on activation only when aliases need app-specific disambiguation.
static bool expansionCompile(const char *bundle, bool scoped) {
    expansion.index.count = 0;
    memset(expansion.index.starts, 0, sizeof expansion.index.starts);
    for (int i = 0; i < pm.store.count; i++) {
        const TriggerRule *rule = &pm.store.items[i].trigger;
        if (!(rule->flags & TriggerOff) && (!scoped || triggerAllows(rule, bundle)) &&
            !triggerAdd(&expansion.index, rule, i))
            return false;
    }
    return triggerCompile(&expansion.index);
}

static void expansionActivate(void) {
    expansionDetach();
    if (!expansion.tap || sessionLocked || quitting)
        return;
    id front = expansionApp();
    pid_t pid = MSG(pid_t, front, "processIdentifier");
    if (pid <= 0 || pid == getpid())
        return;
    if (expansion.scoped && !expansionCompile(MSG(const char *, GET(front, "bundleIdentifier"), "UTF8String"), true))
        expansion.index.count = 0;
    expansion.pid = pid;
    expansionEnableManualAX(pid, front);
    expansionRefreshFocus();
    if (AXObserverCreate(pid, expansionFocusChanged, &expansion.observer) != kAXErrorSuccess)
        return;
    AXUIElementRef application = AXUIElementCreateApplication(pid);
    if (!application)
        return;
    AXUIElementSetMessagingTimeout(application, 0.08);
    AXError err =
        AXObserverAddNotification(expansion.observer, application, kAXFocusedUIElementChangedNotification, NULL);
    CFRelease(application);
    if (err != kAXErrorSuccess) {
        CFRelease(expansion.observer);
        expansion.observer = NULL;
        return;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(expansion.observer), kCFRunLoopCommonModes);
}

static bool expansionRange(AXUIElementRef field, CFRange *range) {
    CFTypeRef value = expansionAttr(field, kAXSelectedTextRangeAttribute);
    bool ok = value && CFGetTypeID(value) == AXValueGetTypeID() &&
              AXValueGetValue((AXValueRef)value, kAXValueCFRangeType, range);
    if (value)
        CFRelease(value);
    return ok && range->location >= 0 && range->length >= 0;
}

static bool expansionSelect(AXUIElementRef field, CFRange range) {
    AXValueRef value = AXValueCreate(kAXValueCFRangeType, &range);
    if (!value)
        return false;
    bool ok = AXUIElementSetAttributeValue(field, kAXSelectedTextRangeAttribute, value) == kAXErrorSuccess;
    CFRelease(value);
    return ok;
}

static CFStringRef expansionRead(AXUIElementRef field, CFRange range) {
    AXValueRef value = AXValueCreate(kAXValueCFRangeType, &range);
    if (!value)
        return NULL;
    CFTypeRef result = NULL;
    AXUIElementCopyParameterizedAttributeValue(field, kAXStringForRangeParameterizedAttribute, value, &result);
    CFRelease(value);
    if (result && CFGetTypeID(result) != CFStringGetTypeID()) {
        CFRelease(result);
        return NULL;
    }
    return result;
}

static bool expansionMatches(const ExpansionTarget *t, AXUIElementRef focus) {
    CFRange current;
    bool ok =
        CFEqual(focus, t->field) && expansionRange(focus, &current) && !current.length && current.location == t->caret;
    if (!ok)
        return false;
    CFStringRef text = expansionRead(t->field, t->range);
    ok = text && CFEqual(text, t->expected);
    if (text)
        CFRelease(text);
    return ok;
}

static bool expansionVerify(const ExpansionTarget *t) {
    AXUIElementRef focus = expansionFocus(t->pid);
    if (!focus)
        return false;
    bool ok = expansionMatches(t, focus);
    CFRelease(focus);
    return ok;
}

static bool expansionSelected(const ExpansionTarget *t) {
    CFRange range;
    if (!expansionRange(t->field, &range) || range.location != t->range.location || range.length != t->range.length)
        return false;
    CFTypeRef selected = expansionAttr(t->field, kAXSelectedTextAttribute);
    bool ok = selected && CFEqual(selected, t->expected);
    if (selected)
        CFRelease(selected);
    return ok;
}

// Post literal UTF-16, including newlines, to the verified process. Never post Return or Delete.
static bool expansionPost(pid_t pid, CFStringRef text) {
    CFIndex length = CFStringGetLength(text);
    if (!length || length > PromptContentMax)
        return false;
    UniChar *chars = malloc((size_t)length * sizeof *chars);
    if (!chars)
        return false;
    CFStringGetCharacters(text, CFRangeMake(0, length), chars);
    CGEventRef down = CGEventCreateKeyboardEvent(NULL, 0, true), up = CGEventCreateKeyboardEvent(NULL, 0, false);
    bool ok = down && up;
    if (ok) {
        CGEventSetFlags(down, 0);
        CGEventSetFlags(up, 0);
        CGEventKeyboardSetUnicodeString(down, length, chars);
        CGEventKeyboardSetUnicodeString(up, length, chars);
        CGEventPostToPid(pid, down);
        CGEventPostToPid(pid, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
    free(chars);
    return ok;
}

static void expansionExpandGlow(AXUIElementRef field, CFRange range);

static void expansionFinish(const ExpansionTarget *before, CFStringRef text, CFIndex cursor, bool undo) {
    CFIndex length = CFStringGetLength(text);
    ExpansionTarget after = {.field = before->field,
                             .pid = before->pid,
                             .expected = text,
                             .range = CFRangeMake(before->range.location, length),
                             .caret = before->range.location + length};
    if (!expansionVerify(&after))
        return;
    if (cursor != length && expansionSelect(after.field, CFRangeMake(after.range.location + cursor, 0)))
        after.caret = after.range.location + cursor;
    expansionForget();
    if (!undo) {
        expansionExpandGlow(after.field, after.range);
        expansion.original = CFRetain(before->expected);
        CFRetain(after.field);
        CFRetain(after.expected);
        expansion.undo = after;
    }
}

static id expGlowPanel, expGlowContainer, expGlowGrad, expGlowMask, expGlowPillBg, expGlowLabel;
static uint64_t expGlowGen;

static bool expansionAXRangeRect(AXUIElementRef field, CFRange range, CGRect *out) {
    AXValueRef value = AXValueCreate(kAXValueCFRangeType, &range);
    if (!value)
        return false;
    CFTypeRef result = NULL;
    AXError err =
        AXUIElementCopyParameterizedAttributeValue(field, kAXBoundsForRangeParameterizedAttribute, value, &result);
    CFRelease(value);
    CGRect r = CGRectZero;
    bool ok = err == kAXErrorSuccess && result && CFGetTypeID(result) == AXValueGetTypeID() &&
              AXValueGetValue((AXValueRef)result, kAXValueCGRectType, &r);
    if (result)
        CFRelease(result);
    if (!ok || CGRectIsEmpty(r) || r.size.width < 1 || r.size.width > 1200 || r.size.height < 6 || r.size.height > 320)
        return false;
    *out = r;
    return true;
}

static bool expansionAXElementRect(AXUIElementRef el, CGRect *out) {
    CFTypeRef posVal = expansionAttr(el, kAXPositionAttribute);
    CFTypeRef sizeVal = expansionAttr(el, kAXSizeAttribute);
    CGPoint pt = CGPointZero;
    CGSize sz = CGSizeZero;
    bool ok = posVal && sizeVal && CFGetTypeID(posVal) == AXValueGetTypeID() &&
              CFGetTypeID(sizeVal) == AXValueGetTypeID() &&
              AXValueGetValue((AXValueRef)posVal, kAXValueCGPointType, &pt) &&
              AXValueGetValue((AXValueRef)sizeVal, kAXValueCGSizeType, &sz) && sz.width >= 8 && sz.height >= 10;
    if (posVal)
        CFRelease(posVal);
    if (sizeVal)
        CFRelease(sizeVal);
    if (!ok)
        return false;
    *out = CGRectMake(pt.x, pt.y, sz.width, sz.height);
    return true;
}

static bool expansionGlowRect(AXUIElementRef field, CFRange range, CGRect *outFrame, CGRect *outPill) {
    if (!field || !uiMotionEnabled())
        return false;
    CGRect axRect = CGRectZero;
    // Tier 1: exact range bounds. Tier 2 (browsers/Electron): 1-char / caret / focused input box.
    bool ok = expansionAXRangeRect(field, range, &axRect);
    if (!ok && range.length > 0)
        ok = expansionAXRangeRect(field, CFRangeMake(range.location, 1), &axRect);
    if (!ok)
        ok = expansionAXRangeRect(field, CFRangeMake(range.location + range.length, 0), &axRect);
    if (!ok) {
        CGRect box = CGRectZero;
        if (expansionAXElementRect(field, &box) && box.size.width <= 1600 && box.size.height <= 320) {
            axRect = box;
            ok = true;
        }
    }
    if (!ok)
        return false;
    if (axRect.size.width < 12)
        axRect.size.width = 12;
    double mainH = CGDisplayBounds(CGMainDisplayID()).size.height;
    CGRect word = CGRectMake(axRect.origin.x, mainH - axRect.origin.y - axRect.size.height, axRect.size.width,
                             axRect.size.height);
    *outFrame = CGRectInset(word, -12.0, -10.0);
    *outPill = CGRectMake(6.0, 6.0, outFrame->size.width - 12.0, outFrame->size.height - 12.0);
    return true;
}

static void expansionEnsureGlowPanel(CGRect frame) {
    if (expGlowPanel)
        return;
    expGlowPanel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, expGlowPanel, "setOpaque:", BOOL, NO);
    ONE(void, expGlowPanel, "setHasShadow:", BOOL, NO);
    ONE(void, expGlowPanel, "setIgnoresMouseEvents:", BOOL, YES);
    ONE(void, expGlowPanel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, expGlowPanel, "setAnimationBehavior:", long, 2);
    ONE(void, expGlowPanel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, expGlowPanel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, expGlowPanel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    id content = GET(expGlowPanel, "contentView");
    ONE(void, content, "setWantsLayer:", BOOL, YES);

    expGlowPillBg = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectZero);
    ONE(void, expGlowPillBg, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(expGlowPillBg, "layer"), "setCornerRadius:", double, 8.0);
    ONE(void, GET(expGlowPillBg, "layer"), "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, clipRgba(0.08, 0.08, 0.11, 0.88), "CGColor"));
    ONE(void, expGlowPillBg, "setHidden:", BOOL, YES);
    ONE(void, content, "addSubview:", id, expGlowPillBg);

    expGlowLabel = panelLabel(expGlowPillBg, STR(""), CGRectZero, GET(CLS("NSColor"), "whiteColor"), 12.0);
    ONE(void, expGlowLabel, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)(
            (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 12.0, 0.25));
    ONE(void, expGlowLabel, "setAlignment:", long, 1);

    expGlowContainer = GET(CLS("CALayer"), "layer");
    MSG(id, expGlowContainer, "retain");
    ONE(void, GET(content, "layer"), "addSublayer:", id, expGlowContainer);

    expGlowGrad = GET(CLS("CAGradientLayer"), "layer");
    MSG(id, expGlowGrad, "retain");
    ONE(void, expGlowGrad, "setType:", id, STR("conic"));
    ONE(void, expGlowGrad, "setStartPoint:", CGPoint, CGPointMake(0.5, 0.5));
    ONE(void, expGlowGrad, "setEndPoint:", CGPoint, CGPointMake(0.5, 0.0));
    id c0 = (id)MSG(CGColorRef, clipRgba(0.24, 0.65, 1.00, 1.0), "CGColor");
    id c1 = (id)MSG(CGColorRef, clipRgba(0.56, 0.36, 1.00, 1.0), "CGColor");
    id c2 = (id)MSG(CGColorRef, clipRgba(1.00, 0.37, 0.72, 1.0), "CGColor");
    id c3 = (id)MSG(CGColorRef, clipRgba(0.24, 0.65, 1.00, 1.0), "CGColor");
    id colors[] = {c0, c1, c2, c3};
    id arr = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), colors, 4);
    ONE(void, expGlowGrad, "setColors:", id, arr);
    ONE(void, expGlowContainer, "addSublayer:", id, expGlowGrad);

    expGlowMask = GET(CLS("CAShapeLayer"), "layer");
    MSG(id, expGlowMask, "retain");
    ONE(void, expGlowMask, "setFillColor:", CGColorRef, NULL);
    ONE(void, expGlowMask, "setStrokeColor:", CGColorRef,
        MSG(CGColorRef, GET(CLS("NSColor"), "whiteColor"), "CGColor"));
    ONE(void, expGlowMask, "setLineWidth:", double, 2.8);
    ONE(void, expGlowContainer, "setMask:", id, expGlowMask);
    ONE(void, expGlowContainer, "setShadowColor:", CGColorRef,
        MSG(CGColorRef, clipRgba(0.49, 0.42, 1.00, 1.0), "CGColor"));
    ONE(void, expGlowContainer, "setShadowOpacity:", float, 0.90f);
    ONE(void, expGlowContainer, "setShadowRadius:", double, 7.0);
    ONE(void, expGlowContainer, "setShadowOffset:", CGSize, CGSizeZero);
}

static void expansionScheduleGlowHide(int64_t ms);

static void expansionRunGlowAnim(CGRect frame, CGRect pillRect, double duration, int64_t hideMs) {
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(expGlowPanel, sel_registerName("setFrame:display:"), frame, YES);
    CGRect bounds = CGRectMake(0, 0, frame.size.width, frame.size.height);
    ONE(void, expGlowContainer, "setFrame:", CGRect, bounds);
    double side = hypot(bounds.size.width, bounds.size.height);
    ONE(void, expGlowGrad, "setBounds:", CGRect, CGRectMake(0, 0, side, side));
    ONE(void, expGlowGrad, "setPosition:", CGPoint, CGPointMake(bounds.size.width * 0.5, bounds.size.height * 0.5));
    CGPathRef path = CGPathCreateWithRoundedRect(pillRect, 7.0, 7.0, NULL);
    ONE(void, expGlowMask, "setPath:", CGPathRef, path);
    CGPathRelease(path);

    MSG(void, expGlowContainer, "removeAllAnimations");
    MSG(void, expGlowGrad, "removeAllAnimations");

    id spin = ONE(id, CLS("CABasicAnimation"), "animationWithKeyPath:", id, STR("transform.rotation.z"));
    ONE(void, spin, "setFromValue:", id, ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0));
    ONE(void, spin, "setToValue:", id, ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 3.0 * M_PI));
    ONE(void, spin, "setDuration:", double, duration);
    ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowGrad, sel_registerName("addAnimation:forKey:"), spin, STR("spin"));

    id fade = ONE(id, CLS("CAKeyframeAnimation"), "animationWithKeyPath:", id, STR("opacity"));
    id fvals[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0)};
    id ftimes[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0),
                   ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.10),
                   ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.65),
                   ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0)};
    ONE(void, fade, "setValues:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), fvals, 4));
    ONE(void, fade, "setKeyTimes:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), ftimes, 4));
    ONE(void, fade, "setDuration:", double, duration);
    ONE(void, fade, "setRemovedOnCompletion:", BOOL, NO);
    ONE(void, fade, "setFillMode:", id, STR("forwards"));
    ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowContainer, sel_registerName("addAnimation:forKey:"), fade,
                                              STR("fade"));

    id pop = ONE(id, CLS("CAKeyframeAnimation"), "animationWithKeyPath:", id, STR("transform.scale"));
    id pvals[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.92),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.04),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0)};
    ONE(void, pop, "setValues:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), pvals, 3));
    ONE(void, pop, "setDuration:", double, 0.30);
    ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowContainer, sel_registerName("addAnimation:forKey:"), pop,
                                              STR("pop"));

    MSG(void, expGlowPanel, "orderFrontRegardless");
    expansionScheduleGlowHide(hideMs);
}

static void expansionScheduleGlowHide(int64_t ms) {
    uint64_t token = ++expGlowGen;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, ms * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (token == expGlowGen && expGlowPanel) {
          ONE(void, expGlowPanel, "orderOut:", id, NULL);
          MSG(void, expGlowContainer, "removeAllAnimations");
          MSG(void, expGlowGrad, "removeAllAnimations");
          if (expGlowPillBg)
              ONE(void, expGlowPillBg, "setHidden:", BOOL, YES);
      }
    });
}

static void expansionShowGlow(AXUIElementRef field, CFRange range) {
    CGRect frame, pillRect;
    if (!expansionGlowRect(field, range, &frame, &pillRect))
        return;
    expansionEnsureGlowPanel(frame);
    ONE(void, expGlowPillBg, "setHidden:", BOOL, YES);
    expansionRunGlowAnim(frame, pillRect, 0.85, 900);
}

// Tier 3 (Herdr / terminals / canvas apps with no AX text bounds): glowing Siri pill badge on focused window.
static void expansionShowGlowPill(pid_t pid, const char *label) {
    if (!uiMotionEnabled() || !label || !label[0])
        return;
    CGRect anchor = CGRectZero;
    double mainH = CGDisplayBounds(CGMainDisplayID()).size.height;
    bool found = false;
    if (pid > 0) {
        AXUIElementRef app = AXUIElementCreateApplication(pid);
        if (app) {
            AXUIElementSetMessagingTimeout(app, 0.05);
            AXUIElementRef win = (AXUIElementRef)expansionAttr(app, kAXFocusedWindowAttribute);
            if (win) {
                CGRect axWin = CGRectZero;
                if (expansionAXElementRect(win, &axWin)) {
                    anchor = CGRectMake(axWin.origin.x, mainH - axWin.origin.y - axWin.size.height, axWin.size.width,
                                        axWin.size.height);
                    found = true;
                }
                CFRelease(win);
            }
            CFRelease(app);
        }
    }
    if (!found) {
        id screen = GET(CLS("NSScreen"), "mainScreen");
        anchor = screen ? rect(screen, "visibleFrame") : CGDisplayBounds(CGMainDisplayID());
    }
    id text = STR(label);
    id mono = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 12.0, 0.25);
    id keys[] = {NSFontAttributeName};
    id vals[] = {mono};
    id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 1);
    CGSize tsz = ONE(CGSize, text, "sizeWithAttributes:", id, attrs);
    double pillW = fmax(56.0, fmin(220.0, ceil(tsz.width) + 26.0));
    double pillH = 28.0;
    double w = pillW + 12.0, h = pillH + 12.0;
    CGRect frame = CGRectMake(round(CGRectGetMidX(anchor) - w * 0.5), round(anchor.origin.y + 26.0), w, h);
    CGRect pillRect = CGRectMake(6.0, 6.0, pillW, pillH);

    expansionEnsureGlowPanel(frame);
    ONE(void, expGlowPillBg, "setFrame:", CGRect, pillRect);
    ONE(void, expGlowPillBg, "setHidden:", BOOL, NO);
    ONE(void, expGlowLabel, "setStringValue:", id, text);
    ONE(void, expGlowLabel, "setFrame:", CGRect,
        CGRectMake(8.0, round((pillH - ceil(tsz.height)) * 0.5), pillW - 16.0, ceil(tsz.height)));
    expansionRunGlowAnim(frame, pillRect, 0.72, 760);
}

static void expansionExpandGlow(AXUIElementRef field, CFRange range) {
    CGRect frame, pillRect;
    if (!expGlowPanel || !expansionGlowRect(field, range, &frame, &pillRect))
        return;
    CGRect bounds = CGRectMake(0, 0, frame.size.width, frame.size.height);
    double side = hypot(bounds.size.width, bounds.size.height);
    CGPathRef nextPath = CGPathCreateWithRoundedRect(pillRect, 7.0, 7.0, NULL);
    id oldPath = GET(expGlowMask, "path");

    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(expGlowPanel, sel_registerName("setFrame:display:"), frame, YES);
    ONE(void, expGlowContainer, "setFrame:", CGRect, bounds);
    ONE(void, expGlowGrad, "setBounds:", CGRect, CGRectMake(0, 0, side, side));
    ONE(void, expGlowGrad, "setPosition:", CGPoint, CGPointMake(bounds.size.width * 0.5, bounds.size.height * 0.5));
    if (oldPath) {
        id morph = ONE(id, CLS("CABasicAnimation"), "animationWithKeyPath:", id, STR("path"));
        ONE(void, morph, "setFromValue:", id, oldPath);
        ONE(void, morph, "setToValue:", id, (id)nextPath);
        ONE(void, morph, "setDuration:", double, 0.24);
        ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowMask, sel_registerName("addAnimation:forKey:"), morph,
                                                  STR("morph"));
    }
    ONE(void, expGlowMask, "setPath:", CGPathRef, nextPath);
    CGPathRelease(nextPath);

    id pulse = ONE(id, CLS("CAKeyframeAnimation"), "animationWithKeyPath:", id, STR("transform.scale"));
    id pvals[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.96),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.03),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0)};
    ONE(void, pulse, "setValues:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), pvals, 3));
    ONE(void, pulse, "setDuration:", double, 0.28);
    ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowContainer, sel_registerName("addAnimation:forKey:"), pulse,
                                              STR("pop"));

    id fade = ONE(id, CLS("CAKeyframeAnimation"), "animationWithKeyPath:", id, STR("opacity"));
    id fvals[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0),
                  ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0)};
    id ftimes[] = {ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.0),
                   ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0.55),
                   ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 1.0)};
    ONE(void, fade, "setValues:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), fvals, 3));
    ONE(void, fade, "setKeyTimes:", id,
        ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), ftimes, 3));
    ONE(void, fade, "setDuration:", double, 0.62);
    ONE(void, fade, "setRemovedOnCompletion:", BOOL, NO);
    ONE(void, fade, "setFillMode:", id, STR("forwards"));
    ((void (*)(id, SEL, id, id))objc_msgSend)(expGlowContainer, sel_registerName("addAnimation:forKey:"), fade,
                                              STR("fade"));
    MSG(void, expGlowPanel, "orderFrontRegardless");
    expansionScheduleGlowHide(660);
}

static void expansionReplace(const ExpansionTarget *t, CFStringRef text, CFIndex cursor, bool undo) {
    if (!text || !CFStringGetLength(text) || CFStringGetLength(text) > PromptContentMax || !expansionVerify(t) ||
        !expansionSelect(t->field, t->range))
        return;
    // Chromium acknowledges AX selection before the renderer updates. Recheck the
    // exact selection after a single deferred turn, and verify delivery before undo.
    ExpansionTarget target = *t;
    CFRetain(target.field);
    CFRetain(target.expected);
    CFRetain(text);
    uint64_t generation = expansion.generation;
    bool ready = expansionSelected(t);
    bool glow = !undo && uiMotionEnabled();
    if (glow)
        expansionShowGlow(target.field, target.range);
    int64_t waitMs = glow ? 180 : (ready ? 0 : 14);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, waitMs * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      AXUIElementRef focus = expansionFocus(target.pid);
      bool same = focus && CFEqual(focus, target.field) && expansionSelected(&target);
      if (focus)
          CFRelease(focus);
      bool sent = same && generation == expansion.generation && expansionPost(target.pid, text);
      if (!sent && same)
          expansionSelect(target.field, CFRangeMake(target.caret, 0));
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (sent ? (ready ? 12 : 60) : 0) * NSEC_PER_MSEC),
                     dispatch_get_main_queue(), ^{
                       ExpansionTarget owned = target;
                       if (sent && generation == expansion.generation)
                           expansionFinish(&owned, text, cursor, undo);
                       expansionClear(&owned);
                       CFRelease(text);
                     });
    });
}

static void expansionUndo(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (expansion.original)
        expansionReplace(&expansion.undo, expansion.original, CFStringGetLength(expansion.original), true);
}

static CFIndex expansionCursor(const char *text, size_t cursor) {
    if (cursor == SIZE_MAX)
        return CFStringGetLength((CFStringRef)STR(text));
    CFStringRef prefix = CFStringCreateWithBytes(NULL, (const UInt8 *)text, cursor, kCFStringEncodingUTF8, false);
    CFIndex offset = prefix ? CFStringGetLength(prefix) : 0;
    if (prefix)
        CFRelease(prefix);
    return offset;
}

static void expansionInsert(ExpansionTarget *target, const char *resolved, size_t cursor) {
    CFStringRef text = (CFStringRef)STR(resolved);
    CFIndex pos = expansionCursor(resolved, cursor);
    expansionReplace(target, text, pos, false);
}

static void expansionPostKey(pid_t pid, CGKeyCode code, CGEventFlags flags) {
    CGEventRef down = CGEventCreateKeyboardEvent(NULL, code, true);
    CGEventRef up = CGEventCreateKeyboardEvent(NULL, code, false);
    if (down && up) {
        CGEventSetFlags(down, flags);
        CGEventSetFlags(up, flags);
        CGEventPostToPid(pid, down);
        CGEventPostToPid(pid, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
}

static void expansionPostChunk(pid_t pid, const UniChar *chars, CFIndex length) {
    CGEventRef down = CGEventCreateKeyboardEvent(NULL, 0, true), up = CGEventCreateKeyboardEvent(NULL, 0, false);
    if (down && up) {
        CGEventSetFlags(down, 0);
        CGEventSetFlags(up, 0);
        CGEventKeyboardSetUnicodeString(down, length, chars);
        CGEventKeyboardSetUnicodeString(up, length, chars);
        CGEventPostToPid(pid, down);
        CGEventPostToPid(pid, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
}

// Espanso-style synthetic fallback for apps without editable AX text attributes (e.g. Herdr, terminals).
static void expansionPostFallback(pid_t pid, CFStringRef text, size_t backspaces, CFIndex cursor, uint64_t generation) {
    if (pid <= 0 || pid == getpid() || !text)
        return;
    CFIndex length = CFStringGetLength(text);
    if (!length || length > PromptContentMax)
        return;
    for (size_t i = 0; i < backspaces; i++)
        expansionPostKey(pid, kVK_Delete, 0);
    CFRetain(text);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (backspaces ? 14 : 0) * NSEC_PER_MSEC), dispatch_get_main_queue(),
                   ^{
                     if (generation == expansion.generation && !sessionLocked && !quitting &&
                         !IsSecureEventInputEnabled() && MSG(pid_t, expansionApp(), "processIdentifier") == pid) {
                         UniChar *chars = malloc((size_t)length * sizeof *chars);
                         if (chars) {
                             CFStringGetCharacters(text, CFRangeMake(0, length), chars);
                             CFIndex i = 0;
                             while (i < length) {
                                 if (chars[i] == '\r' || chars[i] == '\n') {
                                     if (chars[i] == '\r' && i + 1 < length && chars[i + 1] == '\n')
                                         i++;
                                     expansionPostKey(pid, kVK_Return, kCGEventFlagMaskShift);
                                     i++;
                                     continue;
                                 }
                                 CFIndex end = i;
                                 while (end < length && end - i < 16 && chars[end] != '\r' && chars[end] != '\n') {
                                     if (end + 1 < length && CFStringIsSurrogateHighCharacter(chars[end]) &&
                                         CFStringIsSurrogateLowCharacter(chars[end + 1])) {
                                         if (end + 2 - i > 16)
                                             break;
                                         end += 2;
                                     } else
                                         end++;
                                 }
                                 if (end > i)
                                     expansionPostChunk(pid, chars + i, end - i);
                                 i = end;
                             }
                             free(chars);
                         }
                         if (cursor >= 0 && cursor < length)
                             for (CFIndex k = 0; k < length - cursor; k++)
                                 expansionPostKey(pid, kVK_LeftArrow, 0);
                     }
                     CFRelease(text);
                   });
}

static size_t expansionUtf8Count(const char *s) {
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if ((*p & 0xC0) != 0x80)
            n++;
    return n;
}

static void expansionManual(const char *resolved, size_t cursor) {
    pid_t pid = MSG(pid_t, pm.prevApp, "processIdentifier");
    CFStringRef text = CFRetain((CFStringRef)STR(resolved));
    CFIndex position = expansionCursor(resolved, cursor);
    pmClosePanel(true);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 70 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      expansion.secure = false;
      AXUIElementRef field = expansionFocus(pid);
      CFRange range;
      if (field && expansionRange(field, &range) && expansionPost(pid, text)) {
          uint64_t generation = expansion.generation;
          dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            ExpansionTarget manual = {.pid = pid, .field = field, .range = range};
            if (generation == expansion.generation)
                expansionFinish(&manual, text, position, true);
            CFRelease(field);
            CFRelease(text);
          });
      } else {
          if (!field && !expansion.secure && pid > 0 && pid != getpid())
              expansionPostFallback(pid, text, 0, position, expansion.generation);
          if (field)
              CFRelease(field);
          CFRelease(text);
      }
    });
}

static void expansionSubmit(const char *resolved, size_t cursor) {
    ExpansionTarget target = expansion.form;
    expansion.form = (ExpansionTarget){0};
    pmClosePanel(true);
    char *copy = strdup(resolved);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 70 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      ExpansionTarget owned = target;
      if (copy) {
          if (owned.field)
              expansionInsert(&owned, copy, cursor);
          else if (owned.expected && !expansion.secure && owned.pid > 0 &&
                   MSG(pid_t, expansionApp(), "processIdentifier") == owned.pid) {
              char expected[256] = "";
              if (CFStringGetCString(owned.expected, expected, sizeof expected, kCFStringEncodingUTF8)) {
                  expansionShowGlowPill(owned.pid, expected);
                  expansionPostFallback(owned.pid, (CFStringRef)STR(copy), expansionUtf8Count(expected),
                                        expansionCursor(copy, cursor), expansion.generation);
              }
          }
      }
      free(copy);
      expansionClear(&owned);
    });
}

static bool expansionBoundaryChar(UniChar c) {
    return c != '_' && !CFStringIsSurrogateLowCharacter(c) &&
           !CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric), c);
}
static bool expansionWordBoundary(AXUIElementRef field, CFIndex pos) {
    if (!pos)
        return true;
    CFStringRef left = expansionRead(field, CFRangeMake(pos - 1, 1));
    if (!left)
        return false;
    UniChar c = CFStringGetLength(left) ? CFStringGetCharacterAtIndex(left, 0) : '_';
    CFRelease(left);
    return expansionBoundaryChar(c);
}

static bool expansionTextUnavailable(AXUIElementRef field, CFRange range) {
    CFStringRef text = expansionRead(field, range);
    if (!text)
        return true;
    CFIndex len = CFStringGetLength(text);
    bool empty = len == 0 || (len == 1 && CFStringGetCharacterAtIndex(text, 0) == '\n');
    CFRelease(text);
    return empty;
}

static void expansionMatchFallback(int index, pid_t frontPid, AXUIElementRef field, const PromptItem *it,
                                   TriggerBuffer match, char prevChar, id front, uint64_t generation) {
    if (it->trigger.flags & TriggerWord) {
        unsigned char p = (unsigned char)prevChar;
        if (p && (p == '_' || isalnum(p)))
            return;
    }
    CFStringRef expected = (CFStringRef)STR(match.bytes);
    if (promptsNeedsInput(it->content)) {
        expansionClear(&expansion.form);
        expansion.form = (ExpansionTarget){.pid = frontPid, .expected = CFRetain(expected)};
        pm.pendingIndex = index;
        pmOpenInternal(false);
        pmCommitPrompt(index, false, false);
        return;
    }
    char date[64], tomorrow[64], clock[16];
    expansionDates(date, tomorrow, clock);
    size_t cursor = SIZE_MAX;
    id clipText = strstr(it->content, "{{clipboard}}")
                      ? ONE(id, pmCurrentPasteboard(), "stringForType:", id, STR("public.utf8-plain-text"))
                      : NULL;
    if (MSG(unsigned long, clipText, "length") > PromptContentMax)
        return;
    PromptVars vars = {.app = MSG(const char *, GET(front, "localizedName"), "UTF8String"),
                       .date = date,
                       .time = clock,
                       .tomorrow = tomorrow,
                       .cursor = &cursor,
                       .clipboard = MSG(const char *, clipText, "UTF8String")};
    char *text = promptsResolve(it->content, &vars, NULL);
    if (!text)
        return;
    bool glow = false;
    if (field && uiMotionEnabled()) {
        CGRect frame, pillRect;
        if (expansionGlowRect(field, CFRangeMake(0, 0), &frame, &pillRect)) {
            expansionEnsureGlowPanel(frame);
            ONE(void, expGlowPillBg, "setHidden:", BOOL, YES);
            expansionRunGlowAnim(frame, pillRect, 0.85, 900);
            glow = true;
        }
    }
    if (!glow)
        expansionShowGlowPill(frontPid, match.bytes);
    size_t backspaces = expansionUtf8Count(match.bytes);
    CFIndex pos = expansionCursor(text, cursor);
    if (glow) {
        CFStringRef textCopy = CFRetain((CFStringRef)STR(text));
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 180 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          if (generation == expansion.generation)
              expansionPostFallback(frontPid, textCopy, backspaces, pos, generation);
          CFRelease(textCopy);
        });
    } else {
        expansionPostFallback(frontPid, (CFStringRef)STR(text), backspaces, pos, generation);
    }
    free(text);
}

static void expansionMatch(int index, TriggerBuffer match, char prevChar, uint64_t generation) {
    if (generation != expansion.generation || pm.visible || captureRunning() || index < 0 || index >= pm.store.count)
        return;
    PromptItem *it = &pm.store.items[index];
    id front = expansionApp();
    pid_t frontPid = MSG(pid_t, front, "processIdentifier");
    if (frontPid <= 0 || frontPid == getpid() || frontPid != expansion.pid)
        return;
    if (!triggerAllows(&it->trigger, MSG(const char *, GET(front, "bundleIdentifier"), "UTF8String")))
        return;
    // Re-check AX right before replacing so password fields stay blocked and supported fields use exact AX replace.
    expansion.secure = false;
    AXUIElementRef live = expansionFocus(frontPid);
    if (expansion.secure) {
        if (live)
            CFRelease(live);
        return;
    }
    if (!live) {
        expansionMatchFallback(index, frontPid, NULL, it, match, prevChar, front, generation);
        return;
    }
    if (expansion.field)
        CFRelease(expansion.field);
    expansion.field = live;
    CFRange caret;
    if (!expansionRange(expansion.field, &caret)) {
        expansionMatchFallback(index, frontPid, expansion.field, it, match, prevChar, front, generation);
        return;
    }
    if (caret.length)
        return;
    CFStringRef expected = (CFStringRef)STR(match.bytes);
    CFIndex n = CFStringGetLength(expected);
    if (caret.location < n) {
        // Contenteditable editors (e.g. ProseMirror/ChatGPT) report (0,0) and empty/"\n" text even after typing.
        if (expansionTextUnavailable(expansion.field, CFRangeMake(0, 1)))
            expansionMatchFallback(index, frontPid, expansion.field, it, match, prevChar, front, generation);
        return;
    }
    if ((it->trigger.flags & TriggerWord) && !expansionWordBoundary(expansion.field, caret.location - n))
        return;
    ExpansionTarget target = {.field = expansion.field,
                              .pid = expansion.pid,
                              .expected = expected,
                              .range = CFRangeMake(caret.location - n, n),
                              .caret = caret.location};
    if (expansionTextUnavailable(expansion.field, target.range)) {
        expansionMatchFallback(index, frontPid, expansion.field, it, match, prevChar, front, generation);
        return;
    }
    if (promptsNeedsInput(it->content)) {
        if (!expansionVerify(&target))
            return;
        expansion.form = target;
        CFRetain(target.field);
        CFRetain(target.expected);
        pm.pendingIndex = index;
        pmOpenInternal(false);
        pmCommitPrompt(index, false, false);
        return;
    }
    char date[64], tomorrow[64], clock[16];
    expansionDates(date, tomorrow, clock);
    size_t cursor = SIZE_MAX;
    id clipText = strstr(it->content, "{{clipboard}}")
                      ? ONE(id, pmCurrentPasteboard(), "stringForType:", id, STR("public.utf8-plain-text"))
                      : NULL;
    if (MSG(unsigned long, clipText, "length") > PromptContentMax)
        return;
    PromptVars vars = {.app = MSG(const char *, GET(front, "localizedName"), "UTF8String"),
                       .date = date,
                       .time = clock,
                       .tomorrow = tomorrow,
                       .cursor = &cursor,
                       .clipboard = MSG(const char *, clipText, "UTF8String")};
    char *text = promptsResolve(it->content, &vars, NULL);
    if (text)
        expansionInsert(&target, text, cursor);
    free(text);
}

static CGEventRef expansionCharacter(CGEventRef event) {
    expansion.generation++;
    char scalar[5] = "\b";
    if (CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode) != kVK_Delete) {
        UniChar chars[4];
        UniCharCount count = 0;
        CGEventKeyboardGetUnicodeString(event, 4, &count, chars);
        if (!count || count > 2 || (count == 1 && chars[0] >= 0xd800 && chars[0] <= 0xdfff) || chars[0] < 32 ||
            chars[0] == 127 ||
            (count == 2 &&
             (!CFStringIsSurrogateHighCharacter(chars[0]) || !CFStringIsSurrogateLowCharacter(chars[1])))) {
            expansionReset();
            return event;
        }
        UTF32Char c = count == 1 ? chars[0] : CFStringGetLongCharacterForSurrogatePair(chars[0], chars[1]);
        if (c < 128)
            scalar[0] = c;
        else {
            int n = c < 2048 ? 2 : c < 65536 ? 3 : 4;
            for (int i = n - 1; i > 0; i--) {
                scalar[i] = 0x80 | (c & 63);
                c >>= 6;
            }
            scalar[0] = (n == 2 ? 0xc0 : n == 3 ? 0xe0 : 0xf0) | c;
        }
    }
    const TriggerEntry *hit = triggerFeed(&expansion.index, &expansion.buffer, scalar);
    if (hit) {
        TriggerBuffer match = {0};
        size_t n = strlen(hit->key);
        size_t start = expansion.buffer.length - n;
        char prevChar = start > 0 ? expansion.buffer.bytes[start - 1] : 0;
        memcpy(match.bytes, expansion.buffer.bytes + start, n);
        if (hit->flags & TriggerSpace)
            match.bytes[n] = ' ';
        int index = hit->item;
        expansionReset();
        uint64_t generation = expansion.generation;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          expansionMatch(index, match, prevChar, generation);
        });
    }
    return event;
}

static CGEventRef expansionKey(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *ctx) {
    (void)proxy;
    (void)ctx;
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        expansionReset();
        if (expansion.tap)
            CGEventTapEnable(expansion.tap, true);
        return event;
    }
    if (type == kCGEventKeyDown && CGEventGetIntegerValueField(event, kCGEventSourceUnixProcessID) == getpid())
        return event;
    if (type != kCGEventKeyDown || !expansion.layout ||
        (!expansion.field && (expansion.secure || expansion.pid <= 0)) || pm.visible || clip.visible || sessionLocked ||
        quitting || IsSecureEventInputEnabled() ||
        CGEventGetIntegerValueField(event, kCGEventSourceUnixProcessID) > 0 ||
        CGEventGetIntegerValueField(event, kCGKeyboardEventAutorepeat) ||
        (CGEventGetFlags(event) & (kCGEventFlagMaskControl | kCGEventFlagMaskCommand | kCGEventFlagMaskSecondaryFn))) {
        expansionReset();
        return event;
    }
    return expansionCharacter(event);
}

static void expansionLayout(void) {
    expansionReset();
    TISInputSourceRef source = TISCopyCurrentKeyboardInputSource();
    CFStringRef type = source ? TISGetInputSourceProperty(source, kTISPropertyInputSourceType) : NULL;
    expansion.layout = type && CFEqual(type, kTISTypeKeyboardLayout);
    if (source)
        CFRelease(source);
}

static void expansionRebuild(void) {
    if (!expansion.started)
        return;
    expansionReset();
    expansion.scoped = !expansionCompile(NULL, false);
    if (!expansion.index.count) {
        triggerFree(&expansion.index);
        expansionForget();
        expansionDetach();
        if (expansion.tap) {
            CFMachPortInvalidate(expansion.tap);
            CFRelease(expansion.tap);
            expansion.tap = NULL;
        }
        return;
    }
    if (expansion.tap) {
        if (expansion.scoped)
            expansionActivate();
        return;
    }
    if (!AXIsProcessTrusted() || !CGPreflightListenEventAccess())
        return;
    CGEventMask mask = CGEventMaskBit(kCGEventKeyDown) | CGEventMaskBit(kCGEventLeftMouseDown) |
                       CGEventMaskBit(kCGEventRightMouseDown) | CGEventMaskBit(kCGEventOtherMouseDown);
    expansion.tap = CGEventTapCreate(kCGSessionEventTap, kCGTailAppendEventTap, kCGEventTapOptionListenOnly, mask,
                                     expansionKey, NULL);
    if (!expansion.tap)
        return;
    CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL, expansion.tap, 0);
    if (!source) {
        CFMachPortInvalidate(expansion.tap);
        CFRelease(expansion.tap);
        expansion.tap = NULL;
        return;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
    CFRelease(source);
    expansionLayout();
    expansionActivate();
}
