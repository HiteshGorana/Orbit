#pragma once

static const Binding defaults[] = {
    {.key = kVK_ANSI_Z, .mods = optionKey, .count = 1, .cmd = {"undo"}},
    {.key = kVK_ANSI_Z, .mods = optionKey | shiftKey, .count = 1, .cmd = {"redo"}},
    {.key = kVK_ANSI_Grave, .mods = optionKey, .count = 1, .cmd = {"focus last"}},
    {.key = kVK_ANSI_R, .mods = optionKey | shiftKey, .count = 1, .cmd = {"master rotate"}},
    {.key = kVK_ANSI_M, .mods = optionKey | shiftKey, .count = 1, .cmd = {"master promote"}},
};
static const struct {
    unsigned key;
    const char *title;
} manualKeys[ManualCount] = {
    [ManualLeft] = {kVK_LeftArrow, "Left half"},
    [ManualRight] = {kVK_RightArrow, "Right half"},
    [ManualTop] = {kVK_UpArrow, "Top half"},
    [ManualBottom] = {kVK_DownArrow, "Bottom half"},
    [ManualTopLeft] = {kVK_ANSI_U, "Top-left quarter"},
    [ManualTopRight] = {kVK_ANSI_I, "Top-right quarter"},
    [ManualBottomLeft] = {kVK_ANSI_J, "Bottom-left quarter"},
    [ManualBottomRight] = {kVK_ANSI_K, "Bottom-right quarter"},
    [ManualMaximize] = {kVK_Return, "Maximize"},
    [ManualCenter] = {kVK_ANSI_C, "Center"},
    [ManualRestore] = {kVK_Delete, "Restore previous frame"},
    [ManualGrow] = {kVK_ANSI_Equal, "Make larger"},
    [ManualShrink] = {kVK_ANSI_Minus, "Make smaller"},
    [ManualLeftThird] = {kVK_ANSI_D, "Left third"},
    [ManualMiddleThird] = {kVK_ANSI_F, "Middle third"},
    [ManualRightThird] = {kVK_ANSI_G, "Right third"},
    [ManualPreviousDisplay] = {kVK_ANSI_LeftBracket, "Previous display"},
    [ManualNextDisplay] = {kVK_ANSI_RightBracket, "Next display"},
};
enum {
    DefaultCount = sizeof defaults / sizeof *defaults,
    ManualBase = KEYS + DefaultCount,
    ShiftPlus = ManualCount,
    KeySlots = ManualBase + ManualCount + 1
};
static EventHotKeyRef refs[KeySlots], captureKey, clipboardKey, scratchpadKey, switcherKey, promptsKey;
static EventHotKeyRef createRuleKey, snippetKey, layoutKey;
static const Binding layoutBinding = {
    .key = kVK_Space, .mods = controlKey | optionKey, .count = 1, .cmd = {"window-layout"}};
static const Binding snippetBinding = {
    .key = kVK_ANSI_S, .mods = controlKey | optionKey, .count = 1, .cmd = {"Text Expander"}};
static const Binding createRuleBinding = {
    .key = kVK_ANSI_R, .mods = controlKey | optionKey, .count = 1, .cmd = {"Create Rule for Focused Window"}};
static const Binding switcherBinding = {.key = kVK_Space, .mods = optionKey, .count = 1, .cmd = {"Workspace Switcher"}};
static const Binding scratchpadBinding = {
    .key = kVK_ANSI_N, .mods = controlKey | optionKey, .count = 1, .cmd = {"Scratchpad"}};
static const Binding captureBinding = {
    .key = kVK_ANSI_X, .mods = cmdKey | shiftKey, .count = 1, .cmd = {"Capture Screenshot"}};
static const Binding clipboardBinding = {
    .key = kVK_ANSI_V, .mods = controlKey | optionKey, .count = 1, .cmd = {"Clipboard History"}};
static void taskOpen(id self, SEL action, id sender);
static EventHotKeyRef taskKeyRef;
static bool taskKeysSuspended;
static const Binding taskBinding = {.key = kVK_ANSI_T, .mods = controlKey | optionKey, .count = 1, .cmd = {"tasks"}};
static const Binding promptsBinding = {
    .key = kVK_ANSI_P, .mods = controlKey | optionKey, .count = 1, .cmd = {"prompt-manager"}};
static const struct {
    const Binding *binding;
    EventHotKeyRef *ref;
    const char *warn;
} builtinKeys[] = {
    {&captureBinding, &captureKey, "Capture shortcut unavailable. Use the menu bar.\n"},
    {&clipboardBinding, &clipboardKey, "Clipboard shortcut unavailable. Use the menu bar.\n"},
    {&scratchpadBinding, &scratchpadKey, "Scratchpad shortcut unavailable. Use the menu bar.\n"},
    {&switcherBinding, &switcherKey, "Workspace switcher shortcut unavailable. Use the menu bar.\n"},
    {&layoutBinding, &layoutKey, "Window Layout shortcut unavailable. Use the menu bar.\n"},
    {&createRuleBinding, &createRuleKey, "Create rule shortcut unavailable. Use the menu bar.\n"},
    {&snippetBinding, &snippetKey, "Text Expander shortcut unavailable. Use the menu bar.\n"},
    {&taskBinding, &taskKeyRef, "Tasks shortcut unavailable. Use the menu bar.\n"},
    {&promptsBinding, &promptsKey, "Prompt Manager shortcut unavailable. Use the menu bar.\n"},
};

enum { BuiltinCount = sizeof builtinKeys / sizeof *builtinKeys };
static bool defaultAvailable[DefaultCount];
static struct {
    unsigned code, mods;
    OSStatus error;
} shortcutFailures[KeySlots + BuiltinCount];

static OSStatus registerShortcut(unsigned slot, unsigned code, unsigned mods) {
    EventHotKeyID key = {0x41455243, slot};
    EventHotKeyRef ref = NULL;
    OSStatus error = RegisterEventHotKey(code, mods, key, GetApplicationEventTarget(), 0, &ref);
    shortcutFailures[slot].code = code;
    shortcutFailures[slot].mods = mods;
    shortcutFailures[slot].error = error;
    EventHotKeyRef *destination = slot < KeySlots ? &refs[slot] : builtinKeys[slot - KeySlots].ref;
    *destination = error ? NULL : ref;
    return error;
}

static void shortcutName(unsigned slot, char *out, size_t size) {
    unsigned mods = shortcutFailures[slot].mods;
    const char *key = bindingKeyName(shortcutFailures[slot].code);
    snprintf(out, size, "%s%s%s%s%s", mods & controlKey ? "Control + " : "", mods & optionKey ? "Option + " : "",
             mods & shiftKey ? "Shift + " : "", mods & cmdKey ? "Command + " : "", key ? key : "?");
}

// The picker temporarily unregisters shortcuts. Keep using the result of the last binding pass.
static void layoutShortcut(const char *cmd, char *out, size_t size) {
    const Binding *match = NULL;
    for (int i = 0; i < cfg.count; i++) {
        const Binding *b = &cfg.binds[i];
        if (strcmp(b->mode, boundMode) || shortcutFailures[i].error || b->count != 1 || strcmp(b->cmd[0], cmd))
            continue;
        match = b;
        break;
    }
    if (!match && !strcmp(boundMode, "main"))
        for (int i = 0; i < DefaultCount; i++)
            if (defaultAvailable[i] && !strcmp(defaults[i].cmd[0], cmd))
                match = &defaults[i];
    const char *key = match ? bindingKeyName(match->key) : NULL;
    if (!key)
        return;
    char upper[2] = {(char)toupper((unsigned char)key[0]), 0};
    if (!key[1])
        key = upper;
    unsigned mods = match->mods;
    snprintf(out, size, "  ·  %s %s%s%s%s%s", !strcmp(cmd, "master rotate") ? "Rotate" : "Promote",
             mods & controlKey ? "⌃" : "", mods & optionKey ? "⌥" : "", mods & shiftKey ? "⇧" : "",
             mods & cmdKey ? "⌘" : "", key);
}

enum { SavedSignature = 0x4f524c59 };
static EventHotKeyRef *savedKeys;
static long savedKeyCount;
enum { StashSignature = 0x53747368, StashCommands = 9 };
static const char *const stashNames[StashCommands] = {"Stash Left",
                                                      "Stash Right",
                                                      "Stash Top",
                                                      "Stash Bottom",
                                                      "Toggle Stash",
                                                      "Unstash Focused Window",
                                                      "Cycle Stashed Windows",
                                                      "Stash All Except Focused",
                                                      "Unstash All"};
static EventHotKeyRef stashKeys[StashCommands];
static id stashPrefs(void) { return ONE(id, preferences, "dictionaryForKey:", id, STR("WindowStashV1")); }
static bool stashEnabled(void) { return integerField(stashPrefs(), "enabled") != 0; }
static void stashCommand(unsigned action);
static bool recordingStashKey(void);
static void clearSavedKeys(void) {
    for (int i = 0; i < StashCommands; i++)
        if (stashKeys[i]) {
            UnregisterEventHotKey(stashKeys[i]);
            stashKeys[i] = NULL;
        }
    for (long i = 0; i < savedKeyCount; i++)
        if (savedKeys[i])
            UnregisterEventHotKey(savedKeys[i]);
    free(savedKeys);
    savedKeys = NULL;
    savedKeyCount = 0;
}
static bool savedKeyAvailable(unsigned code, unsigned mods, long editing) {
    // Do not shadow picker commands, including native editing operations.
    if (mods == cmdKey &&
        (code == kVK_ANSI_N || code == kVK_ANSI_E || code == kVK_ANSI_D || code == kVK_Delete || code == kVK_ANSI_Z ||
         code == kVK_ANSI_X || code == kVK_ANSI_C || code == kVK_ANSI_V || code == kVK_ANSI_A))
        return false;
    if (mods == (controlKey | optionKey))
        for (int k = 0; k < ManualCount; k++)
            if (manualKeys[k].key == code)
                return false;
    id list = layoutLibrary();
    for (long i = 0; i < countOf(list); i++) {
        id layout = at(list, i);
        if (i != editing && integerField(layout, "mods") == mods && integerField(layout, "key") == code)
            return false;
    }
    if (editing >= 0 && editing < savedKeyCount && savedKeys[editing] &&
        integerField(at(list, editing), "mods") == mods && integerField(at(list, editing), "key") == code)
        return true;
    EventHotKeyRef probe = NULL;
    if (RegisterEventHotKey(code, mods, (EventHotKeyID){SavedSignature, UINT32_MAX}, GetApplicationEventTarget(), 0,
                            &probe))
        return false;
    UnregisterEventHotKey(probe);
    return true;
}
static void bindSavedKeys(void) {
    clearSavedKeys();
    if (!snappingEnabled || strcmp(boundMode, "main"))
        return;
    if (stashEnabled())
        for (unsigned i = 0; i < StashCommands; i++) {
            id key = field(stashPrefs(), stashNames[i]);
            unsigned mods = integerField(key, "mods");
            if (mods && RegisterEventHotKey(integerField(key, "key"), mods, (EventHotKeyID){StashSignature, i},
                                            GetApplicationEventTarget(), 0, &stashKeys[i]))
                fprintf(stderr, "Window Stash shortcut unavailable: %s\n", stashNames[i]);
        }
    id list = layoutLibrary();
    long count = countOf(list);
    if (!count)
        return;
    savedKeys = calloc(count, sizeof *savedKeys);
    if (!savedKeys)
        return;
    savedKeyCount = count;
    for (long i = 0; i < count; i++) {
        id layout = at(list, i);
        unsigned mods = (unsigned)integerField(layout, "mods");
        if (mods &&
            RegisterEventHotKey((unsigned)integerField(layout, "key"), mods, (EventHotKeyID){SavedSignature, (UInt32)i},
                                GetApplicationEventTarget(), 0, &savedKeys[i]))
            fprintf(stderr, "Saved layout shortcut unavailable\n");
    }
}
static void clearKeysFrom(int first) {
    if (first <= ManualBase)
        clearSavedKeys();
    for (int i = first; i < KeySlots; i++)
        if (refs[i]) {
            UnregisterEventHotKey(refs[i]);
            refs[i] = NULL;
        }
}
// Manual registrations never share a slot with an automatic workspace command.
static unsigned manualIDs[ShiftPlus + 1];
static ManualAction manualForID(unsigned key) {
    if (snappingEnabled && boundMode[0] && key < KeySlots)
        for (unsigned k = 0; k <= ShiftPlus; k++)
            if (manualIDs[k] == key)
                return k == ShiftPlus ? ManualGrow : (ManualAction)k;
    return ManualCount;
}
static void bindManualKeys(const Config *config) {
    clearKeysFrom(ManualBase);
    for (int k = 0; k <= ShiftPlus; k++) {
        manualIDs[k] = KeySlots;
        shortcutFailures[ManualBase + k].error = noErr;
    }
    if (!snappingEnabled || strcmp(boundMode, "main"))
        return;
    for (int k = 0; k <= ShiftPlus; k++) {
        bool reserved = false;
        unsigned code = manualKeys[k == ShiftPlus ? ManualGrow : k].key;
        unsigned mods = controlKey | optionKey | (k == ShiftPlus ? shiftKey : 0);
        for (int i = 0; i < config->count; i++) {
            const Binding *b = &config->binds[i];
            if (b->key == code && b->mods == mods && !strcmp(b->mode, boundMode)) {
                if (utilityBinding(b)) {
                    reserved = true;
                    break;
                }
            }
        }
        if (reserved)
            continue;
        if (!registerShortcut(ManualBase + k, code, mods))
            manualIDs[k] = ManualBase + k;
        else
            fprintf(stderr, "Manual shortcut unavailable: %s\n", manualKeys[k == ShiftPlus ? ManualGrow : k].title);
    }
}
static bool utilityBinding(const Binding *b) {
    return b && (b == &captureBinding || b == &clipboardBinding || b == &scratchpadBinding || b == &snippetBinding ||
                 (b->count == 1 && (!strcmp(b->cmd[0], "tasks") || !strcmp(b->cmd[0], "prompt-manager"))));
}
static bool bindMode(const Config *config, const char *name) {
    memset(shortcutFailures, 0, sizeof shortcutFailures);
    bool usedBuiltin[BuiltinCount] = {0};
    for (int k = 0; k < BuiltinCount; k++)
        if (*builtinKeys[k].ref) {
            UnregisterEventHotKey(*builtinKeys[k].ref);
            *builtinKeys[k].ref = NULL;
        }
    clearKeysFrom(0);
    bool any = managementDisabled;
    memset(defaultAvailable, 0, sizeof defaultAvailable);
    for (int i = 0; i < config->count; i++) {
        const Binding *b = &config->binds[i];
        if (strcmp(b->mode, name) || (managementDisabled && !utilityBinding(b)))
            continue;
        for (int k = 0; k < BuiltinCount; k++) {
            usedBuiltin[k] |= b->key == builtinKeys[k].binding->key && b->mods == builtinKeys[k].binding->mods;
            if (builtinKeys[k].binding == &taskBinding || builtinKeys[k].binding == &promptsBinding ||
                builtinKeys[k].binding == &layoutBinding)
                for (int j = 0; j < b->count; j++)
                    usedBuiltin[k] |= !strcmp(b->cmd[j], builtinKeys[k].binding->cmd[0]);
        }
        OSStatus err = registerShortcut(i, b->key, b->mods);
        if (err) {
            fprintf(stderr, "Shortcut registration failed: %s (%d)\n", b->cmd[0], (int)err);
            // Never enter a temporary mode with a missing exit binding.
            if (err != eventHotKeyExistsErr || strcmp(name, "main")) {
                clearKeysFrom(0);
                return false;
            }
        }
        any = true;
    }
    if (any && !managementDisabled && !strcmp(name, "main"))
        for (int k = 0; k < DefaultCount; k++) {
            const Binding *d = &defaults[k];
            bool used = false;
            for (int i = 0; i < config->count; i++) {
                const Binding *b = &config->binds[i];
                if (strcmp(b->mode, name))
                    continue;
                used |= b->key == d->key && b->mods == d->mods;
                for (int j = 0; j < b->count; j++)
                    used |= !strcmp(b->cmd[j], d->cmd[0]);
            }
            defaultAvailable[k] = !used && !registerShortcut(KEYS + k, d->key, d->mods);
            if (!used && !defaultAvailable[k])
                fprintf(stderr, "Default %s shortcut unavailable.\n", d->cmd[0]);
        }
    if (any) {
        strlcpy(boundMode, name, sizeof boundMode);
        bindManualKeys(config);
        // Explicit bindings take precedence over built-in shortcuts.
        for (int k = 0; k < BuiltinCount; k++) {
            const Binding *b = builtinKeys[k].binding;
            if (managementDisabled && !utilityBinding(b))
                continue;
            // Control-Option-Space is VoiceOver's activation gesture.
            if (b == &layoutBinding && MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "isVoiceOverEnabled"))
                continue;
            if (!usedBuiltin[k] && registerShortcut(KeySlots + k, b->key, b->mods))
                fputs(builtinKeys[k].warn, stderr);
        }
    }
    if (any)
        bindSavedKeys();
    return any;
}
static bool canRetryShortcuts(void) {
    return !quitting && !sessionLocked && !clip.suspendedKeys && !sw.suspendedKeys && !pm.suspendedKeys &&
           !taskKeysSuspended && !rulesVisible() && !captureRunning();
}

static void retryShortcuts(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    if (!canRetryShortcuts())
        return;
    for (int i = 0; i < KeySlots + BuiltinCount; i++) {
        if (!shortcutFailures[i].error || registerShortcut(i, shortcutFailures[i].code, shortcutFailures[i].mods))
            continue;
        if (i >= ManualBase && i < KeySlots)
            manualIDs[i - ManualBase] = i;
        else if (i >= KEYS && i < ManualBase)
            defaultAvailable[i - KEYS] = true;
    }
    bindSavedKeys();
}

void mode(const char *name) {
    if (!bindMode(&cfg, name) && !bindMode(&cfg, "main"))
        stop();
}
void reload(void) {
    Config *next = calloc(1, sizeof *next);
    if (!next)
        return;
    if (!load(useStarter ? NULL : path, next)) {
        free(next);
        return;
    }
    loadStarterRules(next);
    if (cfg.persistent != next->persistent || memcmp(cfg.names, next->names, cfg.persistent * sizeof cfg.names[0])) {
        fprintf(stderr, "Workspace list changed; restart Orbit.\n");
        free(next);
        return;
    }
    for (int i = next->n; i < cfg.n; i++)
        strlcpy(next->names[i], cfg.names[i], sizeof next->names[i]);
    next->n = cfg.n;
    bool wasFlatten = cfg.flatten;
    if (bindMode(next, "main"))
        memcpy(&cfg, next, offsetof(Config, binds) + next->count * sizeof next->binds[0]);
    else
        mode("main");
    free(next);
    refreshRules(-1);
    if (!wasFlatten && cfg.flatten)
        normalizeAll();
    schedule();
}

static const Binding *bindingFor(EventRef event, ManualAction *manual) {
    EventHotKeyID key;
    if (GetEventClass(event) != kEventClassKeyboard || GetEventKind(event) != kEventHotKeyPressed ||
        GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof key, NULL, &key) ||
        key.signature != 0x41455243)
        return NULL;
    if (key.id >= KeySlots && key.id < KeySlots + (unsigned)(sizeof builtinKeys / sizeof *builtinKeys))
        return builtinKeys[key.id - KeySlots].binding;
    ManualAction action = manualForID(key.id);
    if (action != ManualCount) {
        if (manual)
            *manual = action;
        return NULL;
    }
    if (key.id >= KEYS && key.id < ManualBase)
        return &defaults[key.id - KEYS];
    return key.id < (unsigned)cfg.count ? &cfg.binds[key.id] : NULL;
}
static Boolean firstEvent(EventRef event, void *context) {
    (void)event;
    (void)context;
    return true;
}
static bool singleResize(const Binding *b) { return b && b->count == 1 && !strncmp(b->cmd[0], "resize ", 7); }
static id actionTitle(const char *cmd) {
    static const struct {
        const char *cmd, *title;
    } names[] = {{"workspace-back-and-forth", "Last workspace"},
                 {"workspace --wrap-around prev", "Previous workspace"},
                 {"workspace --wrap-around next", "Next workspace"},
                 {"move-workspace-to-monitor --wrap-around next", "Move to next display"},
                 {"focus last", "Focus last window"},
                 {"layout floating tiling", "Float or tile"},
                 {"layout tiles horizontal vertical", "Cycle tiles"},
                 {"layout accordion horizontal vertical", "Cycle accordion"},
                 {"fullscreen", "Toggle full screen"},
                 {"fullscreen --no-outer-gaps", "Full screen without gaps"},
                 {"balance-sizes", "Balance window sizes"},
                 {"flatten-workspace-tree", "Flatten layout"},
                 {"close-all-windows-but-current", "Close other windows"},
                 {"reload-config", "Reload configuration"},
                 {"swap --wrap-around dfs-next", "Swap with next"},
                 {"swap --wrap-around dfs-prev", "Swap with previous window (wrap around)"},
                 {"split opposite", "Opposite split"},
                 {"window-layout", "Window Layout"},
                 {"master rotate", "Rotate Master"},
                 {"master promote", "Promote to Master"},
                 {"tasks", "Tasks"},
                 {"prompt-manager", "Prompt Manager"}};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!strcmp(cmd, names[i].cmd))
            return STR(names[i].title);
    char text[192], axis[64];
    int delta;
    if (!strncmp(cmd, "workspace ", 10))
        snprintf(text, sizeof text, "Switch to %s", cmd + 10);
    else if (!strncmp(cmd, "move-node-to-workspace ", 23))
        snprintf(text, sizeof text, "To %s", cmd + 23);
    else if (!strncmp(cmd, "mode ", 5))
        snprintf(text, sizeof text, "Enter %s mode", cmd + 5);
    else if (!strncmp(cmd, "resize ", 7) && sscanf(cmd + 7, "%63s %d", axis, &delta) == 2) {
        const char *verb = delta > 0 ? "Grow" : "Shrink";
        if (!strcmp(axis, "smart"))
            snprintf(text, sizeof text, "%s by %d", verb, abs(delta));
        else
            snprintf(text, sizeof text, "%s %s by %d", verb, axis, abs(delta));
    } else if (!strncmp(cmd, "join-with ", 10))
        snprintf(text, sizeof text, "Join %s", cmd + 10);
    else {
        strlcpy(text, cmd, sizeof text);
        text[0] = (char)toupper((unsigned char)text[0]);
    }
    return STR(text);
}
static id serviceExitTitle(const Binding *binding) {
    for (int i = binding->count - 1; i >= 0; i--) {
        const char *cmd = binding->cmd[i];
        if (!strncmp(cmd, "mode ", 5) || !strcmp(cmd, "reload-config"))
            continue;
        if (manualPlacement() && strcmp(cmd, "focus last") && strncmp(cmd, "workspace", 9) &&
            strncmp(cmd, "move-node-to-workspace ", 23))
            continue;
        if (!strcmp(cmd, "flatten-workspace-tree"))
            return STR("Layout Flattened");
        if (!strcmp(cmd, "balance-sizes"))
            return STR("Sizes Balanced");
        return actionTitle(cmd);
    }
    return !strcmp(boundMode, "main") ? STR("Main Mode") : STR(boundMode);
}

static const Binding *lastMenuBuiltin;
static uint64_t lastMenuBuiltinNs;

static bool runBuiltin(const Binding *binding) {
    if (managementDisabled && !utilityBinding(binding))
        return false;
    if (binding == &clipboardBinding)
        toggleClipboard();
    else if (binding == &switcherBinding)
        toggleSwitcher();
    else if (binding && binding->count == 1 && !strcmp(binding->cmd[0], "window-layout"))
        toggleLayoutPicker();
    else if (binding && binding->count == 1 && !strcmp(binding->cmd[0], "tasks"))
        taskOpen(NULL, NULL, NULL);
    else if (binding == &scratchpadBinding)
        scratchpadAction(NULL, NULL, NULL);
    else if (binding == &createRuleBinding)
        openRules(true);
    else if (binding == &captureBinding)
        captureAction(NULL, NULL, NULL);
    else if (binding == &snippetBinding)
        pmToggleLibrary(true);
    else if (binding == &promptsBinding ||
             (binding && binding->count == 1 && !strcmp(binding->cmd[0], "prompt-manager")))
        togglePrompts();
    else
        return false;
    return true;
}

static OSStatus hotkey(EventHandlerCallRef handler, EventRef event, void *ctx) {
    (void)handler;
    (void)ctx;
    if (GetEventKind(event) == kEventHotKeyReleased) {
        if (!managementDisabled)
            endResize();
        return noErr;
    }
    finishThrow(false);
    if (recordingStashKey() || recordingLayoutKey())
        return noErr;
    EventHotKeyID key;
    if (!GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof key, NULL, &key) &&
        key.signature == StashSignature) {
        if (key.id < StashCommands && stashKeys[key.id] && !sessionLocked && !quitting && !captureRunning())
            stashCommand(key.id);
        return noErr;
    }
    if (savedKeyCount &&
        !GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof key, NULL, &key) &&
        key.signature == SavedSignature) {
        if (key.id < savedKeyCount && savedKeys[key.id] && !captureRunning()) {
            closeLibrary();
            applySaved(at(layoutLibrary(), key.id));
        }
        return noErr;
    }
    ManualAction action = ManualCount;
    const Binding *binding = bindingFor(event, &action);
    if (onboardingHandlesKey(binding))
        return noErr;
    if (captureRunning())
        return noErr;
    if (binding && binding == lastMenuBuiltin && lastMenuBuiltinNs &&
        clock_gettime_nsec_np(CLOCK_MONOTONIC) - lastMenuBuiltinNs < 250ULL * NSEC_PER_MSEC) {
        lastMenuBuiltin = NULL;
        return noErr;
    }
    if (runBuiltin(binding))
        return noErr;
    if (action != ManualCount) {
        if (!sessionLocked && !quitting && !manualTile(action) && !AXIsProcessTrusted())
            snappingPermissionError();
        return noErr;
    }
    if (managementDisabled || !binding)
        return eventNotHandledErr;
    int repeats = !pending && binding->count == 1 ? scrollRepeatLimit(binding->cmd[0]) : 1;
    if (repeats > 1) {
        int count = 1;
        EventQueueRef queue = GetMainEventQueue();
        while (count < repeats) {
            EventRef next = FindSpecificEventInQueue(queue, firstEvent, NULL);
            if (!next || bindingFor(next, NULL) != binding || RemoveEventFromQueue(queue, next))
                break;
            count++;
        }
        scrollRepeat(binding->cmd[0], count);
    } else if (singleResize(binding) && !pending) {
        // Only inspect the head. Never cross a mode switch, focus change or
        // unrelated event. Bound each turn even with a continuous producer.
        enum { limit = 8 };
        const char *commands[limit] = {binding->cmd[0]};
        int count = 1;
        EventQueueRef queue = GetMainEventQueue();
        while (count < limit) {
            EventRef next = FindSpecificEventInQueue(queue, firstEvent, NULL);
            if (!next)
                break;
            const Binding *b = bindingFor(next, NULL);
            if (!singleResize(b) || RemoveEventFromQueue(queue, next))
                break;
            commands[count++] = b->cmd[0];
        }
        runResizes(commands, count);
    } else {
        // A reload can replace cfg mid-binding. Snapshot only the active actions.
        Binding copy;
        copy.count = binding->count;
        memcpy(copy.cmd, binding->cmd, copy.count * sizeof copy.cmd[0]);
        // Publish only the final workspace of this binding. Never wait for
        // another event, and keep layout and focus changes in command order.
        bool outer = deferIndicator;
        deferIndicator = copy.count > 1;
        int before = current;
        bool wasService = inService();
        runBinding(&copy);
        if (wasService != inService() && !hudDisabled)
            queueHUD(wasService ? serviceExitTitle(&copy) : NULL);
        else if (current != before && !wasService)
            queueHUD(NULL);
        if (deferIndicator) {
            deferIndicator = false;
            indicator(cfg.names[current]);
        }
        deferIndicator = outer;
    }
    return noErr;
}
