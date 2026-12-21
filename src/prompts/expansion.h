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
    bool layout, started, secure;
    uint64_t generation;
    ExpansionTarget form, undo;
    CFStringRef original;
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
    if (!allowed) {
        CFRelease(field);
        return NULL;
    }
    expansion.secure = false;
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
    (void)element;
    (void)name;
    (void)context;
    if (observer == expansion.observer)
        expansionRefreshFocus();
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

static void expansionActivate(void) {
    expansionDetach();
    if (!expansion.tap || sessionLocked || quitting)
        return;
    id front = expansionApp();
    pid_t pid = MSG(pid_t, front, "processIdentifier");
    if (pid <= 0 || pid == getpid())
        return;
    expansion.pid = pid;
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

static bool expansionVerify(const ExpansionTarget *t) {
    AXUIElementRef focus = expansionFocus(t->pid);
    if (!focus)
        return false;
    CFRange current;
    bool ok =
        CFEqual(focus, t->field) && expansionRange(focus, &current) && !current.length && current.location == t->caret;
    CFRelease(focus);
    if (!ok)
        return false;
    CFStringRef text = expansionRead(t->field, t->range);
    ok = text && CFEqual(text, t->expected);
    if (text)
        CFRelease(text);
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
        expansion.original = CFRetain(before->expected);
        CFRetain(after.field);
        CFRetain(after.expected);
        expansion.undo = after;
    }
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
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (ready ? 0 : 14) * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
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
              if (CFStringGetCString(owned.expected, expected, sizeof expected, kCFStringEncodingUTF8))
                  expansionPostFallback(owned.pid, (CFStringRef)STR(copy), expansionUtf8Count(expected),
                                        expansionCursor(copy, cursor), expansion.generation);
          }
      }
      free(copy);
      expansionClear(&owned);
    });
}

static bool expansionWordBoundary(AXUIElementRef field, CFIndex pos) {
    if (!pos)
        return true;
    CFStringRef left = expansionRead(field, CFRangeMake(pos - 1, 1));
    if (!left)
        return false;
    UniChar c = CFStringGetLength(left) ? CFStringGetCharacterAtIndex(left, 0) : '_';
    CFRelease(left);
    return c != '_' && !CFStringIsSurrogateLowCharacter(c) &&
           !CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric), c);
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
    CFStringRef expected = (CFStringRef)STR(match.bytes);
    if (!live) {
        if (it->trigger.flags & TriggerWord) {
            unsigned char p = (unsigned char)prevChar;
            if (p && (p == '_' || isalnum(p)))
                return;
        }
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
        if (text)
            expansionPostFallback(frontPid, (CFStringRef)STR(text), expansionUtf8Count(match.bytes),
                                  expansionCursor(text, cursor), generation);
        free(text);
        return;
    }
    if (expansion.field)
        CFRelease(expansion.field);
    expansion.field = live;
    CFRange caret;
    if (!expansionRange(expansion.field, &caret) || caret.length)
        return;
    CFIndex n = CFStringGetLength(expected);
    if (caret.location < n ||
        ((it->trigger.flags & TriggerWord) && !expansionWordBoundary(expansion.field, caret.location - n)))
        return;
    ExpansionTarget target = {.field = expansion.field,
                              .pid = expansion.pid,
                              .expected = expected,
                              .range = CFRangeMake(caret.location - n, n),
                              .caret = caret.location};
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
    triggerFree(&expansion.index);
    for (int i = 0; i < pm.store.count; i++) {
        const TriggerRule *rule = &pm.store.items[i].trigger;
        if (!(rule->flags & TriggerOff) && !triggerAdd(&expansion.index, rule, i)) {
            triggerFree(&expansion.index);
            break;
        }
    }
    if (!triggerCompile(&expansion.index))
        triggerFree(&expansion.index);
    if (!expansion.index.count) {
        expansionForget();
        expansionDetach();
        if (expansion.tap) {
            CFMachPortInvalidate(expansion.tap);
            CFRelease(expansion.tap);
            expansion.tap = NULL;
        }
        return;
    }
    if (expansion.tap || !AXIsProcessTrusted() || !CGPreflightListenEventAccess())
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
