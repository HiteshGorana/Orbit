#pragma once

static void loadSnapAreasPreferences(void) {
    snapAreasDefaults(&snapAreas);
    id saved = ONE(id, preferences, "dictionaryForKey:", id, STR("SnapAreasV1"));
    if (!saved)
        return;
    if (field(saved, "enabled"))
        snapAreas.enabled = integerField(saved, "enabled") != 0;
    if (field(saved, "haptics"))
        snapAreas.haptics = integerField(saved, "haptics") != 0;
    if (field(saved, "animate"))
        snapAreas.animate = integerField(saved, "animate") != 0;
    if (field(saved, "assist"))
        snapAreas.assist = integerField(saved, "assist") != 0;
    long dist = integerField(saved, "distance");
    if (dist == 6 || dist == 12 || dist == 24)
        snapAreas.distance = (int)dist;
    long mod = integerField(saved, "modifier");
    if (mod == 0 || mod == shiftKey || mod == optionKey || mod == controlKey || mod == cmdKey)
        snapAreas.modifier = (unsigned)mod;
    id acts = field(saved, "actions");
    for (int i = 0; i < SnapZoneCount && i < countOf(acts); i++) {
        long a = MSG(long, at(acts, i), "longValue");
        if (a >= 0 && a < SnapActCount)
            snapAreas.actions[i] = (uint8_t)a;
    }
    id rects = field(saved, "custom");
    for (int i = 0; i < SnapZoneCount && i < countOf(rects); i++) {
        CGRect r = CGRectZero;
        if (CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)at(rects, i), &r) && r.size.width > 0 &&
            r.size.height > 0)
            snapAreas.custom[i] = snapActionRatio(SnapActCustom, r);
    }
}

static void saveSnapAreasPreferences(void) {
    id dict = GET(CLS("NSMutableDictionary"), "dictionary");
    put(dict, "enabled", num(snapAreas.enabled));
    put(dict, "haptics", num(snapAreas.haptics));
    put(dict, "animate", num(snapAreas.animate));
    put(dict, "assist", num(snapAreas.assist));
    put(dict, "distance", num(snapAreas.distance));
    put(dict, "modifier", num(snapAreas.modifier));
    id acts = GET(CLS("NSMutableArray"), "array");
    id rects = GET(CLS("NSMutableArray"), "array");
    for (int i = 0; i < SnapZoneCount; i++) {
        ONE(void, acts, "addObject:", id, num(snapAreas.actions[i]));
        CFDictionaryRef rep = CGRectCreateDictionaryRepresentation(snapAreas.custom[i]);
        ONE(void, rects, "addObject:", id, (id)rep);
        CFRelease(rep);
    }
    put(dict, "actions", acts);
    put(dict, "custom", rects);
    put(preferences, "SnapAreasV1", dict);
}

static void loadWindowPreferences(void) {
    managementDisabled = ONE(BOOL, preferences, "boolForKey:", id, STR("DisableWindowManagement"));
    // Legacy dual-enabled installations retain automatic workspaces.
    snappingEnabled = managementDisabled && ONE(BOOL, preferences, "boolForKey:", id, STR("WindowSnapping"));
    loadSnapAreasPreferences();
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
