#pragma once

static void clipShowError(const char *msg) {
    if (!clip.hintLabel)
        return;
    ONE(void, clip.groupBar, "setHidden:", BOOL, YES);
    ONE(void, clip.hintLabel, "setHidden:", BOOL, NO);
    ONE(void, clip.hintLabel, "setStringValue:", id, STR(msg));
    ONE(void, clip.hintLabel, "setTextColor:", id, GET(CLS("NSColor"), "systemOrangeColor"));
}

static void clipResetHint(void) {
    if (!clip.hintLabel)
        return;
    const char *hint = clipDefaultHint;
    if (clip.preview)
        hint = clip.previewFailed ? "Tab / Esc Back" : "↵ Paste          ⌘C Copy          Tab / Esc Back";
    else if (!clip.filteredCount)
        hint = clip.count ? "Esc Clear Search" : "Esc Close";
    ONE(void, clip.hintLabel, "setStringValue:", id, STR(hint));
    ONE(void, clip.hintLabel, "setTextColor:", id, uiInkColor(.72));
}

static bool clipPasteHover;
static void clipStylePasteButton(id button, bool hover, bool pressed);
static void clipSelectSeparator(int index);
static void clipStyleCustomField(void);
static void clipResetPasteHover(void) {
    clipPasteHover = false;
    if (clip.pasteButton)
        clipStylePasteButton(clip.pasteButton, false, false);
}

static void clipClosePanel(bool restoreApp) {
    if (!clip.visible)
        return;
    clip.visible = false;
    clip.marked = 0;
    while (clip.filterCount)
        clipRemoveFilter(clip.filterCount - 1);
    clipSelectSeparator(0);
    ONE(void, clip.customField, "setStringValue:", id, STR(""));
    clip.preview = clip.combined = clip.previewFailed = false;
    if (clip.previewID) {
        ONE(void, GET(clip.previewScroll, "documentView"), "setString:", id, STR(""));
        clip.previewID = 0;
    }
    clip.openGen++;
    if (clip.keyMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, clip.keyMonitor);
        clip.keyMonitor = NULL;
    }
    if (clip.outsideMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, clip.outsideMonitor);
        clip.outsideMonitor = NULL;
    }
    if (clip.resignObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, clip.resignObserver);
        clip.resignObserver = NULL;
    }
    if (clip.resignKeyObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, clip.resignKeyObserver);
        clip.resignKeyObserver = NULL;
    }
    clipResetPasteHover();
    if (clip.panel)
        ONE(void, clip.panel, "orderOut:", id, NULL);
    if (clip.suspendedKeys) {
        clip.suspendedKeys = false;
        if (!quitting && !captureRunning()) {
            char restore[sizeof boundMode];
            strlcpy(restore, boundMode[0] ? boundMode : "main", sizeof restore);
            mode(restore);
        }
    }
    id prev = clip.prevApp;
    clip.prevApp = NULL;
    if (prev) {
        if (restoreApp)
            ONE(BOOL, prev, "activateWithOptions:", unsigned long, 0);
        MSG(void, prev, "release");
    }
    trimMemory();
}
