#pragma once

static void loadWindowPreferences(void) {
    managementDisabled = ONE(BOOL, preferences, "boolForKey:", id, STR("DisableWindowManagement"));
    id key = STR("WindowSnapping");
    if (ONE(id, preferences, "objectForKey:", id, key)) {
        snappingEnabled = ONE(BOOL, preferences, "boolForKey:", id, key);
    } else {
        // Freeze the old combined choice before either preference can change.
        snappingEnabled = !managementDisabled;
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), snappingEnabled,
                                                    key);
    }
}

static void loadPanelPreferences(void) {
    hudDisabled = ONE(BOOL, preferences, "boolForKey:", id, STR("DisableWorkspaceHUD"));
    long offset = ONE(long, preferences, "integerForKey:", id, STR("WorkspaceHUDAlignment"));
    hudPosition = offset == -1 ? TopLeft : offset == 1 ? TopRight : TopCenter;
    loadClipboardPreference(preferences);
    loadVoicePreference(preferences);
}
static void toggleTiling(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    if (managementDisabled)
        return;
    setTilingPaused(!tilingPaused);
    if (!tilingPaused)
        ONE(void, preferences, "removeObjectForKey:", id, STR("StartPaused"));
    ONE(void, sender, "setTitle:", id, STR(tilingPaused ? "Resume Tiling" : "Pause Tiling"));
    id button = GET(item, "button");
    ONE(void, button, "setAlphaValue:", double, tilingPaused ? 0.6 : 1.0);
    ONE(void, button, "setToolTip:", id, tilingPaused ? STR("Tiling paused") : NULL);
}
static void toggleHUD(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    hudDisabled = !hudDisabled;
    if (hudDisabled)
        dismissHUD();
    else
        restoreServiceHUD();
    ONE(void, positionItem, "setEnabled:", BOOL, !hudDisabled);
    ONE(void, sender, "setState:", long, !hudDisabled);
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), hudDisabled,
                                                STR("DisableWorkspaceHUD"));
}
static void toggleVoiceTyping(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    bool next = !voiceTypingEnabled();
    setVoiceTypingEnabled(next);
    ONE(void, sender, "setState:", long, next);
    ((void (*)(id, SEL, BOOL, id))objc_msgSend)(preferences, sel_registerName("setBool:forKey:"), !next,
                                                STR("DisableVoiceTyping"));
}
static void selectPosition(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    id positions = GET(sender, "menu");
    restoreServiceHUD();
    hudPosition = ONE(long, positions, "indexOfItem:", id, sender);
    for (long i = TopLeft; i <= TopRight; i++)
        ONE(void, ONE(id, positions, "itemAtIndex:", long, i), "setState:", long, i == hudPosition);
    ((void (*)(id, SEL, long, id))objc_msgSend)(preferences, sel_registerName("setInteger:forKey:"),
                                                hudPosition - TopCenter, STR("WorkspaceHUDAlignment"));
}
