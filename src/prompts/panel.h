#pragma once

enum {
    PmPromptWidth = 640,
    PmHeaderH = SwHeaderH,

    PmVisibleRows = 6,
    PmPreviewStripH = 58,
    PmFullPreviewH = 220,
    PmEditorBodyH = 248,
    PmFoldersBodyH = 236,

    PmFootH = SwFootH,
    PmEditorFootH = 38,
    PmMaxQuery = 128,
};

typedef struct {
    unsigned long location;
    unsigned long length;
} PmRange;

typedef enum {
    PmPageLibrary = 0,
    PmPagePreview = 1,
    PmPageEditor = 2,
    PmPageFolders = 3,
    PmPageInput = 4,
} PmPage;

typedef struct {
    PromptAnswer answer;
    id field, label;
} PmInputRow;

static id pmAnswerField(PromptAnswer *answer) { return ((PmInputRow *)answer)->field; }

typedef struct {
    PromptStore store;
    id variableType, variablePopover, variableName, variableDefault;
    id formScroll, formDocument;
    int inputCount;
    size_t previewOffset;
    PromptDraft draft;
    bool loaded;
    bool visible;
    bool suspendedKeys;
    PmPage page;
    PromptMatch matches[PromptMaxItems];
    int matchCount;
    int selected;
    int scrollOffset;
    double scrollRemainder;
    int hoverRow;
    id triggerAttrs, triggerOffAttrs, chipRemove[16], appMode, conflictLabel;
    TriggerIndex testIndex;
    PmRange testRange;
    id previewDestination;
    bool testing, ruleConflict;
    char query[PmMaxQuery];
    char filterId[PromptIdLen], filterName[PromptFolderNameMax];
    id filterBtn, moreBtn, backBtn, resolvedScroll, resolvedText, inputSep;
    PmPage inputOrigin;

    double previewHeight;

    // Inline confirmation states (no modal windows)
    int deletingIndex;       // >= 0 when confirming prompt delete in library
    int deletingFolderIndex; // >= 0 when confirming folder delete
    bool confirmingLeave;    // true when leaving editor with unsaved changes
    bool snippets, advanced, styledSnippets, styled;
    id ruleFields[3], ruleLabels[3], options[4], advancedBtn;
    id chipScroll, chipWrap, chipBtns[16], chipAddBtn, chipEditBox, chipEditField;
    int chipCount, chipEditIndex, chipFocusIndex;
    char chips[16][64];
    id appsBtn, excludeBtn, appPopover, appSearchField, appTable, appDoneBtn, appClearBtn;
    int appPickerTarget;
    id appCatalog, appFiltered;
    PmRange varEditRange;
    bool varAutoPending;
    double editorContentH;
    TriggerRule originalRule;
    bool editorDirty;
    bool editorIsNew;
    bool editorHasRestoredDraft;
    bool editorPinned;
    char editingId[PromptIdLen];
    char editorFolderId[PromptIdLen];
    char editorIcon[PromptIconMax];
    char editorOrigTitle[PromptTitleMax];
    char editorOrigFolderId[PromptIdLen];
    char *editorOrigContent;

    // Folder inline creation/rename state
    bool creatingFolderFromEditor;
    int renamingFolderIndex;
    int selectedFolderRow;

    // Context captured when opening Prompt Manager for variable resolution
    id prevApp; // retained NSRunningApplication
    char *capturedSelection;
    char *capturedClipboard;
    char capturedApp[128];

    // Pending {{input}} resolution
    PromptAnswer *answers, *currentAnswer;

    int pendingIndex;
    bool pendingCopyOnly;

    // Lifecycle & views
    uint64_t openGen;
    double anchorTopY;
    id (*pasteboardFn)(void);
    void (*pasteFn)(void);
    void (*insertTextFn)(const char *utf8); // test hook

    id panel, fxView, searchIcon, headerPipe, searchField, headerTitle, plusBtn, closeBtn, headerSep;
    id listWrap, listView, scroller, previewStrip, footSep, hintLabel;
    id fullPreviewWrap, fullPreviewScroll, fullPreviewText, fullPreviewMeta, previewScope;
    id editorWrap, editorTitle, editorFolderBtn, editorSep, editorScroll, editorText, editorPlaceholder, editorVarBtn,
        editorStatus;
    id editorCancelBtn, editorSaveBtn, editorDiscardBtn, editorKeepDraftBtn;
    id foldersWrap, foldersField, foldersAddBtn, foldersScroll, foldersList, foldersBackBtn;
    id inputWrap, inputLabel, inputScroll, inputText, inputCancelBtn, inputConfirmBtn;
    id target, keyMonitor, outsideMonitor, resignObserver, resignKeyObserver;

    // Cached text attrs & symbols
    id titleAttrs, titleSelAttrs, folderAttrs, emptyAttrs, createAttrs, previewAttrs, metaAttrs, pillAttrs, pinAttrs;
    id iconCache; // retained NSMutableDictionary
    bool saveBtnHover;
    bool inputBtnHover;
    bool dirtyApplyingTokens;
    bool tokenTimerPending;
    bool suppressSearchEvent;
    bool indicesInit;
    int menuPromptIndex;
} PromptUI;

static PromptUI pm;

static void pmInitIndices(void) {
    if (pm.indicesInit)
        return;
    pm.indicesInit = true;
    pm.hoverRow = -1;
    pm.deletingIndex = -1;
    pm.deletingFolderIndex = -1;
    pm.renamingFolderIndex = -1;
    pm.pendingIndex = -1;
}

static double pmRowHeight(void) { return SwRowH; }
static double pmWidth(void) { return PmPromptWidth; }
static bool pmStripVisible(void) { return pm.matchCount && (pm.filterId[0] || pm.query[0]); }
static char kPmVarAssocKey;
static char kPmVarAttrName[] = "OrbitPromptVar";
static void pmUpdateAdaptiveEditorHeight(void);
static void pmRenderPreview(const PromptItem *it);

static const char *const pmLibraryHint =
    "↵ Insert                              Tab Preview                              ⌘E Edit";
static const char *const pmEmptyHint = "↵ New   ⌘⇧N Folders   Esc Close";
static const char *const pmNoMatchHint = "↵ Create from Search   Esc Clear";
static const char *const pmPreviewHint = "↵ Insert                     ⌘E Edit                     Esc Back";
static const char *const pmFoldersHint = "↵ Create / Save   ⌘↑↓ Reorder   ⌘⌫ Delete   Esc Back";

static void pmEnsureLoaded(void);
static void pmSaveStore(void);
static void pmLayoutPanel(void);
static void pmRuleLayout(double height);
static void pmRefreshRuleFields(void);
static int pmSelectedStoreIndex(void);
static void pmRefreshFolderButton(void);
static void pmRebuildFilter(const char *keepId);
static void pmShowPage(PmPage page);
static void pmClosePanel(bool restoreApp);
static void pmOpenEditorForNew(const char *initialTitle, const char *initialContent, const char *folderId,
                               bool restoreDraft);
static void pmOpenEditorForIndex(int index, bool restoreDraft);
static void pmCommitPrompt(int storeIndex, bool copyOnly, bool continuingInput);
static void pmShowFolderMenu(id sender, bool forMove, int moveIndex);
static void pmShowVarMenu(id sender);
static void pmShowContextMenu(int storeIndex, CGPoint viewPt);
static void pmShowPlusMenu(id sender);
static void pmImportDialog(void);
static void pmExportDialog(int singleIndex);
static id pmActionBtnBg(bool hover, bool pressed, bool enabled);
static void pmStyleActionBtn(id btn, bool hover, bool pressed);
static void pmRefreshEditorSaveBtn(void);
static void pmSetHint(const char *text, bool isError);
static void pmSetEditorDraftState(void);
static char *pmSerializeEditorText(void);
static id pmBuildAttributedWithTokens(const char *text, double fontSize, id textColor);
static void pmUpdatePreviewStrip(void);
static void pmApplyTokensToEditorIfNeeded(void);

// --- Storage helpers ---
static const char *pmHome(void) {
    const char *h = getenv("HOME");
    return (h && h[0]) ? h : NULL;
}

static void pmEnsureLoaded(void) {
    pmInitIndices();
    if (pm.loaded)
        return;
    pm.loaded = true;
    promptsStoreInit(&pm.store);
    const char *h = pmHome();
    if (h) {
        promptsStoreLoad(&pm.store, h);
        promptsDraftLoad(&pm.draft, h);
    }
}

static void pmSaveStore(void) {
    const char *h = pmHome();
    if (h && !promptsStoreSave(&pm.store, h))
        pmSetHint("Could not save prompts locally.", true);
}

static void pmSaveDraftDisk(void) {
    const char *h = pmHome();
    if (!h)
        return;
    if (pm.draft.active)
        promptsDraftSave(&pm.draft, h);
    else
        promptsDraftClear(h);
}

static id pmCurrentPasteboard(void) { return pm.pasteboardFn ? pm.pasteboardFn() : clipCurrentPasteboard(); }

static char *pmCopyNSString(id ns) {
    if (!ns)
        return NULL;
    const char *u = MSG(const char *, ns, "UTF8String");
    return u ? strdup(u) : NULL;
}

// --- Context capture (selection, clipboard, app name) ---
static AXUIElementRef pmFocusedElement(pid_t pid) {
    if (pid <= 0 || pid == getpid())
        return NULL;
    AXUIElementRef appEl = AXUIElementCreateApplication(pid);
    if (!appEl)
        return NULL;
    AXUIElementSetMessagingTimeout(appEl, .08);
    AXUIElementRef focused = NULL;
    AXUIElementCopyAttributeValue(appEl, kAXFocusedUIElementAttribute, (CFTypeRef *)&focused);
    CFRelease(appEl);
    if (focused)
        AXUIElementSetMessagingTimeout(focused, .08);
    return focused;
}

static char *pmSelectedText(AXUIElementRef focused) {
    char *result = NULL;
    if (focused) {
        CFTypeRef val = NULL;
        if (AXUIElementCopyAttributeValue(focused, kAXSelectedTextAttribute, &val) == kAXErrorSuccess && val) {
            if (CFGetTypeID(val) == CFStringGetTypeID()) {
                CFIndex len = CFStringGetLength((CFStringRef)val);
                if (len > 0 && len <= PromptContentMax) {
                    CFIndex maxBytes = CFStringGetMaximumSizeForEncoding(len, kCFStringEncodingUTF8) + 1;
                    char *buf = malloc((size_t)maxBytes);
                    if (buf && CFStringGetCString((CFStringRef)val, buf, maxBytes, kCFStringEncodingUTF8))
                        result = buf;
                    else
                        free(buf);
                }
            }
            CFRelease(val);
        }
    }
    return result;
}

static void pmClearCapturedContext(void) {
    free(pm.capturedSelection);
    pm.capturedSelection = NULL;
    free(pm.capturedClipboard);
    pm.capturedClipboard = NULL;
    pm.capturedApp[0] = '\0';
}

static void pmCaptureContext(id prevApp) {
    pmClearCapturedContext();
    if (prevApp) {
        pid_t pid = MSG(pid_t, prevApp, "processIdentifier");
        if (pm.pendingIndex < 0) {
            AXUIElementRef focused = pmFocusedElement(pid);
            pm.capturedSelection = pmSelectedText(focused);
            if (focused)
                CFRelease(focused);
        }
        id name = GET(prevApp, "localizedName");
        if (name) {
            const char *u = MSG(const char *, name, "UTF8String");
            if (u)
                strlcpy(pm.capturedApp, u, sizeof pm.capturedApp);
        }
    }
    if (pm.pendingIndex >= 0 && pm.pendingIndex < pm.store.count &&
        !strstr(pm.store.items[pm.pendingIndex].content, "{{clipboard}}"))
        return;
    id pb = pmCurrentPasteboard();
    if (pb) {
        id str = ONE(id, pb, "stringForType:", id, STR("public.utf8-plain-text"));
        if (!str)
            str = ONE(id, pb, "stringForType:", id, STR("NSStringPboardType"));
        if (str && MSG(unsigned long, str, "length") <= PromptContentMax)
            pm.capturedClipboard = pmCopyNSString(str);
    }
}

// --- Styling & cached resources ---
static void pmRebuildAttrs(void) {
    id *slots[] = {&pm.triggerAttrs, &pm.triggerOffAttrs, &pm.titleAttrs,  &pm.titleSelAttrs,
                   &pm.folderAttrs,  &pm.emptyAttrs,      &pm.createAttrs, &pm.previewAttrs,
                   &pm.metaAttrs,    &pm.pillAttrs,       &pm.pinAttrs};
    for (size_t i = 0; i < sizeof slots / sizeof *slots; i++) {
        if (*slots[i]) {
            MSG(void, *slots[i], "release");
            *slots[i] = NULL;
        }
    }
    pm.titleAttrs = clipAttrsRetained(12.5, -0.05, uiInkColor(0.90), false);
    pm.titleSelAttrs = clipAttrsRetained(12.5, 0.15, uiInkColor(0.96), false);
    pm.folderAttrs = clipAttrsRetained(11., 0., uiInkColor(.8), false);
    pm.triggerAttrs = MSG(id, pm.folderAttrs, "mutableCopy");
    id mono = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 11.5, 0.);
    ((void (*)(id, SEL, id, id))objc_msgSend)(pm.triggerAttrs, sel_registerName("setObject:forKey:"), mono,
                                              NSFontAttributeName);
    pm.triggerOffAttrs = MSG(id, pm.triggerAttrs, "mutableCopy");
    ((void (*)(id, SEL, id, id))objc_msgSend)(pm.triggerOffAttrs, sel_registerName("setObject:forKey:"),
                                              uiInkColor(.48), NSForegroundColorAttributeName);
    pm.emptyAttrs = clipAttrsRetained(12.5, -0.05, uiInkColor(0.55), false);
    pm.createAttrs = clipAttrsRetained(12.0, 0.15, GET(CLS("NSColor"), "whiteColor"), false);
    pm.previewAttrs = clipAttrsRetained(12., -0.05, uiInkColor(0.76), false);
    pm.metaAttrs = clipAttrsRetained(10.5, 0., uiInkColor(0.48), false);
    pm.pillAttrs = clipAttrsRetained(11.0, 0.12, clipRgba(0.95, 0.97, 1.0, 0.98), false);
    pm.pinAttrs = clipAttrsRetained(9.5, 0.25, GET(CLS("NSColor"), "systemBlueColor"), false);
    if (!pm.iconCache)
        pm.iconCache = GET(CLS("NSMutableDictionary"), "new");
    else
        MSG(void, pm.iconCache, "removeAllObjects");
}

static void pmEnsureAttrs(void) {
    if (pm.titleAttrs)
        return;
    pmRebuildAttrs();
}

static id pmCachedIcon(const char *symName, double size, double alpha) {
    pmEnsureAttrs();
    if (!symName || !symName[0])
        symName = "doc.text";
    char key[80];
    snprintf(key, sizeof key, "%s_%.1f_%.2f", symName, size, alpha);
    id k = STR(key);
    id img = ONE(id, pm.iconCache, "objectForKey:", id, k);
    if (img)
        return img;
    id sym = clipSymbol(symName, symName, size, 0.05);
    if (!sym)
        sym = clipSymbol("doc.text", "Prompt", size, 0.05);
    if (sym) {
        id cfg =
            ONE(id, CLS("NSImageSymbolConfiguration"), "configurationWithHierarchicalColor:", id, uiInkColor(alpha));
        id tinted = ONE(id, sym, "imageWithSymbolConfiguration:", id, cfg);
        img = tinted ? tinted : sym;
        ((void (*)(id, SEL, id, id))objc_msgSend)(pm.iconCache, sel_registerName("setObject:forKey:"), img, k);
    }
    return img;
}

static void pmRefreshLayerColors(void) {
    if (!pm.panel || !pm.fxView)
        return;
    // Set appearance before calling setTextColor/rebuildAttrs.
    id appearance = GET(pm.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      pmRebuildAttrs();
      for (int i = 0; i < 3; i++)
          ONE(void, pm.ruleLabels[i], "setTextColor:", id, uiInkColor(.72));
      ONE(void, pm.advancedBtn, "setContentTintColor:", id, uiInkColor(.72));
      ONE(void, GET(pm.fxView, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.10), "CGColor"));
      CGColorRef sep = MSG(CGColorRef, uiInkColor(0.07), "CGColor");
      if (pm.headerSep)
          ONE(void, GET(pm.headerSep, "layer"), "setBackgroundColor:", CGColorRef, sep);
      if (pm.footSep)
          ONE(void, GET(pm.footSep, "layer"), "setBackgroundColor:", CGColorRef, sep);
      if (pm.editorSep)
          ONE(void, GET(pm.editorSep, "layer"), "setBackgroundColor:", CGColorRef, sep);
      if (pm.headerPipe)
          ONE(void, GET(pm.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.14), "CGColor"));
      if (pm.closeBtn)
          ONE(void, pm.closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
      if (pm.plusBtn)
          ONE(void, pm.plusBtn, "setContentTintColor:", id, uiInkColor(0.65));
      if (pm.editorFolderBtn)
          ONE(void, pm.editorFolderBtn, "setContentTintColor:", id, uiInkColor(0.80));
      if (pm.editorVarBtn)
          ONE(void, pm.editorVarBtn, "setContentTintColor:", id, uiInkColor(0.76));
      if (pm.editorCancelBtn)
          ONE(void, pm.editorCancelBtn, "setContentTintColor:", id, uiInkColor(0.58));
      if (pm.inputCancelBtn)
          ONE(void, pm.inputCancelBtn, "setContentTintColor:", id, uiInkColor(0.58));
      if (pm.searchField)
          ONE(void, pm.searchField, "setTextColor:", id, uiInkColor(0.92));
      if (pm.headerTitle)
          ONE(void, pm.headerTitle, "setTextColor:", id, uiInkColor(0.92));
      if (pm.editorTitle)
          ONE(void, pm.editorTitle, "setTextColor:", id, uiInkColor(0.94));
      if (pm.editorStatus)
          ONE(void, pm.editorStatus, "setTextColor:", id, uiInkColor(0.48));
      if (pm.foldersField) {
          ONE(void, pm.foldersField, "setTextColor:", id, uiInkColor(0.92));
          id fl = GET(pm.foldersField, "layer");
          if (fl) {
              ONE(void, fl, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.06), "CGColor"));
              ONE(void, fl, "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(0.12), "CGColor"));
          }
      }
      if (pm.foldersAddBtn) {
          id al = GET(pm.foldersAddBtn, "layer");
          if (al) {
              ONE(void, al, "setBackgroundColor:", CGColorRef,
                  MSG(CGColorRef, pmActionBtnBg(false, false, true), "CGColor"));
              ONE(void, al, "setBorderColor:", CGColorRef,
                  MSG(CGColorRef, clipRgba(0.45, 0.65, 0.95, 0.30), "CGColor"));
          }
          ONE(void, pm.foldersAddBtn, "setContentTintColor:", id, GET(CLS("NSColor"), "whiteColor"));
      }
      if (pm.editorPlaceholder)
          ONE(void, pm.editorPlaceholder, "setTextColor:", id, uiInkColor(0.36));
      if (pm.foldersBackBtn)
          ONE(void, pm.foldersBackBtn, "setContentTintColor:", id, uiInkColor(0.62));
      if (pm.fullPreviewMeta)
          ONE(void, pm.fullPreviewMeta, "setNeedsDisplay:", BOOL, YES);
      ONE(void, GET(pm.inputSep, "layer"), "setBackgroundColor:", CGColorRef, sep);
      ONE(void, GET(pm.filterBtn, "layer"), "setBackgroundColor:", CGColorRef,
          MSG(CGColorRef, orbitPanelBlue(.24), "CGColor"));
      if (pm.inputLabel)
          ONE(void, pm.inputLabel, "setTextColor:", id, uiInkColor(0.65));
      if (pm.inputText)
          ONE(void, pm.inputText, "setTextColor:", id, uiInkColor(0.92));
      if (pm.hintLabel)
          ONE(void, pm.hintLabel, "setTextColor:", id, uiInkColor(.72));
      if (pm.inputScroll) {
          id box = GET(pm.inputScroll, "superview");
          if (box && box != pm.inputWrap) {
              ONE(void, GET(box, "layer"), "setBorderColor:", CGColorRef,
                  MSG(CGColorRef, GET(CLS("NSColor"), "systemBlueColor"), "CGColor"));
              ONE(void, GET(box, "layer"), "setBackgroundColor:", CGColorRef,
                  MSG(CGColorRef,
                      ONE(id, GET(CLS("NSColor"), "quaternaryLabelColor"), "colorWithAlphaComponent:", double, 0.16),
                      "CGColor"));
          }
      }
      if (pm.editorText && pm.page == PmPageEditor) {
          ONE(void, pm.editorText, "setTextColor:", id, uiInkColor(0.92));
          char *cur = pmSerializeEditorText();
          if (cur) {
              id storage = GET(pm.editorText, "textStorage");
              pm.dirtyApplyingTokens = true;
              ((void (*)(id, SEL, id))objc_msgSend)(storage, sel_registerName("setAttributedString:"),
                                                    pmBuildAttributedWithTokens(cur, 13.0, uiInkColor(0.92)));
              pm.dirtyApplyingTokens = false;
              free(cur);
          }
      }
      if (pm.fullPreviewText && pm.page == PmPagePreview && !pm.testing) {
          int idx = pmSelectedStoreIndex();
          if (idx >= 0)
              pmRenderPreview(&pm.store.items[idx]);
      }
      if (pm.editorFolderBtn)
          pmRefreshFolderButton();
      pmRefreshRuleFields();
      if (pm.saveBtnHover)
          pmStyleActionBtn(pm.editorSaveBtn, true, false);
      else
          pmStyleActionBtn(pm.editorSaveBtn, false, false);
      pmStyleActionBtn(pm.inputConfirmBtn, pm.inputBtnHover, false);
      pmRefreshEditorSaveBtn();
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
    // Refresh panel colors when system appearance flips live.
    if (pm.fxView)
        ONE(void, pm.fxView, "setNeedsDisplay:", BOOL, YES);
    if (pm.fullPreviewWrap)
        ONE(void, pm.fullPreviewWrap, "setNeedsDisplay:", BOOL, YES);
    if (pm.editorWrap)
        ONE(void, pm.editorWrap, "setNeedsDisplay:", BOOL, YES);
    if (pm.foldersWrap)
        ONE(void, pm.foldersWrap, "setNeedsDisplay:", BOOL, YES);
    if (pm.inputWrap)
        ONE(void, pm.inputWrap, "setNeedsDisplay:", BOOL, YES);
    if (pm.listView)
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
    if (pm.previewStrip && pmStripVisible())
        ONE(void, pm.previewStrip, "setNeedsDisplay:", BOOL, YES);
}

static void pmSetHint(const char *text, bool isError) {
    if (pm.page == PmPageEditor && pm.editorStatus) {
        ONE(void, pm.editorStatus, "setStringValue:", id, STR(text ? text : ""));
        ONE(void, pm.editorStatus, "setTextColor:", id,
            isError ? GET(CLS("NSColor"), "systemOrangeColor") : GET(CLS("NSColor"), "secondaryLabelColor"));
        return;
    }
    if (!pm.hintLabel)
        return;
    ONE(void, pm.hintLabel, "setStringValue:", id, STR(text ? text : ""));
    ONE(void, pm.hintLabel, "setTextColor:", id,
        isError ? GET(CLS("NSColor"), "systemOrangeColor") : GET(CLS("NSColor"), "secondaryLabelColor"));
}

static id pmActionBtnBg(bool hover, bool pressed, bool enabled) {
    if (!enabled)
        return clipRgba(0.22, 0.37, 0.54, 0.45);
    return pressed ? clipRgba(0.18, 0.31, 0.58, 1.0)
           : hover ? clipRgba(0.26, 0.49, 0.90, 1.0)
                   : clipRgba(0.21, 0.43, 0.84, 1.0);
}

static void pmStyleActionBtn(id btn, bool hover, bool pressed) {
    if (!btn)
        return;
    bool enabled = MSG(BOOL, btn, "isEnabled");
    id layer = GET(btn, "layer");
    if (!layer)
        return;
    ONE(void, layer, "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, pmActionBtnBg(hover, pressed, enabled), "CGColor"));
    ONE(void, layer, "setBorderColor:", CGColorRef,
        MSG(CGColorRef, clipRgba(0.45, 0.65, 0.95, enabled ? (hover ? 0.45 : 0.25) : 0.12), "CGColor"));
    ONE(void, btn, "setContentTintColor:", id,
        enabled ? GET(CLS("NSColor"), "whiteColor") : clipRgba(1.0, 1.0, 1.0, 0.55));
}

static void pmBtnTracking(id self, SEL cmd) {
    (void)cmd;
    id areas = GET(self, "trackingAreas");
    for (unsigned long i = 0, n = MSG(unsigned long, areas, "count"); i < n; i++)
        ONE(void, self, "removeTrackingArea:", id, ONE(id, areas, "objectAtIndex:", unsigned long, i));
    unsigned long opts = 0x01 | 0x80 | 0x200;
    id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        GET(CLS("NSTrackingArea"), "alloc"), sel_registerName("initWithRect:options:owner:userInfo:"),
        rect(self, "bounds"), opts, self, NULL);
    ONE(void, self, "addTrackingArea:", id, area);
    MSG(void, area, "release");
}

static void pmBtnEntered(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    if (self == pm.editorSaveBtn)
        pm.saveBtnHover = true;
    else if (self == pm.inputConfirmBtn)
        pm.inputBtnHover = true;
    pmStyleActionBtn(self, true, false);
}

static void pmBtnExited(id self, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    if (self == pm.editorSaveBtn)
        pm.saveBtnHover = false;
    else if (self == pm.inputConfirmBtn)
        pm.inputBtnHover = false;
    pmStyleActionBtn(self, false, false);
}

static void pmBtnMouseDown(id self, SEL cmd, id ev) {
    pmStyleActionBtn(self, true, true);
    struct objc_super sup = {self, CLS("NSButton")};
    ((void (*)(struct objc_super *, SEL, id))objc_msgSendSuper)(&sup, cmd, ev);
    bool hover = self == pm.editorSaveBtn ? pm.saveBtnHover : pm.inputBtnHover;
    pmStyleActionBtn(self, hover, false);
}

static id pmMakePrimaryButton(CGRect frame, const char *title, const char *action) {
    Class cls = CLS("OrbitPromptActionBtn");
    if (!cls) {
        cls = objc_allocateClassPair(CLS("NSButton"), "OrbitPromptActionBtn", 0);
        class_addMethod(cls, sel_registerName("updateTrackingAreas"), (IMP)pmBtnTracking, "v@:");
        class_addMethod(cls, sel_registerName("mouseEntered:"), (IMP)pmBtnEntered, "v@:@");
        class_addMethod(cls, sel_registerName("mouseExited:"), (IMP)pmBtnExited, "v@:@");
        class_addMethod(cls, sel_registerName("mouseDown:"), (IMP)pmBtnMouseDown, "v@:@");
        objc_registerClassPair(cls);
    }
    id b = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)cls, sel_registerName("buttonWithTitle:target:action:"),
                                                        STR(title), pm.target, sel_registerName(action));
    ONE(void, b, "setFrame:", CGRect, frame);
    ONE(void, b, "setBordered:", BOOL, NO);
    ONE(void, b, "setWantsLayer:", BOOL, YES);
    ONE(void, b, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        12., 0.15));
    id layer = GET(b, "layer");
    ONE(void, layer, "setCornerRadius:", double, 6.);
    ONE(void, layer, "setBorderWidth:", double, 0.75);
    pmStyleActionBtn(b, false, false);
    return b;
}

static id pmMakeFlatButton(CGRect frame, const char *title, const char *action, double size, id tint) {
    id b = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)((id)CLS("NSButton"),
                                                        sel_registerName("buttonWithTitle:target:action:"), STR(title),
                                                        pm.target, sel_registerName(action));
    ONE(void, b, "setFrame:", CGRect, frame);
    ONE(void, b, "setBordered:", BOOL, NO);
    ONE(void, b, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, size));
    ONE(void, b, "setContentTintColor:", id, tint);
    return b;
}

static id pmMakeHairline(void) {
    id v = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, pmWidth(), 1));
    ONE(void, v, "setWantsLayer:", BOOL, YES);
    return v;
}

// --- Inline Variable Token Attachment Cell ---
static void pmInputLabel(const char *name, char *label, size_t size) {
    size_t n = promptsUtf8Trim(name, strcspn(name, "|"), size - 1);
    if (!n) {
        strlcpy(label, "Input", size);
        return;
    }
    memcpy(label, name, n);
    label[n] = 0;
}

static id pmCellLabel(id cell) {
    id name = objc_getAssociatedObject(cell, &kPmVarAssocKey);
    if (!name)
        return STR("Variable");
    const char *n = MSG(const char *, name, "UTF8String");
    if (!n)
        return STR("Variable");
    if (!strncmp(n, "input:", 6) && n[6]) {
        char buf[80];
        pmInputLabel(n + 6, buf, sizeof buf);
        return STR(buf);
    }
    const PromptVar *v = promptsVarFind(n, strlen(n));
    return STR(v ? v->label : n);
}

static CGSize pmVarCellSize(id self, SEL cmd) {
    (void)cmd;
    pmEnsureAttrs();
    id label = pmCellLabel(self);
    CGSize sz = ONE(CGSize, label, "sizeWithAttributes:", id, pm.pillAttrs);
    return CGSizeMake(ceil(sz.width) + 14.0, 17.0);
}

static CGPoint pmVarCellBaseline(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return CGPointMake(0.0, -3.0);
}

static void pmVarCellDraw(id self, SEL cmd, CGRect frame, id controlView) {
    (void)cmd;
    (void)controlView;
    pmEnsureAttrs();
    CGRect pill = CGRectInset(frame, 1.0, 0.0);
    id bg = clipRgba(0.24, 0.43, 0.78, 0.90);
    id border = clipRgba(0.55, 0.74, 1.0, 0.32);
    id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
        (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pill, 4.5, 4.5);
    MSG(void, bg, "setFill");
    MSG(void, path, "fill");
    MSG(void, border, "setStroke");
    ONE(void, path, "setLineWidth:", double, 0.5);
    MSG(void, path, "stroke");

    id label = pmCellLabel(self);
    CGSize sz = ONE(CGSize, label, "sizeWithAttributes:", id, pm.pillAttrs);
    double ty = round(pill.origin.y + (pill.size.height - sz.height) * 0.5);
    CGRect tr = CGRectMake(round(pill.origin.x + (pill.size.width - sz.width) * 0.5), ty, ceil(sz.width) + 1.0,
                           ceil(sz.height) + 1.0);
    ((void (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        label, sel_registerName("drawWithRect:options:attributes:context:"), tr, 1UL, pm.pillAttrs, NULL);
}

static id pmMakeVarAttachment(const char *varName, double fontSize, id textColor) {
    Class cellCls = CLS("OrbitPromptVarCell");
    if (!cellCls) {
        cellCls = objc_allocateClassPair(CLS("NSTextAttachmentCell"), "OrbitPromptVarCell", 0);
        class_addMethod(cellCls, sel_registerName("cellSize"), (IMP)pmVarCellSize, "{CGSize=dd}@:");
        class_addMethod(cellCls, sel_registerName("cellBaselineOffset"), (IMP)pmVarCellBaseline, "{CGPoint=dd}@:");
        class_addMethod(cellCls, sel_registerName("drawWithFrame:inView:"), (IMP)pmVarCellDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}@");
        objc_registerClassPair(cellCls);
    }
    id cell = GET(cellCls, "new");
    id nameNS = STR(varName);
    objc_setAssociatedObject(cell, &kPmVarAssocKey, nameNS, OBJC_ASSOCIATION_COPY_NONATOMIC);
    id att = GET(CLS("NSTextAttachment"), "new");
    ONE(void, att, "setAttachmentCell:", id, cell);
    MSG(void, cell, "release");

    id astr = ONE(id, CLS("NSAttributedString"), "attributedStringWithAttachment:", id, att);
    id m = MSG(id, astr, "mutableCopy");
    MSG(void, att, "release");

    PmRange full = {0, MSG(unsigned long, m, "length")};
    id font = ONE(id, CLS("NSFont"), "systemFontOfSize:", double, fontSize);
    ((void (*)(id, SEL, id, id, PmRange))objc_msgSend)(m, sel_registerName("addAttribute:value:range:"),
                                                       STR(kPmVarAttrName), nameNS, full);
    ((void (*)(id, SEL, id, id, PmRange))objc_msgSend)(m, sel_registerName("addAttribute:value:range:"),
                                                       NSFontAttributeName, font, full);
    if (textColor)
        ((void (*)(id, SEL, id, id, PmRange))objc_msgSend)(m, sel_registerName("addAttribute:value:range:"),
                                                           NSForegroundColorAttributeName, textColor, full);
    return MSG(id, m, "autorelease");
}

static id pmBuildAttributedWithTokens(const char *text, double fontSize, id textColor) {
    id out = MSG(id, GET(CLS("NSMutableAttributedString"), "new"), "autorelease");
    if (!text || !text[0])
        return out;
    id font = ONE(id, CLS("NSFont"), "systemFontOfSize:", double, fontSize);
    id pstyle = MSG(id, GET(CLS("NSMutableParagraphStyle"), "new"), "autorelease");
    ONE(void, pstyle, "setLineSpacing:", double, 4.0);
    id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName, NSParagraphStyleAttributeName};
    id vals[] = {font, textColor ? textColor : uiInkColor(0.92), pstyle};
    id attrs = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 3);

    const char *p = text;
    while (*p) {
        const char *open = strstr(p, "{{");
        if (!open) {
            id chunk = ((id (*)(id, SEL, id, id))objc_msgSend)(
                GET(CLS("NSAttributedString"), "alloc"), sel_registerName("initWithString:attributes:"), STR(p), attrs);
            ONE(void, out, "appendAttributedString:", id, chunk);
            MSG(void, chunk, "release");
            break;
        }
        if (open > p) {
            size_t len = (size_t)(open - p);
            char *tmp = malloc(len + 1);
            if (tmp) {
                memcpy(tmp, p, len);
                tmp[len] = '\0';
                id chunk = ((id (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSAttributedString"), "alloc"),
                                                                   sel_registerName("initWithString:attributes:"),
                                                                   STR(tmp), attrs);
                ONE(void, out, "appendAttributedString:", id, chunk);
                MSG(void, chunk, "release");
                free(tmp);
            }
        }
        const char *close = strstr(open + 2, "}}");
        if (close) {
            const char *vstart = open + 2;
            size_t vlen = (size_t)(close - vstart);
            bool isNamedInput = vlen > 6 && !memcmp(vstart, "input:", 6);
            const PromptVar *v = isNamedInput ? promptsVarFind("input", 5) : promptsVarFind(vstart, vlen);
            if (v) {
                char *named = isNamedInput ? strndup(vstart, vlen) : NULL;
                ONE(void, out, "appendAttributedString:", id,
                    pmMakeVarAttachment(named ? named : v->name, fontSize, textColor));
                free(named);
                p = close + 2;
                continue;
            }
        }
        id brace = ((id (*)(id, SEL, id, id))objc_msgSend)(
            GET(CLS("NSAttributedString"), "alloc"), sel_registerName("initWithString:attributes:"), STR("{{"), attrs);
        ONE(void, out, "appendAttributedString:", id, brace);
        MSG(void, brace, "release");
        p = open + 2;
    }
    return out;
}

static char *pmSerializeAttributed(id astr) {
    if (!astr)
        return strdup("");
    unsigned long len = MSG(unsigned long, astr, "length");
    if (!len)
        return strdup("");
    id out = GET(CLS("NSMutableString"), "new");
    id plain = GET(astr, "string");
    id varKey = STR(kPmVarAttrName);
    unsigned long i = 0;
    while (i < len) {
        PmRange eff = {0, 0};
        id varName = ((id (*)(id, SEL, id, unsigned long, PmRange *, PmRange))objc_msgSend)(
            astr, sel_registerName("attribute:atIndex:longestEffectiveRange:inRange:"), varKey, i, &eff,
            (PmRange){i, len - i});
        if (varName) {
            const char *vn = MSG(const char *, varName, "UTF8String");
            if (vn && (promptsVarFind(vn, strlen(vn)) || !strncmp(vn, "input:", 6))) {
                for (unsigned long k = 0; k < eff.length; k++) {
                    ONE(void, out, "appendString:", id, STR("{{"));
                    ONE(void, out, "appendString:", id, varName);
                    ONE(void, out, "appendString:", id, STR("}}"));
                }
            }
            i = eff.location + eff.length;
        } else {
            id sub = ((id (*)(id, SEL, PmRange))objc_msgSend)(plain, sel_registerName("substringWithRange:"), eff);
            if (sub) {
                // Strip orphaned NSAttachmentCharacter (U+FFFC) if any.
                id clean = ((id (*)(id, SEL, id, id))objc_msgSend)(
                    sub, sel_registerName("stringByReplacingOccurrencesOfString:withString:"), STR("\xEF\xBF\xBC"),
                    STR(""));
                ONE(void, out, "appendString:", id, clean);
            }
            i = eff.location + eff.length;
        }
    }
    char *res = pmCopyNSString(out);
    MSG(void, out, "release");
    return res ? res : strdup("");
}

static char *pmSerializeEditorText(void) {
    if (!pm.editorText)
        return strdup("");
    return pmSerializeAttributed(GET(pm.editorText, "textStorage"));
}

static void pmApplyTokensToEditorIfNeeded(void) {
    if (!pm.editorText || pm.dirtyApplyingTokens)
        return;
    id storage = GET(pm.editorText, "textStorage");
    if (!storage)
        return;
    id plain = GET(storage, "string");
    if (!plain || !ONE(BOOL, plain, "containsString:", id, STR("{{")))
        return;
    const char *raw = MSG(const char *, plain, "UTF8String");
    if (!raw)
        return;
    // Scan for any known {{var}} literal outside attachments.
    bool found = strstr(raw, "{{input:") != NULL;
    for (int i = 0; i < promptsVarCount(); i++) {
        if (strstr(raw, promptsVarAt(i)->token)) {
            found = true;
            break;
        }
    }
    if (!found)
        return;
    pm.dirtyApplyingTokens = true;
    PmRange curSel =
#ifdef __x86_64__
        ({
            PmRange r;
            ((void (*)(PmRange *, id, SEL))objc_msgSend_stret)(&r, pm.editorText, sel_registerName("selectedRange"));
            r;
        });
#else
        MSG(PmRange, pm.editorText, "selectedRange");
#endif
    long delta = 0;
    for (int i = 0; i < promptsVarCount(); i++) {
        const PromptVar *v = promptsVarAt(i);
        id tokNS = STR(v->token);
        for (;;) {
            id s = GET(storage, "string");
            PmRange r;
#ifdef __x86_64__
            ((void (*)(PmRange *, id, SEL, id))objc_msgSend_stret)(&r, s, sel_registerName("rangeOfString:"), tokNS);
#else
            r = ONE(PmRange, s, "rangeOfString:", id, tokNS);
#endif
            if (r.location == (unsigned long)LONG_MAX || r.length == 0)
                break;
            id pill = pmMakeVarAttachment(v->name, 13.0, uiInkColor(0.92));
            ((void (*)(id, SEL, PmRange, id))objc_msgSend)(
                storage, sel_registerName("replaceCharactersInRange:withAttributedString:"), r, pill);
            if (r.location < curSel.location)
                delta -= (long)(r.length - 1);
        }
    }
    for (;;) {
        id str = GET(storage, "string");
        const char *start = strstr(MSG(const char *, str, "UTF8String"), "{{input:");
        const char *end = start ? strstr(start + 8, "}}") : NULL;
        if (!end || end == start + 8)
            break;
        char *token = strndup(start, end + 2 - start);
        if (!token)
            break;
        PmRange range = ONE(PmRange, str, "rangeOfString:", id, STR(token));
        if (range.location < curSel.location && curSel.location < range.location + range.length) {
            free(token);
            break;
        }
        token[end - start] = 0;
        id pill = pmMakeVarAttachment(token + 2, 13, uiInkColor(.92));
        free(token);
        ((void (*)(id, SEL, PmRange, id))objc_msgSend)(
            storage, sel_registerName("replaceCharactersInRange:withAttributedString:"), range, pill);
        if (range.location < curSel.location)
            delta -= (long)range.length - 1;
    }
    long nextLoc = (long)curSel.location + delta;
    if (nextLoc < 0)
        nextLoc = 0;
    unsigned long totalLen = MSG(unsigned long, storage, "length");
    if ((unsigned long)nextLoc > totalLen)
        nextLoc = (long)totalLen;
    ONE(void, pm.editorText, "setSelectedRange:", PmRange, ((PmRange){(unsigned long)nextLoc, 0}));
    pm.dirtyApplyingTokens = false;
}

static void pmInsertVariableToken(const char *varName) {
    if (!pm.editorText || !varName)
        return;
    id storage = GET(pm.editorText, "textStorage");
    PmRange curSel =
#ifdef __x86_64__
        ({
            PmRange r;
            ((void (*)(PmRange *, id, SEL))objc_msgSend_stret)(&r, pm.editorText, sel_registerName("selectedRange"));
            r;
        });
#else
        MSG(PmRange, pm.editorText, "selectedRange");
#endif
    id pill = pmMakeVarAttachment(varName, 13.0, uiInkColor(0.92));
    ((void (*)(id, SEL, PmRange, id))objc_msgSend)(
        storage, sel_registerName("replaceCharactersInRange:withAttributedString:"), curSel, pill);
    ONE(void, pm.editorText, "setSelectedRange:", PmRange, ((PmRange){curSel.location + 1, 0}));
    ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorText);
    ONE(void, pm.editorPlaceholder, "setHidden:", BOOL, YES);
    pmUpdateAdaptiveEditorHeight();
    pmSetEditorDraftState();
}

// --- Filtering & Selection ---
static int pmSelectedStoreIndex(void) {
    if (pm.selected >= 0 && pm.selected < pm.matchCount)
        return pm.matches[pm.selected].index;
    return -1;
}

static void pmEnsureRowVisible(void) {
    if (pm.matchCount <= PmVisibleRows) {
        pm.scrollOffset = 0;
        return;
    }
    if (pm.selected < pm.scrollOffset)
        pm.scrollOffset = pm.selected;
    else if (pm.selected >= pm.scrollOffset + PmVisibleRows)
        pm.scrollOffset = pm.selected - PmVisibleRows + 1;
    int maxOff = pm.matchCount - PmVisibleRows;
    if (pm.scrollOffset > maxOff)
        pm.scrollOffset = maxOff;
    if (pm.scrollOffset < 0)
        pm.scrollOffset = 0;
}

static void pmSyncScroller(void) {
    if (!pm.scroller)
        return;
    int limit = pm.matchCount - PmVisibleRows;
    bool show = limit > 0 && pm.page == PmPageLibrary;
    ONE(void, pm.scroller, "setHidden:", BOOL, !show);
    if (show) {
        ONE(void, pm.scroller, "setKnobProportion:", double, (double)PmVisibleRows / pm.matchCount);
        ONE(void, pm.scroller, "setDoubleValue:", double, (double)pm.scrollOffset / limit);
    }
}

static void pmRebuildFilter(const char *keepId) {
    pm.matchCount = promptsFilter(&pm.store, pm.query, pm.matches, PromptMaxItems);
    {
        int count = 0;
        for (int i = 0; i < pm.matchCount; i++)
            if (pm.store.items[pm.matches[i].index].isSnippet == pm.snippets)
                pm.matches[count++] = pm.matches[i];
        pm.matchCount = count;
    }
    if (pm.filterId[0] && !promptsFolderName(&pm.store, pm.filterId)[0])
        pm.filterId[0] = 0;
    if (pm.filterId[0]) {
        int count = 0;
        for (int i = 0; i < pm.matchCount; i++)
            if (!strcmp(pm.store.items[pm.matches[i].index].folderId, pm.filterId))
                pm.matches[count++] = pm.matches[i];
        pm.matchCount = count;
    }
    int restored = -1;
    if (keepId && keepId[0]) {
        for (int i = 0; i < pm.matchCount; i++)
            if (!strcmp(pm.store.items[pm.matches[i].index].id, keepId)) {
                restored = i;
                break;
            }
    }
    if (restored >= 0)
        pm.selected = restored;
    else if (pm.selected >= pm.matchCount)
        pm.selected = pm.matchCount > 0 ? pm.matchCount - 1 : 0;
    if (pm.selected < 0)
        pm.selected = 0;
    pmEnsureRowVisible();
    pmSyncScroller();
    pmUpdatePreviewStrip();
    if (pm.page == PmPageLibrary)
        pmLayoutPanel();
}

// --- Layout ---
static double pmListHeight(void) {
    if (pm.matchCount == 0)
        return 92.0;
    int rows = pm.matchCount < PmVisibleRows ? pm.matchCount : PmVisibleRows;
    return rows * pmRowHeight() + 8.0;
}

static double pmBodyHeight(void) {
    switch (pm.page) {
    case PmPagePreview:
        return !pm.previewHeight ? PmFullPreviewH : pm.previewHeight;
    case PmPageEditor: {
        double chromeH = pm.advanced ? 168.0 : pm.snippets ? 112.0 : 48.;
        double body = fmax(162.0, fmin(240.0, pm.editorContentH > 0 ? pm.editorContentH + 22.0 : 132.0));
        return chromeH + body + 36.0 + (pm.snippets && pm.ruleConflict ? 20 : 0);
    }
    case PmPageFolders:
        return PmFoldersBodyH;
    case PmPageInput:
        return 112 + 72 * (pm.inputCount < 5 ? pm.inputCount : 5);
    default:
        return pmListHeight() + (pmStripVisible() ? PmPreviewStripH : 0);
    }
}

static double pmFooterHeight(void) {
    return (pm.page == PmPageEditor || pm.page == PmPageInput) ? PmEditorFootH : PmFootH;
}

static void pmLayoutPanel(void) {
    if (!pm.panel || !pm.fxView)
        return;
    double bodyH = pmBodyHeight();
    double footH = pmFooterHeight();
    double h = PmHeaderH + bodyH + footH;

    CGRect cur = rect(pm.panel, "frame");
    double top = pm.anchorTopY > 0 ? pm.anchorTopY : CGRectGetMaxY(cur);
    double y = top - h;
    CGRect vis = clipVisibleFrameFor(CGPointMake(CGRectGetMidX(cur), top));
    if (!CGRectIsEmpty(vis)) {
        if (y < CGRectGetMinY(vis) + 8)
            y = CGRectGetMinY(vis) + 8;
        if (y + h > CGRectGetMaxY(vis) - 8)
            y = CGRectGetMaxY(vis) - h - 8;
    }
    CGRect f = CGRectMake(cur.origin.x, round(y), pmWidth(), h);
    if (!CGRectEqualToRect(cur, f))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(pm.panel, sel_registerName("setFrame:display:"), f, pm.visible);

    ONE(void, pm.fxView, "setFrame:", CGRect, CGRectMake(0, 0, pmWidth(), h));
    ONE(void, pm.searchIcon, "setFrame:", CGRect, CGRectMake(14, h - PmHeaderH + 12, 18, 18));
    ONE(void, pm.headerPipe, "setFrame:", CGRect, CGRectMake(40, h - PmHeaderH + 13, 1, 16));

    bool isLib = pm.page == PmPageLibrary;
    ONE(void, pm.searchField, "setHidden:", BOOL, !isLib);
    ONE(void, pm.plusBtn, "setHidden:", BOOL, !isLib);
    ONE(void, pm.headerTitle, "setHidden:", BOOL, isLib);
    bool preview = pm.page == PmPagePreview;
    ONE(void, pm.backBtn, "setHidden:", BOOL, !preview);
    ONE(void, pm.backBtn, "setFrame:", CGRect, CGRectMake(46, h - 32, 22, 22));
    ONE(void, pm.moreBtn, "setHidden:", BOOL, !isLib);
    ONE(void, pm.moreBtn, "setFrame:", CGRect, CGRectMake(pmWidth() - 42, 2, 30, 24));
    if (pm.filterBtn)
        ONE(void, pm.filterBtn, "setHidden:", BOOL, !isLib || !pm.filterId[0]);
    if (isLib) {
        double x = 48;
        if (pm.filterId[0]) {
            if (!pm.filterBtn) {
                pm.filterBtn = orbitFilterButton(pm.fxView, pm.target, sel_registerName("pmRemoveFilter:"));
                ONE(void, GET(pm.filterBtn, "layer"), "setBackgroundColor:", CGColorRef,
                    MSG(CGColorRef, orbitPanelBlue(.24), "CGColor"));
            }
            const char *name = promptsFolderName(&pm.store, pm.filterId);
            if (strcmp(name, pm.filterName)) {
                strlcpy(pm.filterName, name, sizeof pm.filterName);
                x = orbitLayoutFilter(pm.filterBtn, name, x, h - 32);
            } else {
                ONE(void, pm.filterBtn, "setFrameOrigin:", CGPoint, CGPointMake(x, h - 31));
                x = CGRectGetMaxX(rect(pm.filterBtn, "frame")) + 5;
            }
        }
        orbitLayoutSearch(pm.searchField, x, h - 32, pmWidth() - 66);
    }
    if (!isLib && pm.headerTitle) {
        MSG(void, pm.headerTitle, "sizeToFit");
        double hh = ceil(rect(pm.headerTitle, "frame").size.height);
        ONE(void, pm.headerTitle, "setFrame:", CGRect,
            CGRectMake(preview ? 70 : 48, round(h - PmHeaderH * 0.5 - hh * 0.5), pmWidth() - (preview ? 108 : 86), hh));
    }
    ONE(void, pm.plusBtn, "setFrame:", CGRect, CGRectMake(pmWidth() - 58, h - PmHeaderH + 10, 22, 22));
    ONE(void, pm.closeBtn, "setFrame:", CGRect, CGRectMake(pmWidth() - 32, h - PmHeaderH + 10, 22, 22));
    ONE(void, pm.headerSep, "setFrame:", CGRect, CGRectMake(0, h - PmHeaderH, pmWidth(), 1));

    ONE(void, pm.footSep, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), 1));
    ONE(void, pm.hintLabel, "setFrame:", CGRect, CGRectMake(12, 6, pmWidth() - 24, 15));

    ONE(void, pm.listWrap, "setHidden:", BOOL, !isLib);
    ONE(void, pm.fullPreviewWrap, "setHidden:", BOOL, pm.page != PmPagePreview);
    ONE(void, pm.editorWrap, "setHidden:", BOOL, pm.page != PmPageEditor);
    ONE(void, pm.foldersWrap, "setHidden:", BOOL, pm.page != PmPageFolders);
    ONE(void, pm.inputWrap, "setHidden:", BOOL, pm.page != PmPageInput);

    // Toggle footer widgets cleanly per page
    bool showEditorBtns = pm.page == PmPageEditor;
    ONE(void, pm.editorCancelBtn, "setHidden:", BOOL, !showEditorBtns);
    ONE(void, pm.editorSaveBtn, "setHidden:", BOOL, !showEditorBtns);
    ONE(void, pm.editorDiscardBtn, "setHidden:", BOOL, !(showEditorBtns && pm.confirmingLeave));
    ONE(void, pm.editorKeepDraftBtn, "setHidden:", BOOL, !(showEditorBtns && pm.confirmingLeave));
    ONE(void, pm.inputCancelBtn, "setHidden:", BOOL, pm.page != PmPageInput);
    ONE(void, pm.inputConfirmBtn, "setHidden:", BOOL, pm.page != PmPageInput);
    ONE(void, pm.hintLabel, "setHidden:", BOOL, (showEditorBtns || pm.page == PmPageInput));

    if (isLib) {
        double listH = pmListHeight();
        bool showPrev = pmStripVisible();
        double prevH = showPrev ? PmPreviewStripH : 0;
        ONE(void, pm.listWrap, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), bodyH));
        ONE(void, pm.listView, "setFrame:", CGRect, CGRectMake(0, prevH, pmWidth(), listH));
        ONE(void, pm.previewStrip, "setHidden:", BOOL, !showPrev);
        if (showPrev)
            ONE(void, pm.previewStrip, "setFrame:", CGRect, CGRectMake(0, 0, pmWidth(), prevH));
        double sw = ((double (*)(id, SEL, long, long))objc_msgSend)(
            (id)CLS("NSScroller"), sel_registerName("scrollerWidthForControlSize:scrollerStyle:"), 1, 0);
        ONE(void, pm.scroller, "setFrame:", CGRect, CGRectMake(pmWidth() - sw, 4, sw, fmax(40, listH - 8)));
        pmSyncScroller();
    } else if (pm.page == PmPagePreview) {
        ONE(void, pm.fullPreviewWrap, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), bodyH));
        id box = GET(pm.fullPreviewScroll, "superview");
        ONE(void, box, "setFrame:", CGRect, CGRectMake(10, 8, pmWidth() - 20, bodyH - 16));
        ONE(void, GET(box, "layer"), "setBackgroundColor:", CGColorRef,
            MSG(CGColorRef, GET(CLS("NSColor"), "clearColor"), "CGColor"));
        if (pm.snippets) {
            double scopeW = rect(pm.previewScope, "frame").size.width;
            ONE(void, pm.fullPreviewMeta, "setFrame:", CGRect, CGRectMake(12, bodyH - 43, pmWidth() - 52 - scopeW, 20));
            ONE(void, pm.previewScope, "setFrameOrigin:", CGPoint, CGPointMake(pmWidth() - 32 - scopeW, bodyH - 44));
        }
        ONE(void, pm.fullPreviewMeta, "setHidden:", BOOL, !pm.snippets);
        ONE(void, pm.previewScope, "setHidden:", BOOL, !pm.snippets);
        ONE(void, pm.fullPreviewScroll, "setFrame:", CGRect,
            CGRectMake(6, 6, pmWidth() - 32, bodyH - (pm.snippets ? 52 : 28)));

    } else if (pm.page == PmPageEditor) {
        ONE(void, pm.editorSaveBtn, "setTitle:", id, STR("Save ⌘S"));

        ONE(void, pm.editorTitle, "setPlaceholderString:", id, STR(pm.snippets ? "Snippet name…" : "Prompt title…"));
        pmRuleLayout(bodyH);
        ONE(void, pm.editorWrap, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), bodyH));
        double saveW = 86.0;
        ONE(void, pm.editorCancelBtn, "setAlignment:", long, 0);
        ONE(void, pm.editorCancelBtn, "setFrame:", CGRect, CGRectMake(16, 7, 74, 24));
        ONE(void, pm.editorSaveBtn, "setFrame:", CGRect, CGRectMake(pmWidth() - 16 - saveW, 7, saveW, 24));
        if (pm.confirmingLeave) {
            ONE(void, pm.editorCancelBtn, "setHidden:", BOOL, YES);
            ONE(void, pm.editorDiscardBtn, "setFrame:", CGRect, CGRectMake(16, 7, 68, 24));
            ONE(void, pm.editorKeepDraftBtn, "setFrame:", CGRect, CGRectMake(88, 7, 90, 24));
        }
    } else if (pm.page == PmPageFolders) {
        ONE(void, pm.foldersWrap, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), bodyH));
        ONE(void, pm.foldersField, "setFrameSize:", CGSize, CGSizeMake(pmWidth() - 134, 24));
        ONE(void, pm.foldersAddBtn, "setFrameOrigin:", CGPoint, CGPointMake(pmWidth() - 114, bodyH - 38));
        ONE(void, pm.foldersBackBtn, "setFrameOrigin:", CGPoint, CGPointMake(pmWidth() - 58, bodyH - 38));
        ONE(void, pm.foldersScroll, "setFrameSize:", CGSize, CGSizeMake(pmWidth() - 24, bodyH - 56));
    } else if (pm.page == PmPageInput) {
        ONE(void, pm.inputWrap, "setFrame:", CGRect, CGRectMake(0, footH, pmWidth(), bodyH));
        double formH = bodyH - 100;
        double docH = 12 + 72 * pm.inputCount;
        ONE(void, pm.formScroll, "setFrame:", CGRect, CGRectMake(0, bodyH - formH, pmWidth(), formH));
        ONE(void, pm.formDocument, "setFrame:", CGRect, CGRectMake(0, 0, pmWidth(), docH));
        ONE(void, pm.inputLabel, "setFrame:", CGRect, CGRectMake(16, docH - 30, pmWidth() - 32, 18));
        double boxH = 34;
        id box = GET(pm.inputScroll, "superview");
        ONE(void, box, "setFrame:", CGRect, CGRectMake(12, docH - 36 - boxH, pmWidth() - 24, boxH));
        ONE(void, pm.inputScroll, "setFrame:", CGRect, CGRectMake(4, 4, pmWidth() - 32, boxH - 8));
        ONE(void, pm.inputText, "setTextContainerInset:", CGSize, CGSizeMake(6, 4));
        ONE(void, pm.resolvedScroll, "setHidden:", BOOL, NO);
        ONE(void, pm.inputSep, "setHidden:", BOOL, NO);
        ONE(void, pm.inputCancelBtn, "setFrame:", CGRect, CGRectMake(14, 7, 80, 24));
        ONE(void, pm.inputConfirmBtn, "setFrame:", CGRect, CGRectMake(pmWidth() - 14 - 96, 7, 96, 24));
    }
}

// --- Two-line preview strip drawing ---
static void pmAppearanceChanged(id self, SEL cmd) {
    struct objc_super parent = {self, CLS("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&parent, cmd);
    pmRefreshLayerColors();
}

// Clamp preview snippet strictly to at most 2 lines, adding ellipsis when truncated.
static void pmClampTwoLines(const char *src, char *out, size_t outSize) {
    if (!out || outSize == 0)
        return;
    out[0] = '\0';
    if (!src || !src[0])
        return;
    size_t i = 0, j = 0;
    int lines = 1;
    bool truncated = false;
    while (src[i] && j + 4 < outSize) {
        if (src[i] == '\n') {
            if (lines >= 2) {
                if (src[i + 1] != '\0')
                    truncated = true;
                break;
            }
            lines++;
        }
        out[j++] = src[i++];
    }
    if (src[i] && !truncated)
        truncated = true;
    while (j > 0 && (out[j - 1] == ' ' || out[j - 1] == '\t' || out[j - 1] == '\n'))
        j--;
    if (truncated && j + 3 < outSize) {
        out[j++] = (char)0xE2;
        out[j++] = (char)0x80;
        out[j++] = (char)0xA6; // UTF-8 ellipsis …
    }
    out[j] = '\0';
}

static void pmPreviewStripDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    CGRect bounds = rect(self, "bounds");
    orbitPanelFill(CGRectMake(0, bounds.size.height - 1.0, bounds.size.width, 1.0), uiInkColor(0.07), 0);
    int idx = pmSelectedStoreIndex();
    if (idx < 0 || idx >= pm.store.count)
        return;
    const PromptItem *it = &pm.store.items[idx];
    char snippet[PromptPreviewMax];
    promptsMakePreview(it->content, snippet, sizeof snippet);
    char twoLine[PromptPreviewMax];
    pmClampTwoLines(snippet, twoLine, sizeof twoLine);
    if (!twoLine[0])
        return;

    id astr = pmBuildAttributedWithTokens(twoLine, 12.0, uiInkColor(0.84));
    double maxW = bounds.size.width - 32.0;
    double maxH = bounds.size.height - 14.0;
    long opts = (1L << 0) | (1L << 5); // UsesLineFragmentOrigin | TruncatesLastVisibleLine
    // Measure rendered height so 1-line and 2-line previews both sit vertically balanced.
    CGRect measured;
#ifdef __x86_64__
    ((void (*)(CGRect *, id, SEL, CGSize, long, id))objc_msgSend_stret)(
        &measured, astr, sel_registerName("boundingRectWithSize:options:context:"), CGSizeMake(maxW, maxH), opts, NULL);
#else
    measured = ((CGRect (*)(id, SEL, CGSize, long, id))objc_msgSend)(
        astr, sel_registerName("boundingRectWithSize:options:context:"), CGSizeMake(maxW, maxH), opts, NULL);
#endif
    double drawH = fmin(maxH, ceil(measured.size.height) + 1.0);
    double drawY = round((bounds.size.height - 1.0 - drawH) * 0.5);
    if (drawY < 6.0)
        drawY = 6.0;
    CGRect tr = CGRectMake(16.0, drawY, maxW, drawH);
    ((void (*)(id, SEL, CGRect, long, id))objc_msgSend)(astr, sel_registerName("drawWithRect:options:context:"), tr,
                                                        opts, NULL);
}

static void pmUpdatePreviewStrip(void) {
    if (pm.previewStrip && pmStripVisible())
        ONE(void, pm.previewStrip, "setNeedsDisplay:", BOOL, YES);
    if (pm.page == PmPageLibrary && pm.deletingIndex < 0)
        pmSetHint(pm.matchCount == 0 ? (pm.query[0] || pm.filterId[0] ? pmNoMatchHint : pmEmptyHint) : pmLibraryHint,
                  false);
}

// --- Library List Drawing ---
static CGRect pmFolderBadge(const char *name, double width, double mid) {
    double w = fmin(130, ceil(ONE(CGSize, STR(name), "sizeWithAttributes:", id, pm.folderAttrs).width) + 14);
    return CGRectMake(width - 18 - w, mid - 10, w, 20);
}
static double pmTriggerBadge(const char *key, double x, double mid, bool off) {
    id attrs = off ? pm.triggerOffAttrs : pm.triggerAttrs;
    double w = fmin(155, ceil(ONE(CGSize, STR(key), "sizeWithAttributes:", id, attrs).width) + 14);
    orbitWorkspaceBadge(CGRectMake(x, mid - 10, w, 20), off ? uiInkColor(.06) : orbitPanelBlue(.16), key, attrs);
    return w;
}

static void pmDrawAliases(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    int idx = pmSelectedStoreIndex();
    if (idx < 0 || !pm.snippets)
        return;
    const TriggerRule *rule = &pm.store.items[idx].trigger;
    const char *p = rule->keys, *sep = ", \t";
    double x = 0;
    if (pm.testing) {
        clipDrawText("Type", CGRectMake(0, 3, 36, 16), pm.folderAttrs, false);
        x = 36;
    }
    while (*(p += strspn(p, sep))) {
        size_t n = strcspn(p, sep);
        char token[128];
        memcpy(token, p, n);
        token[n] = 0;
        x += pmTriggerBadge(token, x, 10, rule->flags & TriggerOff) + 6;
        p += n;
    }
    const char *note = rule->flags & TriggerOff     ? "Disabled"
                       : !rule->keys[0]             ? "Manual"
                       : rule->flags & TriggerSpace ? "+ Space"
                                                    : "";
    if (*note)
        clipDrawText(note, CGRectMake(x, 3, 68, 16), pm.folderAttrs, false);
    (void)self;
}

static void pmListDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    pmEnsureAttrs();
    CGRect bounds = rect(self, "bounds");

    if (pm.matchCount == 0) {
        char cta[180];
        const char *msg;
        if (pm.query[0]) {
            char qbuf[40];
            size_t qlen = strlen(pm.query);
            if (qlen > 28) {
                size_t keep = promptsUtf8Trim(pm.query, qlen, 28);
                memcpy(qbuf, pm.query, keep);
                strlcpy(qbuf + keep, "…", sizeof qbuf - keep);
            } else {
                strlcpy(qbuf, pm.query, sizeof qbuf);
            }
            snprintf(cta, sizeof cta, pm.snippets ? "+ Create snippet “%s”" : "+ Create prompt “%s”", qbuf);
            static char nomatchMsg[180];
            snprintf(nomatchMsg, sizeof nomatchMsg,
                     pm.snippets ? "No matching snippets for “%s”" : "No matching prompts for “%s”", qbuf);
            msg = nomatchMsg;
        } else {
            msg = pm.snippets ? "No snippets yet" : pm.filterId[0] ? "No prompts in this folder" : "No prompts yet";
            strlcpy(cta, pm.snippets ? "+ New Snippet ⌘N" : "+ New Prompt ⌘N", sizeof cta);
        }
        CGSize sz = ONE(CGSize, STR(msg), "sizeWithAttributes:", id, pm.emptyAttrs);
        sz.width = fmin(sz.width, bounds.size.width - 32);
        clipDrawText(msg,
                     CGRectMake(round((bounds.size.width - sz.width) * 0.5), round(bounds.size.height * 0.5 + 8),
                                sz.width + 2, sz.height + 2),
                     pm.emptyAttrs, false);

        CGSize csz = ONE(CGSize, STR(cta), "sizeWithAttributes:", id, pm.createAttrs);
        double pw = fmin(bounds.size.width - 48, ceil(csz.width) + 28);
        CGRect pill = CGRectMake(round((bounds.size.width - pw) * 0.5), round(bounds.size.height * 0.5 - 28), pw, 28);
        orbitPanelFill(pill, pmActionBtnBg(false, false, true), 6.5);
        id borderPath = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
            (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), pill, 6.5, 6.5);
        MSG(void, clipRgba(0.45, 0.65, 0.95, 0.30), "setStroke");
        ONE(void, borderPath, "setLineWidth:", double, 0.75);
        MSG(void, borderPath, "stroke");
        double textW = fmin(pw - 24, csz.width + 2);
        clipDrawText(cta,
                     CGRectMake(round(pill.origin.x + (pw - textW) * 0.5),
                                round(pill.origin.y + (28 - csz.height) * 0.5), textW, csz.height + 2),
                     pm.createAttrs, false);
        return;
    }

    double drawW = bounds.size.width;
    if (pm.matchCount > PmVisibleRows && pm.scroller)
        drawW -= rect(pm.scroller, "frame").size.width;

    id focusBg = orbitPanelBlue(
        MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast") ? .32
                                                                                                            : .18);
    id hoverBg = uiInkColor(0.045);

    for (int row = 0; row < PmVisibleRows; row++) {
        int fi = pm.scrollOffset + row;
        if (fi >= pm.matchCount)
            break;
        const PromptMatch *m = &pm.matches[fi];
        const PromptItem *it = &pm.store.items[m->index];
        double y = bounds.size.height - 4 - (row + 1) * pmRowHeight();
        CGRect rr = CGRectMake(8, y + 2, drawW - 16, pmRowHeight() - 4);
        bool isSel = (fi == pm.selected);
        bool isHover = (fi == pm.hoverRow);
        id bg = isSel ? focusBg : isHover ? hoverBg : NULL;
        if (bg)
            orbitPanelFill(rr, bg, 8);

        double midY = y + pmRowHeight() * 0.5;
        // Prompt icon
        id sym = pm.snippets ? NULL : pmCachedIcon(it->icon, 13.0, isSel ? 0.94 : 0.76);
        if (sym) {
            CGSize ssz = MSG(CGSize, sym, "size");
            CGRect ir = CGRectMake(27 - ssz.width * 0.5, midY - ssz.height * 0.5, ssz.width, ssz.height);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                sym, sel_registerName("drawInRect:fromRect:operation:fraction:"), ir, CGRectZero, 2, 1.0);
        }

        double rightEdge = drawW - 18;
        const char *fname = promptsFolderName(&pm.store, it->folderId);
        if (fname[0]) {
            CGRect badge = pmFolderBadge(fname, drawW, midY);
            orbitWorkspaceBadge(badge, uiInkColor(.10), fname, pm.folderAttrs);
            rightEdge = badge.origin.x - 8;
        } else if (!pm.snippets && it->trigger.keys[0]) {
            char badge[144];
            bool off = (it->trigger.flags & TriggerOff) != 0;
            snprintf(badge, sizeof badge, "%s%s", off ? "Off · " : "", it->trigger.keys);
            id bAttrs = pm.folderAttrs;
            if (off) {
                id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName};
                id font = ONE(id, pm.folderAttrs, "objectForKey:", id, NSFontAttributeName);
                id vals[] = {font ? font : ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 10.5), uiInkColor(0.72)};
                bAttrs = MSG(id,
                             ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
                                 (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"),
                                 vals, keys, 2),
                             "self");
            }
            double w = fmin(128, ceil(ONE(CGSize, STR(badge), "sizeWithAttributes:", id, bAttrs).width) + 12);
            orbitWorkspaceBadge(CGRectMake(rightEdge - w, midY - 10, w, 20), uiInkColor(off ? 0.08 : 0.10), badge,
                                bAttrs);
            rightEdge -= w + 8;
        }
        // Pinned star or recently-used clock sits flush against folder (or right edge when unfiled)
        if (it->pinned) {
            clipDrawText("★", CGRectMake(rightEdge - 11, midY - 6, 11, 13), pm.pinAttrs, false);
            rightEdge -= 15;
        } else if (!pm.query[0] && m->section == PromptSecRecent) {
            id clk = pmCachedIcon("clock", 8.5, 0.30);
            if (clk) {
                CGSize csz = MSG(CGSize, clk, "size");
                CGRect cr = CGRectMake(rightEdge - csz.width, midY - csz.height * 0.5, csz.width, csz.height);
                ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                    clk, sel_registerName("drawInRect:fromRect:operation:fraction:"), cr, CGRectZero, 2, 1.0);
                rightEdge -= csz.width + 6;
            }
        }

        // Title
        bool rowOff = pm.snippets && (it->trigger.flags & TriggerOff);
        if (rowOff) {
            double ow = ceil(ONE(CGSize, STR("Off"), "sizeWithAttributes:", id, pm.metaAttrs).width);
            clipDrawText("Off", CGRectMake(rightEdge - ow, midY - 6.5, ow + 2, 14), pm.metaAttrs, false);
            rightEdge -= ow + 10;
        }
        id tAttrs = rowOff ? pm.emptyAttrs : isSel ? pm.titleSelAttrs : pm.titleAttrs;
        double left = pm.snippets ? 18 : 48;
        if (pm.snippets) {
            const char *keys = it->trigger.keys;
            const char *sep = ", \t";
            keys += strspn(keys, sep);
            size_t len = strcspn(keys, sep);
            int extra = 0;
            for (const char *q = keys + len; *(q += strspn(q, sep)); q += strcspn(q, sep))
                extra++;
            char badge[160];
            double w = 0;
            if (len) {
                snprintf(badge, sizeof badge, "%.*s", (int)len, keys);
                w = pmTriggerBadge(badge, 18, midY, rowOff);
                if (extra) {
                    snprintf(badge, sizeof badge, "+%d", extra);
                    clipDrawText(badge, CGRectMake(23 + w, midY - 7, 30, 16), rowOff ? pm.metaAttrs : pm.folderAttrs,
                                 false);
                    w += 30;
                }
                left = fmax(96, 32 + w);
            }
        }
        clipDrawText(it->title, CGRectMake(left, midY - 8, fmax(0.0, rightEdge - left), 17), tAttrs, false);
    }
}

// --- List pointer & scroll events ---
static void pmScrollTo(int offset) {
    int limit = pm.matchCount - PmVisibleRows;
    if (limit <= 0)
        return;
    offset = offset < 0 ? 0 : offset > limit ? limit : offset;
    if (offset == pm.scrollOffset)
        return;
    pm.scrollOffset = offset;
    pm.hoverRow = -1;
    int last = offset + PmVisibleRows - 1;
    if (pm.selected < offset)
        pm.selected = offset;
    else if (pm.selected > last)
        pm.selected = last;
    pmSyncScroller();
    pmUpdatePreviewStrip();
    ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
}

static void pmListScroll(id self, SEL cmd, id event) {
    (void)self;
    (void)cmd;
    if (pm.matchCount <= PmVisibleRows)
        return;
    double delta = -MSG(double, event, "scrollingDeltaY");
    if (!delta)
        return;
    if (MSG(BOOL, event, "hasPreciseScrollingDeltas")) {
        if ((MSG(unsigned long, event, "phase") & 1) || delta * pm.scrollRemainder < 0)
            pm.scrollRemainder = 0;
        pm.scrollRemainder += delta;
        delta = trunc(pm.scrollRemainder / pmRowHeight());
        pm.scrollRemainder -= delta * pmRowHeight();
    } else {
        pm.scrollRemainder = 0;
        delta = copysign(fmax(1, round(fabs(delta))), delta);
    }
    pmScrollTo(pm.scrollOffset + (int)delta);
}

static void pmScrollerChanged(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    enum { DecPage = 1, IncPage = 3 };
    long part = MSG(long, sender, "hitPart");
    pm.scrollRemainder = 0;
    if (part == DecPage || part == IncPage)
        pmScrollTo(pm.scrollOffset + (part == DecPage ? -PmVisibleRows : PmVisibleRows));
    else
        pmScrollTo((int)round(MSG(double, sender, "doubleValue") * (pm.matchCount - PmVisibleRows)));
}

static int pmHitRow(id self, CGPoint pt) {
    CGRect bounds = rect(self, "bounds");
    double dy = bounds.size.height - 4 - pt.y;
    if (dy < 0)
        return -1;
    int row = (int)(dy / pmRowHeight());
    int fi = pm.scrollOffset + row;
    if (row >= 0 && row < PmVisibleRows && fi >= 0 && fi < pm.matchCount) {
        return fi;
    }
    return -1;
}

static void pmListMouseMoved(id self, SEL cmd, id event) {
    (void)cmd;
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    int fi = pm.matchCount > 0 ? pmHitRow(self, pt) : -1;
    if (fi != pm.hoverRow) {
        pm.hoverRow = fi;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void pmListMouseExited(id self, SEL cmd, id event) {
    (void)cmd;
    (void)event;
    if (pm.hoverRow != -1) {
        pm.hoverRow = -1;
        ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    }
}

static void pmListRightMouseDown(id self, SEL cmd, id event) {
    (void)cmd;
    if (pm.matchCount <= 0)
        return;
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    int fi = pmHitRow(self, pt);
    if (fi < 0)
        return;
    pm.selected = fi;
    pm.deletingIndex = -1;
    pmUpdatePreviewStrip();
    ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    pmShowContextMenu(pm.matches[fi].index, pt);
}

static void pmFilterFolder(const char *folder) {
    strlcpy(pm.filterId, folder, sizeof pm.filterId);
    pm.selected = pm.scrollOffset = 0;
    pm.scrollRemainder = 0;
    pmRebuildFilter(NULL);
    pmShowPage(PmPageLibrary);
}
static void pmListMouseDown(id self, SEL cmd, id event) {
    (void)cmd;
    if (pm.matchCount == 0) {
        // Empty / no-match CTA click opens editor
        pmOpenEditorForNew(pm.query[0] ? pm.query : "", "", pm.filterId,
                           pm.query[0] == '\0' && pm.draft.active && !pm.draft.targetId[0]);
        return;
    }
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    int fi = pmHitRow(self, pt);
    if (fi < 0)
        return;
    pm.selected = fi;
    pm.deletingIndex = -1;
    pmUpdatePreviewStrip();
    ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    int storeIdx = pm.matches[fi].index;
    const PromptItem *item = &pm.store.items[storeIdx];
    const char *folder = promptsFolderName(&pm.store, item->folderId);
    double width =
        rect(self, "bounds").size.width - (pm.matchCount > PmVisibleRows ? rect(pm.scroller, "frame").size.width : 0);
    double mid = pmListHeight() - 4 - (fi - pm.scrollOffset + .5) * pmRowHeight();
    if (folder[0] && CGRectContainsPoint(pmFolderBadge(folder, width, mid), pt)) {
        pmFilterFolder(item->folderId);
    } else {
        pmCommitPrompt(storeIdx, false, false);
    }
}

// --- Folder list drawing & events ---
static void pmFoldersListDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    pmEnsureAttrs();
    CGRect bounds = rect(self, "bounds");
    if (pm.store.folderCount == 0) {
        const char *msg = "No folders yet. Type a name above.";
        CGSize sz = ONE(CGSize, STR(msg), "sizeWithAttributes:", id, pm.emptyAttrs);
        clipDrawText(msg,
                     CGRectMake((bounds.size.width - sz.width) * 0.5, (bounds.size.height - sz.height) * 0.5,
                                sz.width + 2, sz.height + 2),
                     pm.emptyAttrs, false);
        return;
    }
    for (int i = 0; i < pm.store.folderCount; i++) {
        double y = bounds.size.height - 4 - (i + 1) * pmRowHeight();
        CGRect rr = CGRectMake(8, y + 2, bounds.size.width - 16, pmRowHeight() - 4);
        if (i == pm.selectedFolderRow)
            orbitPanelFill(rr, orbitPanelBlue(0.18), 6.5);
        double midY = y + pmRowHeight() * 0.5;
        id sym = pmCachedIcon("folder", 13.0, i == pm.selectedFolderRow ? 0.94 : 0.72);
        if (sym) {
            CGSize ssz = MSG(CGSize, sym, "size");
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                sym, sel_registerName("drawInRect:fromRect:operation:fraction:"),
                CGRectMake(24 - ssz.width * 0.5, midY - ssz.height * 0.5, ssz.width, ssz.height), CGRectZero, 2, 1.0);
        }
        int pcount = 0;
        for (int p = 0; p < pm.store.count; p++)
            if (!strcmp(pm.store.items[p].folderId, pm.store.folders[i].id))
                pcount++;
        char countBuf[24];
        snprintf(countBuf, sizeof countBuf, "%d %s", pcount, pcount == 1 ? "prompt" : "prompts");
        CGSize csz = ONE(CGSize, STR(countBuf), "sizeWithAttributes:", id, pm.metaAttrs);
        clipDrawText(
            countBuf,
            CGRectMake(bounds.size.width - 20 - csz.width, midY - csz.height * 0.5, csz.width + 2, csz.height + 1),
            pm.metaAttrs, false);
        clipDrawText(pm.store.folders[i].name,
                     CGRectMake(44, midY - 8, fmax(0, bounds.size.width - 76 - csz.width), 17),
                     i == pm.selectedFolderRow ? pm.titleSelAttrs : pm.titleAttrs, false);
    }
}

static void pmFoldersSyncFrame(void) {
    if (!pm.foldersList || !pm.foldersScroll)
        return;
    double minH = rect(pm.foldersScroll, "frame").size.height;
    double h = fmax(minH, pm.store.folderCount * pmRowHeight() + 8.0);
    ONE(void, pm.foldersList, "setFrame:", CGRect, CGRectMake(0, 0, pmWidth() - 24, h));
    ONE(void, pm.foldersList, "setNeedsDisplay:", BOOL, YES);
}

static void pmFoldersListMouseDown(id self, SEL cmd, id event) {
    (void)cmd;
    CGPoint loc = MSG(CGPoint, event, "locationInWindow");
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"), loc, NULL);
    CGRect bounds = rect(self, "bounds");
    double dy = bounds.size.height - 4 - pt.y;
    if (dy < 0)
        return;
    int row = (int)(dy / pmRowHeight());
    if (row < 0 || row >= pm.store.folderCount)
        return;
    pm.selectedFolderRow = row;
    pm.deletingFolderIndex = -1;
    ONE(void, self, "setNeedsDisplay:", BOOL, YES);
    if (MSG(long, event, "clickCount") >= 2) {
        pm.renamingFolderIndex = row;
        ONE(void, pm.foldersField, "setStringValue:", id, STR(pm.store.folders[row].name));
        ONE(void, pm.foldersAddBtn, "setTitle:", id, STR("Rename"));
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.foldersField);
        pmSetHint("Rename folder and press Return   Esc Cancel", false);
    }
}

// --- Safe Insertion (preserving focus & clipboard, never auto-submitting) ---
static void pmPostShiftReturn(CGEventSourceRef src) {
    CGEventRef down = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_Return, true);
    CGEventRef up = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_Return, false);
    if (down && up) {
        // Shift+Return inserts a newline without submitting in chat/prompt apps.
        CGEventSetFlags(down, kCGEventFlagMaskShift);
        CGEventSetFlags(up, kCGEventFlagMaskShift);
        CGEventPost(kCGHIDEventTap, down);
        CGEventPost(kCGHIDEventTap, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
}

static void pmTypeUnicodeSafe(id nsString) {
    unsigned long len = nsString ? MSG(unsigned long, nsString, "length") : 0;
    if (!len)
        return;
    CGEventSourceRef src = CGEventSourceCreate(kCGEventSourceStatePrivate);
    if (!src)
        return;
    unsigned short chunk[20];
    unsigned long pos = 0;
    bool first = true;
    while (pos < len) {
        if (!first)
            usleep(2500);
        first = false;
        unsigned short ch = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos);
        if (ch == '\r' || ch == '\n') {
            pmPostShiftReturn(src);
            if (ch == '\r' && pos + 1 < len &&
                ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos + 1) == '\n')
                pos++;
            pos++;
            continue;
        }
        unsigned long n = 0;
        while (pos < len && n < 20) {
            unsigned short u = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos);
            if (u == '\n' || u == '\r')
                break;
            if (u >= 0xD800 && u <= 0xDBFF) {
                if (n + 2 > 20 || pos + 1 >= len)
                    break;
                chunk[n++] = u;
                chunk[n++] = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos + 1);
                pos += 2;
                continue;
            }
            chunk[n++] = u;
            pos++;
        }
        if (!n) {
            pos++;
            continue;
        }
        CGEventRef down = CGEventCreateKeyboardEvent(src, 0, true);
        CGEventRef up = CGEventCreateKeyboardEvent(src, 0, false);
        if (down && up) {
            CGEventSetFlags(down, 0);
            CGEventSetFlags(up, 0);
            CGEventKeyboardSetUnicodeString(down, (UniCharCount)n, chunk);
            CGEventKeyboardSetUnicodeString(up, (UniCharCount)n, chunk);
            CGEventPost(kCGHIDEventTap, down);
            CGEventPost(kCGHIDEventTap, up);
        }
        if (down)
            CFRelease(down);
        if (up)
            CFRelease(up);
    }
    CFRelease(src);
}

static bool pmCopyTextToPasteboard(const char *utf8) {
    id pb = pmCurrentPasteboard();
    if (!pb || !utf8)
        return false;
    long cc = MSG(long, pb, "clearContents");
    id ns = STR(utf8);
    BOOL ok = ns && ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), ns,
                                                              STR("public.utf8-plain-text"));
    if (ok && pb == clipCurrentPasteboard())
        clip.selfChangeCount = clip.lastChangeCount = cc;
    return ok != NO;
}

static void pmInsertResolved(const char *utf8) {
    if (!utf8 || !utf8[0])
        return;
    if (pm.insertTextFn) {
        pmClosePanel(false);
        pm.insertTextFn(utf8);
        return;
    }
    id targetApp = pm.prevApp ? MSG(id, pm.prevApp, "retain") : NULL;
    id pb = pmCurrentPasteboard();
    id textCopy = MSG(id, STR(utf8), "copy");
    pmClosePanel(true);

    // Prefer clipboard paste with full snapshot + restore (fast, exact newlines, never submits).
    // Fall back to Shift+Return Unicode typing when Cmd+V is overridden or snapshot fails.
    if (!pb || clipHasCmdVBinding() || !targetApp) {
        if (targetApp) {
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 45 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
              if (!quitting && !sessionLocked)
                  pmTypeUnicodeSafe(textCopy);
              MSG(void, textCopy, "release");
              MSG(void, targetApp, "release");
            });
        } else {
            pmTypeUnicodeSafe(textCopy);
            MSG(void, textCopy, "release");
        }
        return;
    }

    MSG(id, pb, "retain");
    long before = MSG(long, pb, "changeCount");
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 40 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      id front = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
      bool sameApp = front && MSG(pid_t, front, "processIdentifier") == MSG(pid_t, targetApp, "processIdentifier");
      if (quitting || sessionLocked || !sameApp || MSG(long, pb, "changeCount") != before) {
          MSG(void, textCopy, "release");
          MSG(void, pb, "release");
          MSG(void, targetApp, "release");
          return;
      }
      // Snapshot current clipboard formats before replacing.
      ClipItemSnap *backup = NULL;
      int backupCount = 0;
      size_t bytes = 0, imgBytes = 0;
      bool complete = false;
      bool snapOk = clipSnapshotData(pb, &complete, &backup, &backupCount, &bytes, &imgBytes);
      if (!snapOk || !complete) {
          clipFreeSnaps(backup, backupCount);
          pmTypeUnicodeSafe(textCopy);
          MSG(void, textCopy, "release");
          MSG(void, pb, "release");
          MSG(void, targetApp, "release");
          return;
      }
      long tempCC = MSG(long, pb, "clearContents");
      BOOL wrote = ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), textCopy,
                                                             STR("public.utf8-plain-text"));
      if (wrote && MSG(long, pb, "changeCount") == tempCC) {
          if (pb == clipCurrentPasteboard())
              clip.selfChangeCount = clip.lastChangeCount = tempCC;
          if (pm.pasteFn)
              pm.pasteFn();
          else
              clipPostCmdV();
          // Restore original clipboard contents after paste settles, only if unchanged.
          dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 180 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            if (MSG(long, pb, "changeCount") == tempCC) {
                id restoreObjs = clipBuildWriteObjectsFromSnaps(backup, backupCount);
                if (restoreObjs) {
                    clipRestoreObjects(pb, tempCC, restoreObjs);
                    MSG(void, restoreObjs, "release");
                }
            }
            clipFreeSnaps(backup, backupCount);
            MSG(void, textCopy, "release");
            MSG(void, pb, "release");
            MSG(void, targetApp, "release");
          });
      } else {
          if (MSG(long, pb, "changeCount") == tempCC) {
              id restoreObjs = clipBuildWriteObjectsFromSnaps(backup, backupCount);
              if (restoreObjs) {
                  clipRestoreObjects(pb, tempCC, restoreObjs);
                  MSG(void, restoreObjs, "release");
              }
          }
          clipFreeSnaps(backup, backupCount);
          pmTypeUnicodeSafe(textCopy);
          MSG(void, textCopy, "release");
          MSG(void, pb, "release");
          MSG(void, targetApp, "release");
      }
    });
}

static void pmOpenInternal(bool keepContext);
static void expansionDates(char date[64], char tomorrow[64], char clock[16]) {
    time_t now = time(NULL);
    struct tm local;
    localtime_r(&now, &local);
    strftime(date, 64, "%e %B %Y", &local);
    if (date[0] == ' ')
        memmove(date, date + 1, strlen(date));
    strftime(clock, 16, "%H:%M", &local);
    local.tm_mday++;
    local.tm_isdst = -1;
    mktime(&local);
    strftime(tomorrow, 64, "%e %B %Y", &local);
    if (tomorrow[0] == ' ')
        memmove(tomorrow, tomorrow + 1, strlen(tomorrow));
}

#include "prompts/expansion.h"
#include "prompts/trigger_editor.h"

static id pmMakeTextViewInScroll(id parent, CGRect frame, bool editable, double fontSize, id *outScroll);

static id pmNewInputField(double top, id *scroll) {
    id box =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(12, top - 70, pmWidth() - 24, 34));
    ONE(void, box, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(box, "layer"), "setCornerRadius:", double, 8);
    ONE(void, GET(box, "layer"), "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, ONE(id, GET(CLS("NSColor"), "quaternaryLabelColor"), "colorWithAlphaComponent:", double, .16),
            "CGColor"));
    ONE(void, pm.formDocument, "addSubview:", id, box);
    MSG(void, box, "release");
    id field = pmMakeTextViewInScroll(box, CGRectMake(4, 4, pmWidth() - 32, 26), true, 13, scroll);
    ONE(void, field, "setTextContainerInset:", CGSize, CGSizeMake(6, 4));
    ONE(void, field, "setDelegate:", id, pm.target);
    return field;
}

static bool pmHasText(id string) {
    id trimmed = ONE(id, string, "stringByTrimmingCharactersInSet:", id,
                     GET(CLS("NSCharacterSet"), "whitespaceAndNewlineCharacterSet"));
    return MSG(unsigned long, trimmed, "length") != 0;
}

static void pmHighlightInput(id field) {
    for (PromptAnswer *a = pm.answers; a; a = a->next) {
        id tv = pmAnswerField(a);
        if (!tv)
            continue;
        bool focused = tv == field;
        id box = GET(GET(tv, "enclosingScrollView"), "superview");
        id layer = GET(box, "layer");
        ONE(void, layer, "setBorderWidth:", double, focused ? 1.5 : .5);
        ONE(void, layer, "setBorderColor:", CGColorRef,
            MSG(CGColorRef, focused ? GET(CLS("NSColor"), "systemBlueColor") : uiInkColor(.18), "CGColor"));
        if (focused) {
            CGRect frame = rect(box, "frame");
            frame.origin.y -= 14;
            frame.size.height += 50;
            ONE(BOOL, pm.formDocument, "scrollRectToVisible:", CGRect, frame);
            pm.currentAnswer = a;
        }
    }
}

static void pmFocusAnswer(PromptAnswer *a) {
    id field = pmAnswerField(a);
    ONE(BOOL, pm.panel, "makeFirstResponder:", id, field);
    pmHighlightInput(field);
}

static void pmPrepareForm(void) {
    int i = 0;
    for (PromptAnswer *a = pm.answers; a; a = a->next, i++) {
        double top = 12 + 72 * (pm.inputCount - i);
        char label[128];
        pmInputLabel(a->name, label, sizeof label);
        id field = pm.inputText;
        if (i) {
            ((PmInputRow *)a)->label = panelLabel(pm.formDocument, STR(label),
                                                  CGRectMake(16, top - 30, pmWidth() - 32, 18), uiInkColor(.65), 11.5);
            field = pmNewInputField(top, NULL);
        } else
            ONE(void, pm.inputLabel, "setStringValue:", id, STR(label));
        ((PmInputRow *)a)->field = field;
        ONE(void, field, "setAccessibilityLabel:", id, STR(label));
        ONE(void, field, "setString:", id, STR(a->value));
        ONE(void, field, "selectAll:", id, NULL);
    }
    ONE(void, pm.inputConfirmBtn, "setTitle:", id, STR(pm.pendingCopyOnly ? "Copy ↵" : "Insert ↵"));
    ONE(void, pm.inputConfirmBtn, "setEnabled:", BOOL, YES);
}

static void pmAppendPreview(const char *output, size_t length) {
    if (length <= pm.previewOffset)
        return;
    id string = ((id (*)(id, SEL, const char *, unsigned long, unsigned long))objc_msgSend)(
        GET(CLS("NSString"), "alloc"), sel_registerName("initWithBytes:length:encoding:"), output + pm.previewOffset,
        length - pm.previewOffset, 4);
    if (string) {
        id plain = ONE(id, GET(CLS("NSAttributedString"), "alloc"), "initWithString:", id, string);
        ONE(void, GET(pm.previewDestination, "textStorage"), "appendAttributedString:", id, plain);
        MSG(void, plain, "release");
    }
    MSG(void, string, "release");
    pm.previewOffset = length;
}

static void pmPlaceholder(const char *output, size_t length, const char *token, size_t n) {
    pmAppendPreview(output, length);
    char *name = strndup(token, n);
    const char *bar = name && pm.page == PmPagePreview ? strchr(name, '|') : NULL;
    if (bar && bar[1]) {
        id value = ONE(id, GET(CLS("NSAttributedString"), "alloc"), "initWithString:", id, STR(bar + 1));
        ONE(void, GET(pm.previewDestination, "textStorage"), "appendAttributedString:", id, value);
        MSG(void, value, "release");
    } else if (name)
        ONE(void, GET(pm.previewDestination, "textStorage"), "appendAttributedString:", id,
            pmMakeVarAttachment(name, 13, uiInkColor(.92)));
    free(name);
}

static char *pmResolve(const PromptItem *it, const PromptAnswer *answers, size_t *cursor, bool preview) {

    char dateBuf[64], tomorrow[64], timeBuf[16];
    expansionDates(dateBuf, tomorrow, timeBuf);
    if (!it->trigger.keys[0] && !pm.snippets)
        promptsFormatDateTime(time(NULL), dateBuf, sizeof dateBuf, timeBuf, sizeof timeBuf);
    PromptVars vars = {
        .selection = pm.capturedSelection ? pm.capturedSelection : "",
        .clipboard = pm.capturedClipboard ? pm.capturedClipboard : "",
        .date = dateBuf,
        .tomorrow = tomorrow,
        .cursor = cursor,
        .time = timeBuf,
        .app = pm.capturedApp,
        .answers = answers,
        .placeholder = preview ? pmPlaceholder : NULL,
    };
    return promptsResolve(it->content, &vars, NULL);
}

static bool pmRenderResolved(id destination, const PromptItem *it, const PromptAnswer *answers) {
    pm.previewDestination = destination;
    size_t cursor = SIZE_MAX;
    pm.previewOffset = 0;
    id storage = GET(destination, "textStorage");
    MSG(void, storage, "beginEditing");
    ONE(void, destination, "setString:", id, STR(""));
    char *text = pmResolve(it, answers, &cursor, true);
    if (text)
        pmAppendPreview(text, strlen(text));
    ONE(void, destination, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13));
    ONE(void, destination, "setTextColor:", id, uiInkColor(.92));
    MSG(void, storage, "endEditing");
    pm.previewDestination = NULL;
    bool ok = text != NULL;
    free(text);
    return ok;
}

static void pmRenderPreview(const PromptItem *it) {
    if (pm.snippets)
        pmRenderResolved(pm.fullPreviewText, it, NULL);
    else
        ONE(void, GET(pm.fullPreviewText, "textStorage"), "setAttributedString:", id,
            pmBuildAttributedWithTokens(it->content ? it->content : "", 12.5, uiInkColor(.90)));
}

static void pmLivePreview(void) {
    if (!pm.currentAnswer || pm.pendingIndex < 0 || pm.pendingIndex >= pm.store.count)
        return;
    bool complete = true;
    for (PromptAnswer *a = pm.answers; a; a = a->next) {
        id value = GET(pmAnswerField(a), "string");
        const char *v = pmHasText(value) ? MSG(const char *, value, "UTF8String") : "";
        if (strcmp(a->value, v)) {
            char *copy = strdup(v);
            if (!copy) {
                ONE(void, pm.inputConfirmBtn, "setEnabled:", BOOL, NO);
                return;
            }
            free(a->value);
            a->value = copy;
        }
        if (!*v)
            complete = false;
    }
    bool rendered = pmRenderResolved(pm.resolvedText, &pm.store.items[pm.pendingIndex], pm.answers);
    ONE(void, pm.inputConfirmBtn, "setEnabled:", BOOL, complete &&rendered);
    pmStyleActionBtn(pm.inputConfirmBtn, false, false);
}

static void pmClearAnswers(void) {
    ONE(void, pm.resolvedText, "setString:", id, STR(""));
    pm.currentAnswer = NULL;
    pm.inputCount = 0;
    while (pm.answers) {
        PromptAnswer *a = pm.answers;
        PmInputRow *row = (PmInputRow *)a;
        if (row->label) {
            MSG(void, row->label, "removeFromSuperview");
            MSG(void, GET(GET(row->field, "enclosingScrollView"), "superview"), "removeFromSuperview");
        }
        pm.answers = a->next;
        free(a->name);
        free(a->value);
        free(a);
    }
    pm.pendingIndex = -1;
    ONE(void, pm.inputText, "setString:", id, STR(""));
}

static void pmCommitPrompt(int storeIndex, bool copyOnly, bool continuingInput) {
    if (storeIndex < 0 || storeIndex >= pm.store.count)
        return;
    const PromptItem *it = &pm.store.items[storeIndex];
    if (!continuingInput) {
        pm.inputOrigin = pm.page == PmPagePreview ? PmPagePreview : PmPageLibrary;
        pmClearAnswers();
        PromptAnswer **tail = &pm.answers;
        char *name;
        const char *remaining = it->content;
        while ((name = promptsNextInput(&remaining, pm.answers))) {
            const char *bar = strchr(name, '|');
            PromptAnswer *answer = calloc(1, sizeof(PmInputRow));
            pm.inputCount++;
            if (!answer || !(answer->value = strdup(bar ? bar + 1 : ""))) {
                free(name);
                free(answer);
                pmClearAnswers();
                pmSetHint("Could not prepare prompt inputs.", true);
                return;
            }
            answer->name = name;
            *tail = answer;
            tail = &answer->next;
        }
        if (pm.answers) {
            pm.currentAnswer = pm.answers;
            pm.pendingIndex = storeIndex;
            pm.pendingCopyOnly = copyOnly;

            pmShowPage(PmPageInput);
            return;
        }
    }
    size_t cursor = SIZE_MAX;
    char *resolved = pmResolve(it, pm.answers, &cursor, false);
    pmClearAnswers();
    if (!resolved) {
        pmSetHint("Could not resolve prompt variables.", true);
        return;
    }
    if (pm.testing) {
        if (pm.page == PmPageInput)
            pmShowPage(PmPagePreview);
        id value = STR(resolved);
        ((void (*)(id, SEL, PmRange, id))objc_msgSend)(GET(pm.fullPreviewText, "textStorage"),
                                                       sel_registerName("replaceCharactersInRange:withString:"),
                                                       pm.testRange, value);
        PmRange caret = {pm.testRange.location + expansionCursor(resolved, cursor), 0};
        ONE(void, pm.fullPreviewText, "setSelectedRange:", PmRange, caret);
        ONE(void, pm.fullPreviewText, "scrollRangeToVisible:", PmRange, caret);
        free(resolved);
        return;
    }
    promptsMarkUsed(&pm.store, storeIndex, (int64_t)time(NULL));
    pmSaveStore();
    if (expansion.form.field) {
        expansionSubmit(resolved, cursor);
        free(resolved);
        return;
    }
    if (copyOnly) {
        if (pmCopyTextToPasteboard(resolved)) {
            free(resolved);
            pmClosePanel(true);
        } else {
            free(resolved);
            pmSetHint("Copy failed — clipboard unchanged.", true);
        }
    } else {
        if (cursor != SIZE_MAX && pm.prevApp && !pm.insertTextFn)
            expansionManual(resolved, cursor);
        else
            pmInsertResolved(resolved);
        free(resolved);
    }
}

static void pmConfirmInput(void) {
    PromptAnswer *a = pm.currentAnswer;
    if (!a)
        return;
    pmLivePreview();
    if (!MSG(BOOL, pm.inputConfirmBtn, "isEnabled")) {
        for (a = pm.answers; a; a = a->next)
            if (!a->value[0]) {
                pmFocusAnswer(a);
                break;
            }
        return;
    }
    pmCommitPrompt(pm.pendingIndex, pm.pendingCopyOnly, true);
}

// --- Editor state helpers ---
static void pmRefreshFolderButton(void) {
    if (!pm.editorFolderBtn)
        return;
    const char *fname = promptsFolderName(&pm.store, pm.editorFolderId);
    char label[PromptFolderNameMax + 8];
    snprintf(label, sizeof label, "%s ▾", fname[0] ? fname : "No folder");
    ONE(void, pm.editorFolderBtn, "setTitle:", id, STR(label));
    ONE(void, pm.editorFolderBtn, "setImage:", id, pmCachedIcon("folder", 12.5, 0.72));
    ONE(void, pm.editorFolderBtn, "setImagePosition:", long, 2);
    ONE(void, pm.editorFolderBtn, "setImageHugsTitle:", BOOL, YES);
    ONE(void, pm.editorFolderBtn, "setToolTip:", id, STR(fname[0] ? fname : "Choose folder"));
}

static id pmMissingEditorField(void) {
    id title = GET(pm.editorTitle, "stringValue");
    if (!pmHasText(title))
        return pm.editorTitle;
    return pmHasText(GET(pm.editorText, "string")) ? NULL : pm.editorText;
}

static void pmRefreshEditorSaveBtn(void) {
    if (!pm.editorSaveBtn || !pm.editorTitle)
        return;
    TriggerRule rule;
    const char *conflict = pmReadRule(&rule) ? pmRuleConflict(&rule, pm.editingId) : "Trigger limit exceeded";
    bool ruleOk = !conflict;
    if (pm.page == PmPageEditor) {
        bool changed = pm.ruleConflict != !!conflict;
        pm.ruleConflict = !!conflict;
        ONE(void, pm.conflictLabel, "setHidden:", BOOL, !pm.snippets || !conflict);
        if (conflict && pm.snippets) {
            char message[200];
            snprintf(message, sizeof message, "⚠  Trigger conflict · %s", conflict);
            ONE(void, pm.conflictLabel, "setStringValue:", id, STR(message));
        }
        if (changed)
            pmLayoutPanel();
    }
    bool ok = ruleOk && !pmMissingEditorField();
    ONE(void, pm.editorSaveBtn, "setEnabled:", BOOL, ok);
    pmStyleActionBtn(pm.editorSaveBtn, pm.saveBtnHover && ok, false);
}

static void pmSetEditorDraftState(void) {
    if (pm.page != PmPageEditor)
        return;
    char *title = pmCopyNSString(GET(pm.editorTitle, "stringValue"));
    char *content = pmSerializeEditorText();
    bool sameTitle = !strcmp(title ? title : "", pm.editorOrigTitle);
    bool sameFolder = !strcmp(pm.editorFolderId, pm.editorOrigFolderId);
    bool sameContent = !strcmp(content ? content : "", pm.editorOrigContent ? pm.editorOrigContent : "");
    TriggerRule rule;
    bool read = pmReadRule(&rule);
    pm.editorDirty = !(sameTitle && sameFolder && sameContent && read && !memcmp(&rule, &pm.originalRule, sizeof rule));
    if (pm.editorDirty) {
        pm.draft.trigger = rule;
        pm.draft.active = true;
        pm.draft.isSnippet = pm.snippets;
        strlcpy(pm.draft.targetId, pm.editingId, sizeof pm.draft.targetId);
        strlcpy(pm.draft.title, title ? title : "", sizeof pm.draft.title);
        strlcpy(pm.draft.folderId, pm.editorFolderId, sizeof pm.draft.folderId);
        free(pm.draft.content);
        pm.draft.content = strdup(content ? content : "");
        pm.draft.contentLen = pm.draft.content ? strlen(pm.draft.content) : 0;
        pm.draft.savedAt = (int64_t)time(NULL);
        pmSaveDraftDisk();
        ONE(void, pm.editorStatus, "setStringValue:", id, STR("Draft saved"));
    } else {
        ONE(void, pm.editorStatus, "setStringValue:", id, STR(pm.editorHasRestoredDraft ? "Draft restored" : ""));
    }
    free(title);
    free(content);
    pmRefreshEditorSaveBtn();
}

static void pmClearEditorDraft(void) {
    promptsDraftFree(&pm.draft);
    pmSaveDraftDisk();
    pm.editorDirty = false;
    pm.editorHasRestoredDraft = false;
    pm.confirmingLeave = false;
}

static void pmLoadEditorFields(const char *title, const char *folderId, const char *content) {
    ONE(void, pm.editorTitle, "setStringValue:", id, STR(title ? title : ""));
    strlcpy(pm.editorFolderId, folderId ? folderId : "", sizeof pm.editorFolderId);
    pmRefreshFolderButton();
    id storage = GET(pm.editorText, "textStorage");
    pm.dirtyApplyingTokens = true;
    id astr = pmBuildAttributedWithTokens(content ? content : "", 13.0, GET(CLS("NSColor"), "labelColor"));
    ((void (*)(id, SEL, id))objc_msgSend)(storage, sel_registerName("setAttributedString:"), astr);
    pm.dirtyApplyingTokens = false;
    ONE(void, pm.editorText, "setSelectedRange:", PmRange, ((PmRange){MSG(unsigned long, storage, "length"), 0}));
    if (pm.editorPlaceholder) {
        ONE(void, pm.editorPlaceholder, "setStringValue:", id,
            STR(pm.snippets ? "Write your snippet…" : "Write your prompt…"));
        ONE(void, pm.editorPlaceholder, "setHidden:", BOOL, MSG(unsigned long, storage, "length") > 0);
    }
    pm.editorContentH = 0;
    pmUpdateAdaptiveEditorHeight();
}

static void pmOpenEditorForNew(const char *initialTitle, const char *initialContent, const char *folderId,
                               bool restoreDraft) {
    pmEnsureLoaded();
    pm.editorIsNew = true;
    pm.editingId[0] = '\0';
    pm.editorPinned = false;
    pm.editorIcon[0] = '\0';
    pm.confirmingLeave = false;
    pm.editorHasRestoredDraft = false;

    const char *t = initialTitle ? initialTitle : "";
    const char *c = initialContent ? initialContent : "";
    const char *f = folderId ? folderId : "";
    if (restoreDraft && pm.draft.active && !pm.draft.targetId[0]) {
        t = pm.draft.title;
        c = pm.draft.content ? pm.draft.content : "";
        f = pm.draft.folderId;
        pm.editorHasRestoredDraft = true;
    }
    strlcpy(pm.editorOrigTitle, "", sizeof pm.editorOrigTitle);
    strlcpy(pm.editorOrigFolderId, "", sizeof pm.editorOrigFolderId);
    free(pm.editorOrigContent);
    pm.editorOrigContent = strdup("");

    bool hasTitle = t[0] != '\0';
    bool hasContent = c[0] != '\0';
    pmLoadRule(pm.editorHasRestoredDraft ? pm.draft.trigger : (TriggerRule){0});
    pm.originalRule = (TriggerRule){0};
    pmShowPage(PmPageEditor);
    pmLoadEditorFields(t, f, c);
    pmSetEditorDraftState();
    ONE(void, pm.headerTitle, "setStringValue:", id, STR(pm.snippets ? "New Snippet" : "New Prompt"));
    if (hasTitle && !hasContent)
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorText);
    else
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorTitle);
}

static void pmOpenEditorForIndex(int index, bool restoreDraft) {
    pmEnsureLoaded();
    if (index < 0 || index >= pm.store.count)
        return;
    const PromptItem *it = &pm.store.items[index];
    pm.editorIsNew = false;
    strlcpy(pm.editingId, it->id, sizeof pm.editingId);
    pm.editorPinned = it->pinned;
    strlcpy(pm.editorIcon, it->icon, sizeof pm.editorIcon);
    pm.confirmingLeave = false;
    pm.editorHasRestoredDraft = false;

    strlcpy(pm.editorOrigTitle, it->title, sizeof pm.editorOrigTitle);
    strlcpy(pm.editorOrigFolderId, it->folderId, sizeof pm.editorOrigFolderId);
    free(pm.editorOrigContent);
    pm.editorOrigContent = strdup(it->content ? it->content : "");

    const char *t = it->title;
    const char *f = it->folderId;
    const char *c = it->content ? it->content : "";
    if (restoreDraft && pm.draft.active && !strcmp(pm.draft.targetId, it->id)) {
        t = pm.draft.title;
        f = pm.draft.folderId;
        c = pm.draft.content ? pm.draft.content : "";
        pm.editorHasRestoredDraft = true;
    }
    pmLoadRule(pm.editorHasRestoredDraft ? pm.draft.trigger : it->trigger);
    pm.originalRule = it->trigger;
    pmShowPage(PmPageEditor);
    pmLoadEditorFields(t, f, c);
    pmSetEditorDraftState();
    ONE(void, pm.headerTitle, "setStringValue:", id, STR(pm.snippets ? "Edit Snippet" : "Edit Prompt"));
    ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorText);
}

static void pmSaveEditor(void) {
    if (pm.chipEditIndex >= 0) {
        pmCommitChipEdit(false);
        if (pm.chipEditIndex >= 0)
            return;
    }
    id missing = pmMissingEditorField();
    if (missing) {
        pmSetEditorDraftState();
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, missing);
        if (missing == pm.editorTitle)
            pmSetHint("Title is required.", true);
        return;
    }
    TriggerRule rule;
    if (!pmReadRule(&rule) || pmRuleConflict(&rule, pm.editingId)) {
        pmSyncChipsFromField();
        pmRefreshEditorSaveBtn();
        if (pm.snippets && pm.ruleConflict)
            pmSetHint("", false);
        else
            pmSetHint("Duplicate, conflicting or oversized trigger", true);
        return;
    }
    char *title = pmCopyNSString(GET(pm.editorTitle, "stringValue"));
    char *content = pmSerializeEditorText();
    const char *t = title ? title : "";
    while (*t == ' ' || *t == '\t' || *t == '\r' || *t == '\n')
        t++;
    if (!t[0]) {
        free(title);
        free(content);
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorTitle);
        pmSetHint("Title is required.", true);
        return;
    }
    if (!content || strlen(content) > PromptContentMax || !content[0]) {
        free(title);
        free(content);
        pmSetHint("Enter a replacement up to 16 KiB", true);
        return;
    }
    int64_t now = (int64_t)time(NULL);
    int index = -1;
    PromptItem previous = {0};
    if (pm.editorIsNew) {
        index = promptsCreateItem(&pm.store, t, pm.editorFolderId, content, pm.editorIcon, pm.editorPinned, now);
    } else {
        index = promptsFindItem(&pm.store, pm.editingId);
        if (index >= 0) {
            previous = pm.store.items[index];
            pm.store.items[index].content = NULL;
            if (!promptsUpdateItem(&pm.store, index, t, pm.editorFolderId, content, NULL, now)) {
                pm.store.items[index] = previous;
                index = -1;
            }
        }
    }
    free(title);
    free(content);
    if (index < 0) {
        pmSetHint("Could not save entry. Check the library limit.", true);
        return;
    }
    PromptItem *saved = &pm.store.items[index];
    if (pm.editorIsNew)
        saved->isSnippet = pm.snippets;
    bool changed = memcmp(&saved->trigger, &rule, sizeof rule) != 0;
    saved->trigger = rule;
    if (!promptsStoreSave(&pm.store, pmHome())) {
        if (pm.editorIsNew)
            promptsDeleteItem(&pm.store, index);
        else {
            free(saved->content);
            *saved = previous;
        }
        pmSetHint("Could not write the local library", true);
        return;
    }
    free(previous.content);
    pmClearEditorDraft();
    if (changed)
        expansionRebuild();
    pmRebuildFilter(saved->id);
    pmShowPage(PmPageLibrary);
    if (expansion.started && expansion.index.count && !expansion.tap)
        pmSetHint("Check Accessibility and Input Monitoring, then reopen Orbit.", true);
    ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
}

static void pmEditorBack(bool forceClose) {
    if (pm.editorDirty && !pm.confirmingLeave) {
        pm.confirmingLeave = true;
        pmLayoutPanel();
        return;
    }
    pm.confirmingLeave = false;
    if (forceClose) {
        pmClosePanel(true);
    } else {
        pmRebuildFilter(pm.editingId[0] ? pm.editingId : NULL);
        pmShowPage(PmPageLibrary);
    }
}

// --- Page Switching ---
static void pmShowPage(PmPage page) {
    pmCloseAppPicker();
    if (pm.testing && page != PmPageInput && page != PmPagePreview) {
        pm.testing = false;
        triggerFree(&pm.testIndex);
    }
    pm.page = page;
    pm.deletingIndex = -1;
    pm.deletingFolderIndex = -1;
    pm.creatingFolderFromEditor = false;
    pm.renamingFolderIndex = -1;
    pm.hoverRow = -1;
    if (page == PmPagePreview) {
        int idx = pmSelectedStoreIndex();
        if (idx < 0 || idx >= pm.store.count) {
            pm.page = PmPageLibrary;
        } else {
            const PromptItem *it = &pm.store.items[idx];
            ONE(void, pm.headerTitle, "setStringValue:", id, STR(pm.testing ? "Test Expansion" : it->title));
            ONE(void, pm.fullPreviewText, "setEditable:", BOOL, pm.testing);
            ONE(void, pm.fullPreviewText, "setDelegate:", id, pm.testing ? pm.target : NULL);
            if (pm.snippets) {
                const TriggerRule *rule = &it->trigger;
                pmScopeButton(pm.previewScope, rule->apps, rule->excluded, true);
                ONE(void, pm.fullPreviewMeta, "setNeedsDisplay:", BOOL, YES);
                ONE(void, pm.fullPreviewMeta, "setToolTip:", id, STR(rule->keys));
                ONE(void, pm.fullPreviewMeta, "setAccessibilityLabel:", id, STR(rule->keys));
            }
            if (!pm.testing)
                pmRenderPreview(it);
            {
                id lm = GET(pm.fullPreviewText, "layoutManager"), tc = GET(pm.fullPreviewText, "textContainer");
                ONE(void, pm.fullPreviewText, "setFrameSize:", CGSize, CGSizeMake(pmWidth() - 32, PmFullPreviewH));
                ONE(void, lm, "ensureLayoutForTextContainer:", id, tc);
                pm.previewHeight =
                    fmin(360, fmax(168, ceil(ONE(CGRect, lm, "usedRectForTextContainer:", id, tc).size.height) +
                                            (pm.snippets ? 84 : 48)));
            }
            pmSetHint(pm.testing ? "Local test only                     Esc Back" : pmPreviewHint, false);
        }
    } else if (page == PmPageFolders) {
        ONE(void, pm.headerTitle, "setStringValue:", id, STR("Folders"));
        ONE(void, pm.foldersField, "setStringValue:", id, STR(""));
        ONE(void, pm.foldersAddBtn, "setTitle:", id, STR("Add"));
        if (pm.selectedFolderRow >= pm.store.folderCount)
            pm.selectedFolderRow = pm.store.folderCount > 0 ? pm.store.folderCount - 1 : 0;
        pmFoldersSyncFrame();
        pmSetHint(pmFoldersHint, false);
    } else if (page == PmPageInput) {
        ONE(void, pm.headerTitle, "setStringValue:", id, STR("Fill Variables"));
        pmPrepareForm();
        pmLivePreview();
    } else if (page == PmPageLibrary) {
        pmUpdatePreviewStrip();
    }
    pmLayoutPanel();
    if (pm.page == PmPageFolders)
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.foldersField);
    if (pm.page == PmPagePreview) {
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.fullPreviewText);
        ONE(void, pm.fullPreviewText, "scrollRangeToVisible:", PmRange, ((PmRange){0, 0}));
    }
    if (pm.page == PmPageLibrary && !GET(pm.searchField, "currentEditor"))
        ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.searchField);
    if (pm.page == PmPageInput) {
        pmFocusAnswer(pm.currentAnswer);
        ONE(void, pm.resolvedText, "scrollRangeToVisible:", PmRange, ((PmRange){0, 0}));
    }
    if (pm.listView)
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
}

// --- Menus ---
static id pmAddMenuItem(id menu, const char *title, const char *action, long tag, id repObj) {
    id mi =
        ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"),
                                                     STR(title), action ? sel_registerName(action) : NULL, STR(""));
    ONE(void, mi, "setTarget:", id, pm.target);
    ONE(void, mi, "setTag:", long, tag);
    if (repObj)
        ONE(void, mi, "setRepresentedObject:", id, repObj);
    return mi;
}

static void pmShowFolderMenu(id sender, bool forMove, int moveIndex) {
    pmEnsureLoaded();
    id menu = GET(CLS("NSMenu"), "new");
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    const char *curId = forMove && moveIndex >= 0 && moveIndex < pm.store.count ? pm.store.items[moveIndex].folderId
                                                                                : pm.editorFolderId;
    const char *action = forMove ? "pmMoveFolderChoice:" : "pmEditorFolderChoice:";
    id noneItem = pmAddMenuItem(menu, "No folder", action, forMove ? moveIndex : -1, STR(""));
    if (!curId[0])
        ONE(void, noneItem, "setState:", long, 1);
    if (pm.store.folderCount > 0)
        ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    for (int i = 0; i < pm.store.folderCount; i++) {
        id mi =
            pmAddMenuItem(menu, pm.store.folders[i].name, action, forMove ? moveIndex : i, STR(pm.store.folders[i].id));
        if (!strcmp(curId, pm.store.folders[i].id))
            ONE(void, mi, "setState:", long, 1);
    }
    if (!forMove) {
        ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
        pmAddMenuItem(menu, "+ New Folder…", "pmNewFolderFromEditor:", 0, NULL);
        pmAddMenuItem(menu, "Manage Folders…", "pmOpenFolders:", 0, NULL);
    }
    if (sender) {
        CGRect f = rect(sender, "bounds");
        ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
            menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL,
            CGPointMake(0, f.size.height + 2), sender);
    }
    MSG(void, menu, "release");
}

static void pmShowVarMenu(id sender) {
    id menu = GET(CLS("NSMenu"), "new");
    for (int i = 0; i < promptsVarCount(); i++) {
        const PromptVar *v = promptsVarAt(i);
        pmAddMenuItem(menu, v->menu, "pmInsertVar:", i, STR(v->name));
    }
    CGRect f = rect(sender, "bounds");
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(menu,
                                                       sel_registerName("popUpMenuPositioningItem:atLocation:inView:"),
                                                       NULL, CGPointMake(0, f.size.height + 2), sender);
    MSG(void, menu, "release");
}

static void pmShowContextMenu(int storeIndex, CGPoint viewPt) {
    if (storeIndex < 0 || storeIndex >= pm.store.count)
        return;
    pm.menuPromptIndex = storeIndex;
    const PromptItem *it = &pm.store.items[storeIndex];
    id menu = GET(CLS("NSMenu"), "new");
    ONE(void, menu, "setAutoenablesItems:", BOOL, NO);
    pmAddMenuItem(menu, "Insert  ↵", "pmCtxInsert:", storeIndex, NULL);
    pmAddMenuItem(menu, "Copy  ⌘C", "pmCtxCopy:", storeIndex, NULL);
    pmAddMenuItem(menu, "Preview  Tab", "pmCtxPreview:", storeIndex, NULL);
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    pmAddMenuItem(menu, "Edit  ⌘E", "pmCtxEdit:", storeIndex, NULL);
    pmAddMenuItem(menu, "Rename", "pmRename:", storeIndex, NULL);
    pmAddMenuItem(menu, "Duplicate  ⌘D", "pmCtxDuplicate:", storeIndex, NULL);
    pmAddMenuItem(menu, it->pinned ? "Unpin  ⌘P" : "Pin  ⌘P", "pmCtxPin:", storeIndex, NULL);

    id moveItem = pmAddMenuItem(menu, "Move to Folder", NULL, storeIndex, NULL);
    id moveMenu = GET(CLS("NSMenu"), "new");
    id none = pmAddMenuItem(moveMenu, "No folder", "pmMoveFolderChoice:", storeIndex, STR(""));
    if (!it->folderId[0])
        ONE(void, none, "setState:", long, 1);
    if (pm.store.folderCount > 0)
        ONE(void, moveMenu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    for (int i = 0; i < pm.store.folderCount; i++) {
        id mi = pmAddMenuItem(moveMenu, pm.store.folders[i].name, "pmMoveFolderChoice:", storeIndex,
                              STR(pm.store.folders[i].id));
        if (!strcmp(it->folderId, pm.store.folders[i].id))
            ONE(void, mi, "setState:", long, 1);
    }
    if (pm.snippets) {
        pmAddMenuItem(menu, it->trigger.flags & TriggerOff ? "Enable" : "Disable", "pmToggleEnabled:", storeIndex,
                      NULL);
        id test = pmAddMenuItem(menu, "Test Expansion", "pmTest:", storeIndex, NULL);
        ONE(void, test, "setEnabled:", BOOL, it->trigger.keys[0] && !(it->trigger.flags & TriggerOff));
    }
    ONE(void, moveItem, "setSubmenu:", id, moveMenu);
    MSG(void, moveMenu, "release");

    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    if (!pm.snippets) {
        pmAddMenuItem(menu, "Manage Folders…", "pmOpenFolders:", 0, NULL);
        pmAddMenuItem(menu, "Import Prompts…", "pmMenuImport:", 0, NULL);
        pmAddMenuItem(menu, "Export All Prompts…", "pmMenuExportAll:", 0, NULL);
    }
    pmAddMenuItem(menu, pm.snippets ? "Export Snippet…" : "Export Prompt…", "pmCtxExport:", storeIndex, NULL);
    pmAddMenuItem(menu, "Delete  ⌘⌫", "pmCtxDelete:", storeIndex, NULL);
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, viewPt, pm.listView);
    MSG(void, menu, "release");
}

static void pmShowPlusMenu(id sender) {
    id menu = GET(CLS("NSMenu"), "new");
    pmAddMenuItem(menu, pm.snippets ? "New Snippet  ⌘N" : "New Prompt  ⌘N", "pmMenuNewPrompt:", 0, NULL);
    pmAddMenuItem(menu, "New Folder  ⌘⇧N", "pmOpenFolders:", 0, NULL);
    ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
    pmAddMenuItem(menu, pm.snippets ? "Import Snippets…" : "Import Prompts…", "pmMenuImport:", 0, NULL);
    pmAddMenuItem(menu, pm.snippets ? "Export All Snippets…" : "Export All Prompts…", "pmMenuExportAll:", 0, NULL);
    CGRect f = rect(sender, "bounds");
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(menu,
                                                       sel_registerName("popUpMenuPositioningItem:atLocation:inView:"),
                                                       NULL, CGPointMake(0, f.size.height + 2), sender);
    MSG(void, menu, "release");
}

// --- Import / Export dialogs (standard OS file pickers) ---
static void pmImportDialog(void) {
    pmEnsureLoaded();
    id panel = GET(CLS("NSOpenPanel"), "openPanel");
    ONE(void, panel, "setCanChooseFiles:", BOOL, YES);
    ONE(void, panel, "setCanChooseDirectories:", BOOL, NO);
    ONE(void, panel, "setAllowsMultipleSelection:", BOOL, YES);
    ONE(void, panel, "setPrompt:", id, STR("Import"));
    long res = MSG(long, panel, "runModal");
    if (res != 1)
        return;
    id urls = GET(panel, "URLs");
    int total = 0;
    for (unsigned long i = 0, n = MSG(unsigned long, urls, "count"); i < n; i++) {
        id url = ONE(id, urls, "objectAtIndex:", unsigned long, i);
        const char *p = MSG(const char *, GET(url, "path"), "UTF8String");
        if (!p)
            continue;
        int added = promptsImportFile(&pm.store, p, promptsFormatForPath(p), (int64_t)time(NULL));
        if (added > 0)
            total += added;
    }
    if (total > 0) {
        pmSaveStore();
        pmRebuildFilter(NULL);
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        char msg[64];
        snprintf(msg, sizeof msg, "Imported %d %s", total, total == 1 ? "prompt" : "prompts");
        pmSetHint(msg, false);
    } else {
        pmSetHint("No prompts imported.", true);
    }
}

static void pmExportDialog(int singleIndex) {
    pmEnsureLoaded();
    if (pm.store.count == 0) {
        pmSetHint("Nothing to export.", true);
        return;
    }
    id panel = GET(CLS("NSSavePanel"), "savePanel");
    ONE(void, panel, "setPrompt:", id, STR("Export"));
    const char *defName = singleIndex >= 0 && singleIndex < pm.store.count ? "prompt.json" : "prompts.json";
    ONE(void, panel, "setNameFieldStringValue:", id, STR(defName));
    long res = MSG(long, panel, "runModal");
    if (res != 1)
        return;
    const char *p = MSG(const char *, GET(GET(panel, "URL"), "path"), "UTF8String");
    if (!p)
        return;
    PromptFormat fmt = promptsFormatForPath(p);
    if (promptsExportFile(&pm.store, p, fmt, singleIndex))
        pmSetHint("Exported successfully.", false);
    else
        pmSetHint("Export failed.", true);
}

// --- Folder creation / management ---
static void pmSubmitFolderField(void) {
    char *raw = pmCopyNSString(GET(pm.foldersField, "stringValue"));
    if (!raw || !raw[0]) {
        free(raw);
        pmSetHint("Enter a folder name.", true);
        return;
    }
    if (pm.renamingFolderIndex >= 0) {
        if (promptsRenameFolder(&pm.store, pm.renamingFolderIndex, raw)) {
            pmSaveStore();
            pm.renamingFolderIndex = -1;
            ONE(void, pm.foldersField, "setStringValue:", id, STR(""));
            ONE(void, pm.foldersAddBtn, "setTitle:", id, STR("Add"));
            pmFoldersSyncFrame();
            pmSetHint(pmFoldersHint, false);
        } else {
            pmSetHint("Enter a unique folder name.", true);
        }
    } else {
        int idx = promptsCreateFolder(&pm.store, raw);
        if (idx >= 0) {
            pmSaveStore();
            pm.selectedFolderRow = idx;
            ONE(void, pm.foldersField, "setStringValue:", id, STR(""));
            if (pm.creatingFolderFromEditor) {
                strlcpy(pm.editorFolderId, pm.store.folders[idx].id, sizeof pm.editorFolderId);
                pm.creatingFolderFromEditor = false;
                pmShowPage(PmPageEditor);
                pmRefreshFolderButton();
                pmSetEditorDraftState();
                ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.editorText);
            } else {
                pmFoldersSyncFrame();
                pmSetHint("Folder saved.", false);
            }
        } else {
            pmSetHint("Enter a folder name.", true);
        }
    }
    free(raw);
}

static void pmVariableTypeChanged(void) {
    const PromptVar *selected = promptsVarAt(MSG(long, pm.variableType, "indexOfSelectedItem"));
    bool input = selected && !strcmp(selected->name, "input");
    ONE(void, pm.variableName, "setEnabled:", BOOL, input);
    ONE(void, pm.variableDefault, "setEnabled:", BOOL, input);
}

static void pmOpenVariable(const char *token, CGRect rect) {
    if (!pm.variablePopover) {
        pm.variablePopover = GET(CLS("NSPopover"), "new");
        ONE(void, pm.variablePopover, "setBehavior:", long, 1);
        ONE(void, pm.variablePopover, "setAnimates:", BOOL, NO);
        id controller = GET(CLS("NSViewController"), "new");
        id view = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 284, 152));
        ONE(void, controller, "setView:", id, view);
        ONE(void, pm.variablePopover, "setContentViewController:", id, controller);
        MSG(void, controller, "release");
        MSG(void, view, "release");
        pm.variableType = GET(CLS("NSPopUpButton"), "new");
        ONE(void, pm.variableType, "setFrame:", CGRect, CGRectMake(76, 112, 198, 28));
        for (int i = 0; i < promptsVarCount(); i++)
            ONE(void, pm.variableType, "addItemWithTitle:", id, STR(promptsVarAt(i)->label));
        ONE(void, pm.variableType, "setTarget:", id, pm.target);
        ONE(void, pm.variableType, "setAction:", SEL, sel_registerName("pmVariableType:"));
        ONE(void, view, "addSubview:", id, pm.variableType);
        MSG(void, pm.variableType, "release");
        const char *labels[] = {"Variable", "Name", "Default"};
        for (int i = 0; i < 3; i++) {
            double y = 118 - 34 * i;
            panelLabel(view, STR(labels[i]), CGRectMake(14, y, 62, 18), GET(CLS("NSColor"), "secondaryLabelColor"), 12);
            if (!i)
                continue;
            id field = ONE(id, CLS("NSTextField"), "textFieldWithString:", id, STR(""));
            ONE(void, field, "setFrame:", CGRect, CGRectMake(79, y - 2, 191, 23));
            ONE(void, field, "setBezelStyle:", long, 1);
            ONE(void, field, "setPlaceholderString:", id, STR(i == 1 ? "Input" : "Optional"));
            ONE(void, field, "setAccessibilityLabel:", id, STR(labels[i]));
            ONE(void, view, "addSubview:", id, field);
            if (i == 1)
                pm.variableName = field;
            else
                pm.variableDefault = field;
        }
        id done = pmMakePrimaryButton(CGRectMake(200, 10, 70, 25), "Done", "pmVariableDone:");
        ONE(void, done, "setKeyEquivalent:", id, STR("\r"));
        ONE(void, view, "addSubview:", id, done);
        ONE(void, view, "addSubview:", id,
            pmMakeFlatButton(CGRectMake(8, 10, 68, 25), "Remove", "pmVarRemove:", 12,
                             GET(CLS("NSColor"), "systemRedColor")));
    }
    const char *name = !strncmp(token, "input:", 6) ? token + 6 : "";
    const char *bar = strchr(name, '|');
    for (int i = 0; i < promptsVarCount(); i++)
        if (!strcmp(promptsVarAt(i)->name, *name ? "input" : token))
            ONE(void, pm.variableType, "selectItemAtIndex:", long, i);
    char *label = strndup(name, strcspn(name, "|"));
    ONE(void, pm.variableName, "setStringValue:", id, STR(label ? label : ""));
    free(label);
    ONE(void, pm.variableDefault, "setStringValue:", id, STR(bar ? bar + 1 : ""));
    pmVariableTypeChanged();
    ((void (*)(id, SEL, CGRect, id, long))objc_msgSend)(
        pm.variablePopover, sel_registerName("showRelativeToRect:ofView:preferredEdge:"), rect, pm.editorText, 3);
    if (MSG(BOOL, pm.variableName, "isEnabled"))
        ONE(void, pm.variableName, "selectText:", id, NULL);
}

static id pmVariableToken(void) {
    const PromptVar *selected = promptsVarAt(MSG(long, pm.variableType, "indexOfSelectedItem"));
    if (!selected)
        return NULL;
    const char *type = selected->name;
    if (strcmp(type, "input"))
        return STR(type);
    id name = GET(pm.variableName, "stringValue"), value = GET(pm.variableDefault, "stringValue");
    if (ONE(BOOL, name, "containsString:", id, STR("|")) || ONE(BOOL, name, "containsString:", id, STR("}")) ||
        ONE(BOOL, value, "containsString:", id, STR("}"))) {
        MSG(void, CLS("NSSound"), "beep");
        return NULL;
    }
    if (!MSG(unsigned long, name, "length") && !MSG(unsigned long, value, "length"))
        return STR("input");
    id token = ONE(id, STR("input:"), "stringByAppendingString:", id, name);
    if (MSG(unsigned long, value, "length")) {
        token = ONE(id, token, "stringByAppendingString:", id, STR("|"));
        token = ONE(id, token, "stringByAppendingString:", id, value);
    }
    return token;
}

// --- Target action methods ---
static void pmAction(id self, SEL cmd, id sender) {
    (void)self;
    if (cmd == sel_registerName("pmVariableType:")) {
        pmVariableTypeChanged();
    } else if (cmd == sel_registerName("pmMore:")) {
        int idx = pmSelectedStoreIndex();
        if (idx >= 0)
            pmShowContextMenu(idx, CGPointMake(pmWidth() - 40, -4));
        else
            pmShowPlusMenu(sender);
    } else if (cmd == sel_registerName("pmBack:"))
        pmShowPage(PmPageLibrary);
    else if (cmd == sel_registerName("pmRemoveFilter:"))
        pmFilterFolder("");
    else if (cmd == sel_registerName("pmRename:")) {
        pmOpenEditorForIndex((int)MSG(long, sender, "tag"), true);
        ONE(void, pm.editorTitle, "selectText:", id, NULL);
    } else if (cmd == sel_registerName("pmAdvanced:")) {
        pm.advanced = !pm.advanced;
        pmLayoutPanel();
    } else if (cmd == sel_registerName("pmRuleChange:")) {
        pmSetEditorDraftState();
    } else if (cmd == sel_registerName("pmClose:")) {
        if (pm.page == PmPageEditor)
            pmEditorBack(true);
        else
            pmClosePanel(true);
    } else if (cmd == sel_registerName("pmPlus:")) {
        if (pm.snippets)
            pmShowPlusMenu(sender);
        else
            pmOpenEditorForNew("", "", pm.filterId, pm.draft.active && !pm.draft.targetId[0]);
    } else if (cmd == sel_registerName("pmMenuNewPrompt:")) {
        pmOpenEditorForNew("", "", pm.filterId, pm.draft.active && !pm.draft.targetId[0]);
    } else if (cmd == sel_registerName("pmOpenFolders:")) {
        pmShowPage(PmPageFolders);
    } else if (cmd == sel_registerName("pmNewFolderFromEditor:")) {
        pmShowPage(PmPageFolders);
        pm.creatingFolderFromEditor = true;
        ONE(void, pm.headerTitle, "setStringValue:", id, STR("New Folder"));
        pmSetHint("Type folder name and press Return   Esc Back", false);
    } else if (cmd == sel_registerName("pmMenuImport:")) {
        pmImportDialog();
    } else if (cmd == sel_registerName("pmMenuExportAll:")) {
        pmExportDialog(-1);
    } else if (cmd == sel_registerName("pmEditorFolder:")) {
        pmShowFolderMenu(sender, false, -1);
    } else if (cmd == sel_registerName("pmEditorFolderChoice:")) {
        id fid = GET(sender, "representedObject");
        strlcpy(pm.editorFolderId, fid ? MSG(const char *, fid, "UTF8String") : "", sizeof pm.editorFolderId);
        pmRefreshFolderButton();
        pmSetEditorDraftState();
    } else if (cmd == sel_registerName("pmMoveFolderChoice:")) {
        int idx = (int)MSG(long, sender, "tag");
        id fid = GET(sender, "representedObject");
        if (promptsMoveItemToFolder(&pm.store, idx, fid ? MSG(const char *, fid, "UTF8String") : "",
                                    (int64_t)time(NULL))) {
            pmSaveStore();
            pmRebuildFilter(pm.store.items[idx].id);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
    } else if (cmd == sel_registerName("pmEditorVarBtn:")) {
        pmShowVarMenu(sender);
    } else if (cmd == sel_registerName("pmRemoveChip:")) {
        pmRemoveChip((int)MSG(long, sender, "tag"));
    } else if (cmd == sel_registerName("pmAppMode:")) {
        long mode = MSG(long, sender, "selectedSegment");
        pm.appPickerTarget = mode == 2 ? 2 : 1;
        if (!mode) {
            for (int i = 1; i <= 2; i++)
                ONE(void, pm.ruleFields[i], "setStringValue:", id, STR(""));
            pmSyncAppPickerButtons();
            pmSetEditorDraftState();
        }
        MSG(void, pm.appTable, "reloadData");
    } else if (cmd == sel_registerName("pmChipClick:")) {
        pmBeginChipEdit((int)MSG(long, sender, "tag"));
    } else if (cmd == sel_registerName("pmChipAdd:")) {
        pmBeginChipEdit(pm.chipCount);
    } else if (cmd == sel_registerName("pmAppsPicker:")) {
        pmOpenAppPicker(sender, 1);
    } else if (cmd == sel_registerName("pmExcludePicker:")) {
        pmOpenAppPicker(sender, 2);
    } else if (cmd == sel_registerName("pmAppTableClick:")) {
        pmAppTableClick(self, cmd, sender);
    } else if (cmd == sel_registerName("pmAppPickerClear:")) {
        ONE(void, pm.ruleFields[pm.appPickerTarget], "setStringValue:", id, STR(""));
        pmSyncAppPickerButtons();
        pmSetEditorDraftState();
        if (pm.appTable)
            MSG(void, pm.appTable, "reloadData");
    } else if (cmd == sel_registerName("pmAppPickerDone:")) {
        pmCloseAppPicker();
    } else if (cmd == sel_registerName("pmVarReplace:") || cmd == sel_registerName("pmVariableDone:")) {
        id vname = cmd == sel_registerName("pmVariableDone:") ? pmVariableToken() : GET(sender, "representedObject");
        if (vname && pm.editorText && pm.varEditRange.length) {
            id pill = pmMakeVarAttachment(MSG(const char *, vname, "UTF8String"), 13.0, uiInkColor(0.92));
            id storage = GET(pm.editorText, "textStorage");
            pm.dirtyApplyingTokens = true;
            ((void (*)(id, SEL, PmRange, id))objc_msgSend)(
                storage, sel_registerName("replaceCharactersInRange:withAttributedString:"), pm.varEditRange, pill);
            pm.dirtyApplyingTokens = false;
            MSG(void, pm.variablePopover, "close");
            ONE(void, pm.editorPlaceholder, "setHidden:", BOOL, MSG(unsigned long, storage, "length") > 0);
            pmUpdateAdaptiveEditorHeight();
            pmSetEditorDraftState();
        }
    } else if (cmd == sel_registerName("pmVarRemove:")) {
        if (pm.editorText && pm.varEditRange.length) {
            id storage = GET(pm.editorText, "textStorage");
            pm.dirtyApplyingTokens = true;
            ((void (*)(id, SEL, PmRange, id))objc_msgSend)(
                storage, sel_registerName("replaceCharactersInRange:withString:"), pm.varEditRange, STR(""));
            pm.dirtyApplyingTokens = false;
            MSG(void, pm.variablePopover, "close");
            ONE(void, pm.editorPlaceholder, "setHidden:", BOOL, MSG(unsigned long, storage, "length") > 0);
            pmUpdateAdaptiveEditorHeight();
            pmSetEditorDraftState();
        }
    } else if (cmd == sel_registerName("pmInsertVar:")) {
        id vname = GET(sender, "representedObject");
        if (vname)
            pmInsertVariableToken(MSG(const char *, vname, "UTF8String"));
    } else if (cmd == sel_registerName("pmEditorSave:")) {
        pmSaveEditor();
    } else if (cmd == sel_registerName("pmEditorCancel:")) {
        pmEditorBack(false);
    } else if (cmd == sel_registerName("pmEditorDiscard:")) {
        pmClearEditorDraft();
        pmRebuildFilter(pm.editingId[0] ? pm.editingId : NULL);
        pmShowPage(PmPageLibrary);
    } else if (cmd == sel_registerName("pmEditorKeepDraft:")) {
        pm.confirmingLeave = false;
        pmShowPage(PmPageLibrary);
    } else if (cmd == sel_registerName("pmFoldersAdd:")) {
        pmSubmitFolderField();
    } else if (cmd == sel_registerName("pmFoldersBack:")) {
        if (pm.creatingFolderFromEditor) {
            pm.creatingFolderFromEditor = false;
            pmShowPage(PmPageEditor);
            pmRefreshFolderButton();
        } else {
            pmRebuildFilter(NULL);
            pmShowPage(PmPageLibrary);
        }
    } else if (cmd == sel_registerName("pmInputCancel:")) {
        pmClearAnswers();
        if (expansion.form.field || expansion.form.expected)
            pmClosePanel(true);
        else
            pmShowPage(pm.inputOrigin);
    } else if (cmd == sel_registerName("pmInputConfirm:")) {
        pmConfirmInput();
    } else if (cmd == sel_registerName("pmCtxInsert:")) {
        pmCommitPrompt((int)MSG(long, sender, "tag"), false, false);
    } else if (cmd == sel_registerName("pmCtxCopy:")) {
        pmCommitPrompt((int)MSG(long, sender, "tag"), true, false);
    } else if (cmd == sel_registerName("pmCtxPreview:")) {
        pmShowPage(PmPagePreview);
    } else if (cmd == sel_registerName("pmCtxEdit:")) {
        pmOpenEditorForIndex((int)MSG(long, sender, "tag"), true);
    } else if (cmd == sel_registerName("pmCtxDuplicate:")) {
        int idx = (int)MSG(long, sender, "tag");
        int dup = promptsDuplicateItem(&pm.store, idx, (int64_t)time(NULL));
        if (dup >= 0) {
            pmSaveStore();
            pmRebuildFilter(pm.store.items[dup].id);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
    } else if (cmd == sel_registerName("pmTest:")) {
        int idx = pmSelectedStoreIndex();
        if (idx < 0)
            return;
        const TriggerRule *rule = &pm.store.items[idx].trigger;
        if ((rule->flags & TriggerOff) || !triggerAdd(&pm.testIndex, rule, idx) || !pm.testIndex.count ||
            !triggerCompile(&pm.testIndex)) {
            triggerFree(&pm.testIndex);
            pmSetHint("No active trigger to test", true);
            return;
        }
        pm.testing = true;
        ONE(void, pm.fullPreviewText, "setString:", id, STR(""));
        pmShowPage(PmPagePreview);
    } else if (cmd == sel_registerName("pmToggleEnabled:")) {
        int idx = (int)MSG(long, sender, "tag");
        if (idx < 0 || idx >= pm.store.count)
            return;
        PromptItem *it = &pm.store.items[idx];
        TriggerRule rule = it->trigger;
        rule.flags ^= TriggerOff;
        if (!(rule.flags & TriggerOff) && pmRuleConflict(&rule, it->id)) {
            pmSetHint("Trigger conflict · Edit the trigger or app scope before enabling", true);
            return;
        }
        it->trigger = rule;
        it->updatedAt = time(NULL);
        expansionRebuild();
        pmSaveStore();
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
    } else if (cmd == sel_registerName("pmCtxPin:")) {
        int idx = (int)MSG(long, sender, "tag");
        if (promptsTogglePin(&pm.store, idx, (int64_t)time(NULL))) {
            pmSaveStore();
            pmRebuildFilter(pm.store.items[idx].id);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
    } else if (cmd == sel_registerName("pmCtxExport:")) {
        pmExportDialog((int)MSG(long, sender, "tag"));
    } else if (cmd == sel_registerName("pmCtxDelete:")) {
        int idx = (int)MSG(long, sender, "tag");
        if (promptsDeleteItem(&pm.store, idx)) {
            expansionRebuild();
            pmSaveStore();
            pmRebuildFilter(NULL);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
    }
}

static void pmControlTextDidChange(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    id obj = note ? GET(note, "object") : NULL;
    if (obj == pm.searchField && !pm.suppressSearchEvent) {
        id s = NULL;
        id info = note ? GET(note, "userInfo") : NULL;
        id editor = info ? ONE(id, info, "objectForKey:", id, STR("NSFieldEditor")) : NULL;
        if (editor)
            s = GET(editor, "string");
        if (!s)
            s = GET(pm.searchField, "stringValue");
        const char *u = s ? MSG(const char *, s, "UTF8String") : "";
        clipUtf8Copy(u ? u : "", pm.query, sizeof pm.query, false);
        pm.selected = 0;
        pm.scrollOffset = 0;
        pm.scrollRemainder = 0;
        pm.hoverRow = -1;
        pm.deletingIndex = -1;
        pmRebuildFilter(NULL);
        pmLayoutPanel();
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
    } else if (obj == pm.appSearchField) {
        pmFilterAppCatalog();
    } else if (obj == pm.chipEditField) {
        id s = GET(pm.chipEditField, "stringValue");
        const char *u = s ? MSG(const char *, s, "UTF8String") : "";
        if (u && strchr(u, ',')) {
            pmCommitChipEdit(false);
            if (pm.chipEditIndex < 0 && pm.chipCount < 16)
                pmBeginChipEdit(pm.chipCount);
        }
    } else if (obj == pm.editorTitle || obj == pm.ruleFields[0] || obj == pm.ruleFields[1] || obj == pm.ruleFields[2]) {
        pmSetEditorDraftState();
    }
}

static void pmCheckBraceAutocomplete(void) {
    if (!pm.editorText || pm.varAutoPending)
        return;
    id storage = GET(pm.editorText, "textStorage");
    PmRange sel =
#ifdef __x86_64__
        ({
            PmRange r;
            ((void (*)(PmRange *, id, SEL))objc_msgSend_stret)(&r, pm.editorText, sel_registerName("selectedRange"));
            r;
        });
#else
        MSG(PmRange, pm.editorText, "selectedRange");
#endif
    if (sel.length || sel.location < 2)
        return;
    id str = GET(storage, "string");
    unsigned long len = MSG(unsigned long, str, "length");
    if (sel.location > len)
        return;
    // Check if the last 2 characters before caret are literally "{{"
    id tail = ((id (*)(id, SEL, PmRange))objc_msgSend)(str, sel_registerName("substringWithRange:"),
                                                       (PmRange){sel.location - 2, 2});
    if (!tail || !ONE(BOOL, tail, "isEqualToString:", id, STR("{{")))
        return;
    pm.varAutoPending = true;
    id menu = GET(CLS("NSMenu"), "new");
    char date[64], tomorrow[64], clock[16];
    expansionDates(date, tomorrow, clock);
    for (int i = 0; i < promptsVarCount(); i++) {
        const PromptVar *v = promptsVarAt(i);
        char label[96];
        if (!strcmp(v->name, "date"))
            snprintf(label, sizeof label, "%s  (%s)", v->label, date);
        else if (!strcmp(v->name, "tomorrow"))
            snprintf(label, sizeof label, "%s  (%s)", v->label, tomorrow);
        else if (!strcmp(v->name, "time"))
            snprintf(label, sizeof label, "%s  (%s)", v->label, clock);
        else
            snprintf(label, sizeof label, "%s  %s", v->label, v->token);
        pmAddMenuItem(menu, label, "pmVarReplace:", i, STR(v->name));
    }
    pm.varEditRange = (PmRange){sel.location - 2, 2};
    CGRect caret = ((CGRect (*)(id, SEL, PmRange, unsigned long *))objc_msgSend)(
        pm.editorText, sel_registerName("firstRectForCharacterRange:actualRange:"), pm.varEditRange, NULL);
    CGRect winRect =
        ((CGRect (*)(id, SEL, CGRect))objc_msgSend)(pm.panel, sel_registerName("convertRectFromScreen:"), caret);
    CGPoint pt =
        ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(pm.editorText, sel_registerName("convertPoint:fromView:"),
                                                          CGPointMake(winRect.origin.x, winRect.origin.y - 2), NULL);
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, pt, pm.editorText);
    MSG(void, menu, "release");
    pm.varAutoPending = false;
}

static void pmUpdateAdaptiveEditorHeight(void) {
    if (!pm.editorText || pm.page != PmPageEditor)
        return;
    id lm = GET(pm.editorText, "layoutManager");
    id tc = GET(pm.editorText, "textContainer");
    if (!lm || !tc)
        return;
    ONE(void, lm, "ensureLayoutForTextContainer:", id, tc);
    CGRect used = ONE(CGRect, lm, "usedRectForTextContainer:", id, tc);
    double nextH = fmax(102.0, fmin(218.0, ceil(used.size.height)));
    if (fabs(nextH - pm.editorContentH) >= 12.0) {
        pm.editorContentH = nextH;
        pmLayoutPanel();
    }
}

static void pmTextViewClickedCell(id self, SEL cmd, id view, id cell, CGRect rect, unsigned long index) {
    (void)self;
    (void)cmd;
    if (view != pm.editorText || pm.page != PmPageEditor)
        return;
    id name = objc_getAssociatedObject(cell, &kPmVarAssocKey);
    if (!name)
        return;
    pm.varEditRange = (PmRange){index, 1};
    const char *cur = MSG(const char *, name, "UTF8String");
    pmOpenVariable(cur, rect);
}

static void pmControlTextDidEndEditing(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    id obj = note ? GET(note, "object") : NULL;
    if (obj == pm.chipEditField && pm.chipEditIndex >= 0)
        pmCommitChipEdit(false);
}

static void pmBeginInput(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    if (pm.page == PmPageInput)
        pmHighlightInput(GET(note, "object"));
}

// Replay only the bounded suffix at the test caret. No event tap, pasteboard write or external target.
static void pmTestExpansion(void) {
    PmRange caret = MSG(PmRange, pm.fullPreviewText, "selectedRange");
    if (caret.length || !caret.location)
        return;
    CFStringRef string = (CFStringRef)GET(pm.fullPreviewText, "string");
    CFIndex end = caret.location, start = end > TriggerBytes ? end - TriggerBytes : 0;
    if (CFStringIsSurrogateLowCharacter(CFStringGetCharacterAtIndex(string, start)))
        start++;
    UInt8 bytes[4 * TriggerBytes + 1];
    CFIndex used = 0;
    CFStringGetBytes(string, CFRangeMake(start, end - start), kCFStringEncodingUTF8, 0, false, bytes, sizeof bytes - 1,
                     &used);
    TriggerBuffer buffer = {0};
    const TriggerEntry *hit = NULL;
    for (CFIndex i = 0; i < used;) {
        CFIndex next = i + 1;
        while (next < used && (bytes[next] & 0xc0) == 0x80)
            next++;
        char scalar[5] = {0};
        memcpy(scalar, bytes + i, next - i);
        hit = triggerFeed(&pm.testIndex, &buffer, scalar);
        i = next;
    }
    if (!hit)
        return;
    CFIndex n = MSG(unsigned long, STR(hit->key), "length") + !!(hit->flags & TriggerSpace);
    if (n > end || ((hit->flags & TriggerWord) && end > n &&
                    !expansionBoundaryChar(CFStringGetCharacterAtIndex(string, end - n - 1))))
        return;
    pm.testRange = (PmRange){end - n, n};
    pmCommitPrompt(hit->item, false, false);
}

static void pmTextDidChange(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    id obj = note ? GET(note, "object") : NULL;
    if (pm.testing && pm.page == PmPagePreview && obj == pm.fullPreviewText && !MSG(BOOL, obj, "hasMarkedText"))
        pmTestExpansion();
    else if (pm.page == PmPageInput && obj != pm.resolvedText)
        pmLivePreview();
    else if (obj == pm.editorText && !pm.dirtyApplyingTokens) {
        if (pm.editorPlaceholder) {
            id st = GET(pm.editorText, "textStorage");
            ONE(void, pm.editorPlaceholder, "setHidden:", BOOL, st &&MSG(unsigned long, st, "length") > 0);
        }
        pmApplyTokensToEditorIfNeeded();
        pmCheckBraceAutocomplete();
        pmUpdateAdaptiveEditorHeight();
        pmSetEditorDraftState();
    }
}

// --- Keyboard Handling ---
static bool pmHandleKey(unsigned short code, unsigned long mods, bool isRepeat) {
    bool cmd = (mods & (1UL << 20)) != 0;
    bool shift = (mods & (1UL << 17)) != 0;
    bool ctrl = (mods & (1UL << 18)) != 0;
    bool enter = code == kVK_Return || code == kVK_ANSI_KeypadEnter;

    if (pm.page == PmPageEditor) {
        if (enter && !shift && GET(pm.panel, "firstResponder") == pm.editorText) {
            id str = GET(pm.editorText, "string");
            PmRange sel = MSG(PmRange, pm.editorText, "selectedRange");
            id tail = ONE(id, str, "substringFromIndex:", unsigned long, sel.location + sel.length);
            if (ONE(BOOL, tail, "hasPrefix:", id, STR("}}")) &&
                ONE(BOOL, str, "containsString:", id, STR("{{input:"))) {
                ONE(void, pm.editorText, "setSelectedRange:", PmRange, ((PmRange){sel.location + sel.length + 2, 0}));
                pmApplyTokensToEditorIfNeeded();
                pmSetEditorDraftState();
                return true;
            }
        }
        if (pm.chipEditIndex >= 0 && cmd && code == kVK_ANSI_S) {
            if (!isRepeat)
                pmSaveEditor();
            return true;
        }
        if (pm.chipEditIndex >= 0) {
            if (code == kVK_Escape) {
                if (!isRepeat)
                    pmCommitChipEdit(true);
                return true;
            }
            if (enter || code == kVK_Tab) {
                if (!isRepeat)
                    pmCommitChipEdit(false);
                return true;
            }
            return false;
        }
        if (pm.appPopover && MSG(BOOL, pm.appPopover, "isShown")) {
            if (code == kVK_Escape) {
                if (!isRepeat)
                    pmCloseAppPicker();
                return true;
            }
            return false;
        }
        if (code == kVK_Escape) {
            if (!isRepeat)
                pmEditorBack(false);
            return true;
        }
        if (cmd && code == kVK_ANSI_S) {
            if (!isRepeat)
                pmSaveEditor();
            return true;
        }
        if (cmd && shift && code == kVK_ANSI_N) {
            if (!isRepeat)
                pmAction(NULL, sel_registerName("pmNewFolderFromEditor:"), NULL);
            return true;
        }
        if (pm.confirmingLeave && enter && !isRepeat) {
            pmSaveEditor();
            return true;
        }
        if (pm.chipFocusIndex >= 0) {
            if (code == kVK_LeftArrow) {
                pm.chipFocusIndex = pm.chipFocusIndex > 0 ? pm.chipFocusIndex - 1 : 0;
                pmLayoutChipStrip();
                return true;
            }
            if (code == kVK_RightArrow) {
                if (pm.chipFocusIndex < pm.chipCount - 1) {
                    pm.chipFocusIndex++;
                    pmLayoutChipStrip();
                } else {
                    pm.chipFocusIndex = -1;
                    pmLayoutChipStrip();
                    ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.chipAddBtn);
                }
                return true;
            }
            if (code == kVK_Delete || code == kVK_ForwardDelete) {
                pmRemoveChip(pm.chipFocusIndex);
                return true;
            }
            if (enter) {
                pmBeginChipEdit(pm.chipFocusIndex);
                return true;
            }
        }
        if (code == kVK_Tab && !cmd && !ctrl) {
            id first = GET(pm.panel, "firstResponder");
            id fields[] = {pm.editorTitle, pm.editorFolderBtn, pm.chipAddBtn, pm.appsBtn,
                           pm.advancedBtn, pm.excludeBtn,      pm.options[0], pm.options[1],
                           pm.options[2],  pm.options[3],      pm.editorText, pm.editorVarBtn};
            int count = sizeof fields / sizeof *fields, i = 0;
            for (; i < count; i++)
                if (first == fields[i] || (i == 0 && GET(fields[i], "currentEditor")))
                    break;
            pm.chipFocusIndex = -1;
            do {
                i = (i + count + (shift ? -1 : 1)) % count;
            } while (!fields[i] || MSG(BOOL, fields[i], "isHiddenOrHasHiddenAncestor"));
            id next = fields[i];
            ONE(BOOL, pm.panel, "makeFirstResponder:", id, next);
            pmLayoutChipStrip();
            return true;
        }
        return false;
    }

    if (pm.page == PmPageInput) {
        if (code == kVK_Escape) {
            if (!isRepeat)
                pmAction(NULL, sel_registerName("pmInputCancel:"), NULL);
            return true;
        }
        if (pm.currentAnswer && code == kVK_Tab) {
            if (isRepeat)
                return true;
            id first = GET(pm.panel, "firstResponder");
            for (PromptAnswer *a = pm.answers; a; a = a->next)
                if (pmAnswerField(a) == first) {
                    pm.currentAnswer = a;
                    break;
                }
            PromptAnswer *next = pm.currentAnswer->next;
            if (shift) {
                next = pm.answers;
                while (next->next && next->next != pm.currentAnswer)
                    next = next->next;
            }
            pmFocusAnswer(next ? next : pm.answers);
            return true;
        }
        if ((enter && (cmd || !shift)) && !isRepeat) {
            pmAction(NULL, sel_registerName("pmInputConfirm:"), NULL);
            return true;
        }
        return false;
    }

    if (pm.page == PmPageFolders) {
        if (code == kVK_Escape) {
            if (pm.deletingFolderIndex >= 0) {
                pm.deletingFolderIndex = -1;
                pmSetHint(pmFoldersHint, false);
            } else if (pm.renamingFolderIndex >= 0) {
                pm.renamingFolderIndex = -1;
                ONE(void, pm.foldersField, "setStringValue:", id, STR(""));
                ONE(void, pm.foldersAddBtn, "setTitle:", id, STR("Add"));
                pmSetHint(pmFoldersHint, false);
            } else {
                pmAction(NULL, sel_registerName("pmFoldersBack:"), NULL);
            }
            return true;
        }
        if (enter && !isRepeat) {
            if (pm.deletingFolderIndex >= 0) {
                if (promptsDeleteFolder(&pm.store, pm.deletingFolderIndex)) {
                    pmSaveStore();
                    pm.deletingFolderIndex = -1;
                    if (pm.selectedFolderRow >= pm.store.folderCount)
                        pm.selectedFolderRow = pm.store.folderCount > 0 ? pm.store.folderCount - 1 : 0;
                    pmFoldersSyncFrame();
                    pmSetHint("Folder deleted. Prompts unfiled.", false);
                }
            } else {
                pmSubmitFolderField();
            }
            return true;
        }
        if (code == kVK_UpArrow || code == kVK_DownArrow) {
            int dir = code == kVK_UpArrow ? -1 : 1;
            if (cmd && pm.store.folderCount > 1) {
                int to = pm.selectedFolderRow + dir;
                if (promptsMoveFolder(&pm.store, pm.selectedFolderRow, to)) {
                    pm.selectedFolderRow = to;
                    pmSaveStore();
                    ONE(void, pm.foldersList, "setNeedsDisplay:", BOOL, YES);
                }
            } else if (pm.store.folderCount > 0) {
                pm.selectedFolderRow += dir;
                if (pm.selectedFolderRow < 0)
                    pm.selectedFolderRow = 0;
                if (pm.selectedFolderRow >= pm.store.folderCount)
                    pm.selectedFolderRow = pm.store.folderCount - 1;
                ONE(void, pm.foldersList, "setNeedsDisplay:", BOOL, YES);
            }
            return true;
        }
        if (cmd && (code == kVK_Delete || code == kVK_ForwardDelete) && !isRepeat && pm.store.folderCount > 0) {
            if (pm.deletingFolderIndex != pm.selectedFolderRow) {
                pm.deletingFolderIndex = pm.selectedFolderRow;
                char msg[128];
                snprintf(msg, sizeof msg, "Delete folder “%s”?   ↵ Confirm   Esc Cancel",
                         pm.store.folders[pm.selectedFolderRow].name);
                pmSetHint(msg, true);
            } else {
                promptsDeleteFolder(&pm.store, pm.deletingFolderIndex);
                pmSaveStore();
                pm.deletingFolderIndex = -1;
                if (pm.selectedFolderRow >= pm.store.folderCount)
                    pm.selectedFolderRow = pm.store.folderCount > 0 ? pm.store.folderCount - 1 : 0;
                pmFoldersSyncFrame();
                pmSetHint(pmFoldersHint, false);
            }
            return true;
        }
        return false;
    }

    if (pm.page == PmPagePreview) {
        if (code == kVK_Escape || code == kVK_Tab) {
            if (!isRepeat)
                pmShowPage(PmPageLibrary);
            return true;
        }
        if (pm.testing)
            return false;
        int idx = pmSelectedStoreIndex();
        if (enter && !isRepeat && idx >= 0) {
            pmCommitPrompt(idx, false, false);
            return true;
        }
        if (cmd && code == kVK_ANSI_C && !isRepeat && idx >= 0) {
            pmCommitPrompt(idx, true, false);
            return true;
        }
        if (cmd && code == kVK_ANSI_E && !isRepeat && idx >= 0) {
            pmOpenEditorForIndex(idx, true);
            return true;
        }
        if (cmd && code == kVK_ANSI_P && !isRepeat && idx >= 0) {
            promptsTogglePin(&pm.store, idx, (int64_t)time(NULL));
            pmSaveStore();
            pmRebuildFilter(pm.store.items[idx].id);
            pmShowPage(PmPagePreview);
            return true;
        }
        return false;
    }

    // --- Library Page ---
    if (pm.filterId[0] && !pm.query[0] && !cmd && pm.deletingIndex < 0 && (code == kVK_Delete || code == kVK_Escape)) {
        pmFilterFolder("");
        return true;
    }
    if (code == kVK_Escape) {
        if (pm.deletingIndex >= 0) {
            pm.deletingIndex = -1;
            pmSetHint(pmLibraryHint, false);
        } else if (pm.query[0]) {
            pm.query[0] = '\0';
            pm.suppressSearchEvent = true;
            ONE(void, pm.searchField, "setStringValue:", id, STR(""));
            pm.suppressSearchEvent = false;
            pm.selected = 0;
            pm.scrollOffset = 0;
            pmRebuildFilter(NULL);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        } else {
            pmClosePanel(true);
        }
        return true;
    }
    if (code == kVK_UpArrow || (ctrl && code == kVK_ANSI_P)) {
        if (pm.matchCount > 0) {
            pm.selected = pm.selected > 0 ? pm.selected - 1 : 0;
            pm.deletingIndex = -1;
            pmSetHint(pmLibraryHint, false);
            pmEnsureRowVisible();
            pmSyncScroller();
            pmUpdatePreviewStrip();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
        return true;
    }
    if (code == kVK_DownArrow || (ctrl && code == kVK_ANSI_N)) {
        if (pm.matchCount > 0) {
            pm.selected = pm.selected + 1 < pm.matchCount ? pm.selected + 1 : pm.matchCount - 1;
            pm.deletingIndex = -1;
            pmSetHint(pmLibraryHint, false);
            pmEnsureRowVisible();
            pmSyncScroller();
            pmUpdatePreviewStrip();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
        return true;
    }
    if (code == kVK_Tab && !isRepeat && pm.matchCount > 0) {
        pmShowPage(PmPagePreview);
        return true;
    }
    if (cmd && shift && code == kVK_ANSI_N && !isRepeat) {
        pmShowPage(PmPageFolders);
        return true;
    }
    if (cmd && code == kVK_ANSI_N && !isRepeat) {
        pmOpenEditorForNew(pm.query[0] ? pm.query : "", "", pm.filterId,
                           pm.query[0] == '\0' && pm.draft.active && !pm.draft.targetId[0]);
        return true;
    }
    int idx = pmSelectedStoreIndex();
    if (enter && !isRepeat) {
        if (pm.deletingIndex >= 0) {
            if (promptsDeleteItem(&pm.store, pm.deletingIndex)) {
                expansionRebuild();
                pmSaveStore();
                pm.deletingIndex = -1;
                pmSetHint(pmLibraryHint, false);
                pmRebuildFilter(NULL);
                pmLayoutPanel();
                ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
            }
            return true;
        }
        if (pm.matchCount == 0) {
            pmOpenEditorForNew(pm.query[0] ? pm.query : "", "", pm.filterId,
                               pm.query[0] == '\0' && pm.draft.active && !pm.draft.targetId[0]);
            return true;
        }
        if (idx >= 0)
            pmCommitPrompt(idx, false, false);
        return true;
    }
    if (idx < 0)
        return false;
    if (cmd && code == kVK_ANSI_C && !isRepeat) {
        pmCommitPrompt(idx, true, false);
        return true;
    }
    if (cmd && code == kVK_ANSI_E && !isRepeat) {
        pmOpenEditorForIndex(idx, true);
        return true;
    }
    if (cmd && code == kVK_ANSI_D && !isRepeat) {
        int dup = promptsDuplicateItem(&pm.store, idx, (int64_t)time(NULL));
        if (dup >= 0) {
            pmSaveStore();
            pmRebuildFilter(pm.store.items[dup].id);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
            pmSetHint(pm.snippets ? "Duplicated snippet." : "Duplicated prompt.", false);
        }
        return true;
    }
    if (cmd && code == kVK_ANSI_P && !isRepeat) {
        promptsTogglePin(&pm.store, idx, (int64_t)time(NULL));
        pmSaveStore();
        pmRebuildFilter(pm.store.items[idx].id);
        ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        return true;
    }
    if (cmd && (code == kVK_Delete || code == kVK_ForwardDelete) && !isRepeat) {
        if (pm.deletingIndex != idx) {
            pm.deletingIndex = idx;
            char msg[160];
            snprintf(msg, sizeof msg, "Delete “%s”?   ↵ Confirm   Esc Cancel", pm.store.items[idx].title);
            pmSetHint(msg, true);
        } else {
            promptsDeleteItem(&pm.store, idx);
            expansionRebuild();
            pmSaveStore();
            pm.deletingIndex = -1;
            pmSetHint(pmLibraryHint, false);
            pmRebuildFilter(NULL);
            pmLayoutPanel();
            ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
        }
        return true;
    }
    return false;
}

static id pmMonitorKey(id ev, uint64_t gen, id keyWindow) {
    if (!pm.visible || pm.openGen != gen || keyWindow != pm.panel || GET(ev, "window") != pm.panel)
        return ev;
    id responder = GET(pm.panel, "firstResponder");
    if (responder && ONE(BOOL, responder, "respondsToSelector:", SEL, sel_registerName("hasMarkedText")) &&
        MSG(BOOL, responder, "hasMarkedText"))
        return ev;
    return pmHandleKey(MSG(unsigned short, ev, "keyCode"), MSG(unsigned long, ev, "modifierFlags"),
                       MSG(BOOL, ev, "isARepeat"))
               ? NULL
               : ev;
}

// --- Panel Construction ---
static id pmMakeTextViewInScroll(id parent, CGRect frame, bool editable, double fontSize, id *outScroll) {
    id scroll = ONE(id, GET(CLS("NSScrollView"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, scroll, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, scroll, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, scroll, "setDrawsBackground:", BOOL, NO);
    ONE(void, scroll, "setBorderType:", long, 0);
    ONE(void, parent, "addSubview:", id, scroll);

    id tv = ONE(id, GET(CLS("NSTextView"), "alloc"), "initWithFrame:", CGRect,
                CGRectMake(0, 0, frame.size.width, frame.size.height));
    ONE(void, tv, "setEditable:", BOOL, editable ? YES : NO);
    ONE(void, tv, "setSelectable:", BOOL, YES);
    ONE(void, tv, "setRichText:", BOOL, YES);
    ONE(void, tv, "setAllowsUndo:", BOOL, editable ? YES : NO);
    ONE(void, tv, "setDrawsBackground:", BOOL, NO);
    ONE(void, tv, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, tv, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, fontSize));
    ONE(void, tv, "setFocusRingType:", long, 1);
    ONE(void, tv, "setVerticallyResizable:", BOOL, YES);
    ONE(void, tv, "setHorizontallyResizable:", BOOL, NO);
    ONE(void, tv, "setAutoresizingMask:", unsigned long, 2);
    ONE(void, tv, "setTextContainerInset:", CGSize, CGSizeMake(6, 6));
    id tc = GET(tv, "textContainer");
    ONE(void, tc, "setWidthTracksTextView:", BOOL, YES);
    ONE(void, tv, "setInsertionPointColor:", id, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, scroll, "setDocumentView:", id, tv);
    if (outScroll)
        *outScroll = scroll;
    MSG(void, tv, "release");
    MSG(void, scroll, "release");
    return tv;
}

static void pmEnsurePanel(void) {
    pmInitIndices();
    if (pm.panel)
        return;
    uiInstallEditMenu();
    pmEnsureAttrs();

    Class delCls = CLS("OrbitPromptDelegate");
    if (!delCls) {
        delCls = objc_allocateClassPair(CLS("NSObject"), "OrbitPromptDelegate", 0);
        const char *acts[] = {
            "pmVariableDone:",
            "pmVariableType:",
            "pmMore:",
            "pmBack:",
            "pmRemoveFilter:",
            "pmRename:",
            "pmAdvanced:",
            "pmRuleChange:",
            "pmClose:",
            "pmPlus:",
            "pmMenuNewPrompt:",
            "pmOpenFolders:",
            "pmNewFolderFromEditor:",
            "pmMenuImport:",
            "pmMenuExportAll:",
            "pmEditorFolder:",
            "pmEditorFolderChoice:",
            "pmMoveFolderChoice:",
            "pmEditorVarBtn:",
            "pmInsertVar:",
            "pmChipClick:",
            "pmChipAdd:",
            "pmAppsPicker:",
            "pmExcludePicker:",
            "pmAppTableClick:",
            "pmAppPickerClear:",
            "pmAppPickerDone:",
            "pmVarReplace:",
            "pmVarRemove:",
            "pmEditorSave:",
            "pmEditorCancel:",
            "pmEditorDiscard:",
            "pmEditorKeepDraft:",
            "pmFoldersAdd:",
            "pmFoldersBack:",
            "pmInputCancel:",
            "pmInputConfirm:",
            "pmCtxInsert:",
            "pmCtxCopy:",
            "pmCtxPreview:",
            "pmCtxEdit:",
            "pmCtxDuplicate:",
            "pmCtxPin:",
            "pmRemoveChip:",
            "pmAppMode:",
            "pmToggleEnabled:",
            "pmTest:",
            "pmCtxExport:",
            "pmCtxDelete:",
        };
        for (size_t i = 0; i < sizeof acts / sizeof *acts; i++)
            class_addMethod(delCls, sel_registerName(acts[i]), (IMP)pmAction, "v@:@");
        class_addMethod(delCls, sel_registerName("controlTextDidChange:"), (IMP)pmControlTextDidChange, "v@:@");
        class_addMethod(delCls, sel_registerName("controlTextDidEndEditing:"), (IMP)pmControlTextDidEndEditing, "v@:@");
        class_addMethod(delCls, sel_registerName("textDidBeginEditing:"), (IMP)pmBeginInput, "v@:@");
        class_addMethod(delCls, sel_registerName("textDidChange:"), (IMP)pmTextDidChange, "v@:@");
        class_addMethod(delCls, sel_registerName("numberOfRowsInTableView:"), (IMP)pmAppTableRows, "q@:@");
        class_addMethod(delCls, sel_registerName("tableView:viewForTableColumn:row:"), (IMP)pmAppTableViewForCol,
                        "@@:@@q");
        class_addMethod(delCls, sel_registerName("textView:clickedOnCell:inRect:atIndex:"), (IMP)pmTextViewClickedCell,
                        "v@:@@{CGRect={CGPoint=dd}{CGSize=dd}}Q");
        objc_registerClassPair(delCls);
    }
    pm.target = GET(delCls, "new");

    // Header chrome
    OrbitPanel surface =
        makeOrbitPanel(CLS("NSView"), pm.target, sel_registerName("pmClose:"), "Search prompts…", pmLibraryHint);
    id panel = surface.panel, fx = surface.fxView, search = surface.searchField, listWrap = surface.listView;
    pmSingleLine(search);
    id hTitle = panelLabel(fx, STR(pm.snippets ? "New Snippet" : "New Prompt"), CGRectMake(48, 0, pmWidth() - 86, 22),
                           uiInkColor(0.92), 13.5);
    ONE(void, hTitle, "setHidden:", BOOL, YES);
    ONE(void, GET(hTitle, "cell"), "setLineBreakMode:", long, 4);

    id plusBtn = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"),
        clipSymbol("plus", "New entry or folder", 11.5, 0.2), pm.target, sel_registerName("pmPlus:"));
    ONE(void, plusBtn, "setBordered:", BOOL, NO);
    ONE(void, plusBtn, "setToolTip:", id, STR("New (⌘N) / Menu"));
    ONE(void, fx, "addSubview:", id, plusBtn);

    pm.moreBtn = pmMakeFlatButton(CGRectZero, "", "pmMore:", 11, uiInkColor(.72));
    pm.backBtn = pmMakeFlatButton(CGRectZero, "", "pmBack:", 11, uiInkColor(.65));
    ONE(void, pm.moreBtn, "setImage:", id, clipSymbol("ellipsis", "More actions", 12, .25));
    ONE(void, pm.backBtn, "setImage:", id, clipSymbol("chevron.left", "Back", 11, .25));
    ONE(void, pm.moreBtn, "setAccessibilityLabel:", id, STR("More actions"));
    ONE(void, pm.backBtn, "setAccessibilityLabel:", id, STR("Back"));
    ONE(void, pm.moreBtn, "setToolTip:", id, STR("More actions"));
    ONE(void, pm.backBtn, "setToolTip:", id, STR("Back (Esc)"));
    ONE(void, fx, "addSubview:", id, pm.moreBtn);
    ONE(void, fx, "addSubview:", id, pm.backBtn);
    // --- Library Wrap ---
    Class listCls = CLS("OrbitPromptListView");
    if (!listCls) {
        listCls = objc_allocateClassPair(CLS("NSView"), "OrbitPromptListView", 0);
        class_addMethod(listCls, sel_registerName("drawRect:"), (IMP)pmListDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(listCls, sel_registerName("mouseDown:"), (IMP)pmListMouseDown, "v@:@");
        class_addMethod(listCls, sel_registerName("rightMouseDown:"), (IMP)pmListRightMouseDown, "v@:@");
        class_addMethod(listCls, sel_registerName("mouseMoved:"), (IMP)pmListMouseMoved, "v@:@");
        class_addMethod(listCls, sel_registerName("mouseExited:"), (IMP)pmListMouseExited, "v@:@");
        class_addMethod(listCls, sel_registerName("scrollWheel:"), (IMP)pmListScroll, "v@:@");
        class_addMethod(listCls, sel_registerName("scrollPrompts:"), (IMP)pmScrollerChanged, "v@:@");
        class_addMethod(listCls, sel_registerName("updateTrackingAreas"), (IMP)clipListUpdateTracking, "v@:");
        class_addMethod(listCls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
        class_addMethod(listCls, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)pmAppearanceChanged, "v@:");
        objc_registerClassPair(listCls);
    }
    id listView =
        ONE(id, GET(listCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, PmPreviewStripH, pmWidth(), 76));
    ONE(void, listWrap, "addSubview:", id, listView);

    Class scrollerCls = CLS("OrbitPromptScroller");
    if (!scrollerCls) {
        scrollerCls = objc_allocateClassPair(CLS("NSScroller"), "OrbitPromptScroller", 0);
        SEL slot = sel_registerName("drawKnobSlotInRect:highlight:");
        class_addMethod(scrollerCls, slot, (IMP)clipDrawScrollTrack,
                        method_getTypeEncoding(class_getInstanceMethod(CLS("NSScroller"), slot)));
        class_addMethod(scrollerCls, sel_registerName("drawKnob"), (IMP)clipDrawScrollKnob, "v@:");
        objc_registerClassPair(scrollerCls);
    }
    id scroller = ONE(id, GET(scrollerCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(pmWidth() - 12, 4, 12, 120));
    ONE(void, scroller, "setScrollerStyle:", long, 0);
    ONE(void, scroller, "setControlSize:", long, 1);
    ONE(void, scroller, "setTarget:", id, listView);
    ONE(void, scroller, "setAction:", SEL, sel_registerName("scrollPrompts:"));
    ONE(void, scroller, "setEnabled:", BOOL, YES);
    ONE(void, listView, "addSubview:", id, scroller);

    Class prevCls = CLS("OrbitPromptPreviewStrip");
    if (!prevCls) {
        prevCls = objc_allocateClassPair(CLS("NSView"), "OrbitPromptPreviewStrip", 0);
        class_addMethod(prevCls, sel_registerName("drawRect:"), (IMP)pmPreviewStripDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        objc_registerClassPair(prevCls);
    }
    id prevStrip =
        ONE(id, GET(prevCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, pmWidth(), PmPreviewStripH));
    ONE(void, listWrap, "addSubview:", id, prevStrip);

    // --- Full Preview Wrap ---
    id fullWrap = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                      CGRectMake(0, PmFootH, pmWidth(), PmFullPreviewH));
    ONE(void, fullWrap, "setHidden:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, fullWrap);
    id pvBox = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                   CGRectMake(10, 8, pmWidth() - 20, PmFullPreviewH - 16));
    ONE(void, pvBox, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(pvBox, "layer"), "setCornerRadius:", double, 8.0);
    ONE(void, GET(pvBox, "layer"), "setBackgroundColor:", CGColorRef,
        MSG(CGColorRef, ONE(id, GET(CLS("NSColor"), "quaternaryLabelColor"), "colorWithAlphaComponent:", double, 0.16),
            "CGColor"));
    ONE(void, fullWrap, "addSubview:", id, pvBox);
    Class aliasClass = objc_allocateClassPair(CLS("NSView"), "OrbitSnippetAliases", 0);
    class_addMethod(aliasClass, sel_registerName("drawRect:"), (IMP)pmDrawAliases,
                    "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    objc_registerClassPair(aliasClass);
    id pvMeta = GET(aliasClass, "new");
    ONE(void, pvMeta, "setClipsToBounds:", BOOL, YES);
    ONE(void, pvBox, "addSubview:", id, pvMeta);
    MSG(void, pvMeta, "release");
    pm.previewScope = pmMakeFlatButton(CGRectZero, "", "pmBack:", 12, uiInkColor(.86));
    ONE(void, pm.previewScope, "setAction:", SEL, NULL);
    ONE(void, pvBox, "addSubview:", id, pm.previewScope);
    id pvScroll = NULL;
    id pvText =
        pmMakeTextViewInScroll(pvBox, CGRectMake(6, 6, pmWidth() - 32, PmFullPreviewH - 52), false, 12.5, &pvScroll);
    MSG(void, pvBox, "release");

    // --- Editor Wrap ---
    id edWrap = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                    CGRectMake(0, PmEditorFootH, pmWidth(), PmEditorBodyH));
    ONE(void, edWrap, "setHidden:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, edWrap);

    id edTitle = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect,
                     CGRectMake(16, PmEditorBodyH - 40, 290, 26));
    ONE(void, edTitle, "setPlaceholderString:", id, STR("Prompt title…"));
    ONE(void, edTitle, "setBordered:", BOOL, NO);
    ONE(void, edTitle, "setBezeled:", BOOL, NO);
    ONE(void, edTitle, "setDrawsBackground:", BOOL, NO);
    ONE(void, edTitle, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, edTitle, "setEditable:", BOOL, YES);
    ONE(void, edTitle, "setSelectable:", BOOL, YES);
    pmSingleLine(edTitle);
    ONE(void, edTitle, "setTextColor:", id, uiInkColor(0.94));
    ONE(void, edTitle, "setFont:", id,
        ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"),
                                                        14.0, 0.18));
    ONE(void, edTitle, "setFocusRingType:", long, 1);
    ONE(void, edTitle, "setDelegate:", id, pm.target);
    ONE(void, edWrap, "addSubview:", id, edTitle);

    id edFolder = pmMakeFlatButton(CGRectMake(314, PmEditorBodyH - 38, 130, 24), "No folder", "pmEditorFolder:", 12.0,
                                   uiInkColor(0.80));
    ONE(void, edFolder, "setAlignment:", long, 2);
    ONE(void, edFolder, "setToolTip:", id, STR("Choose or create folder"));
    ONE(void, edWrap, "addSubview:", id, edFolder);

    pmMakeTriggerEditor(edWrap);
    id edSep = pmMakeHairline();
    ONE(void, edSep, "setFrame:", CGRect, CGRectMake(16, PmEditorBodyH - 48, pmWidth() - 32, 1));
    ONE(void, edWrap, "addSubview:", id, edSep);

    id edScroll = NULL;
    id edText =
        pmMakeTextViewInScroll(edWrap, CGRectMake(10, 38, pmWidth() - 20, PmEditorBodyH - 94), true, 13.0, &edScroll);
    ONE(void, edText, "setDelegate:", id, pm.target);
    id edPlaceholder =
        panelLabel(edScroll, STR("Write your prompt…"), CGRectMake(8, 0, pmWidth() - 44, 18), uiInkColor(0.36), 13.0);
    pm.editorPlaceholder = edPlaceholder;

    id edVarBtn =
        pmMakeFlatButton(CGRectMake(14, 8, 132, 24), "+ Insert variable", "pmEditorVarBtn:", 12.0, uiInkColor(0.68));
    ONE(void, edVarBtn, "setAlignment:", long, 0);
    ONE(void, edWrap, "addSubview:", id, edVarBtn);

    id edStatus = panelLabel(edWrap, STR(""), CGRectMake(150, 11, 294, 16), uiInkColor(0.45), 10.5);
    ONE(void, edStatus, "setAlignment:", long, 2);

    // --- Folders Wrap ---
    id fWrap = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect,
                   CGRectMake(0, PmFootH, pmWidth(), PmFoldersBodyH));
    ONE(void, fWrap, "setHidden:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, fWrap);

    id fField = ONE(id, GET(CLS("NSTextField"), "alloc"), "initWithFrame:", CGRect,
                    CGRectMake(16, PmFoldersBodyH - 38, pmWidth() - 134, 24));
    ONE(void, fField, "setPlaceholderString:", id, STR("New folder name…"));
    ONE(void, fField, "setBezeled:", BOOL, NO);
    ONE(void, fField, "setBordered:", BOOL, NO);
    ONE(void, fField, "setDrawsBackground:", BOOL, NO);
    ONE(void, fField, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(fField, "layer"), "setCornerRadius:", double, 5.);
    ONE(void, GET(fField, "layer"), "setBorderWidth:", double, 1.);
    ONE(void, fField, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, 13.0));
    ONE(void, fField, "setTextColor:", id, uiInkColor(0.92));
    ONE(void, fField, "setFocusRingType:", long, 1);
    ONE(void, fWrap, "addSubview:", id, fField);

    id fAddBtn = pmMakeFlatButton(CGRectMake(pmWidth() - 114, PmFoldersBodyH - 38, 52, 24), "Add",
                                  "pmFoldersAdd:", 12.0, GET(CLS("NSColor"), "systemBlueColor"));
    ONE(void, fAddBtn, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(fAddBtn, "layer"), "setCornerRadius:", double, 5.);
    ONE(void, GET(fAddBtn, "layer"), "setBorderWidth:", double, 1.);
    ONE(void, fWrap, "addSubview:", id, fAddBtn);
    id fBackBtn = pmMakeFlatButton(CGRectMake(pmWidth() - 58, PmFoldersBodyH - 38, 44, 24), "Done",
                                   "pmFoldersBack:", 12.0, uiInkColor(0.62));
    ONE(void, fWrap, "addSubview:", id, fBackBtn);
    uiDivider(fWrap, CGRectMake(14, PmFoldersBodyH - 46, pmWidth() - 28, 1));

    id fScroll = ONE(id, GET(CLS("NSScrollView"), "alloc"), "initWithFrame:", CGRect,
                     CGRectMake(12, 6, pmWidth() - 24, PmFoldersBodyH - 56));
    ONE(void, fScroll, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, fScroll, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, fScroll, "setDrawsBackground:", BOOL, NO);
    ONE(void, fWrap, "addSubview:", id, fScroll);

    Class flCls = CLS("OrbitPromptFoldersView");
    if (!flCls) {
        flCls = objc_allocateClassPair(CLS("NSView"), "OrbitPromptFoldersView", 0);
        class_addMethod(flCls, sel_registerName("drawRect:"), (IMP)pmFoldersListDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(flCls, sel_registerName("mouseDown:"), (IMP)pmFoldersListMouseDown, "v@:@");
        class_addMethod(flCls, sel_registerName("acceptsFirstMouse:"), (IMP)clipAcceptsFirstMouse, "c@:@");
        objc_registerClassPair(flCls);
    }
    id fList =
        ONE(id, GET(flCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, pmWidth() - 24, PmFoldersBodyH - 56));
    ONE(void, fScroll, "setDocumentView:", id, fList);

    // --- Input Wrap (for {{input}}) ---
    id inWrap =
        ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, PmEditorFootH, pmWidth(), 184));
    ONE(void, inWrap, "setHidden:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, inWrap);
    pm.formScroll = GET(CLS("NSScrollView"), "new");
    ONE(void, pm.formScroll, "setDrawsBackground:", BOOL, NO);
    ONE(void, pm.formScroll, "setHasVerticalScroller:", BOOL, YES);
    ONE(void, pm.formScroll, "setAutohidesScrollers:", BOOL, YES);
    ONE(void, inWrap, "addSubview:", id, pm.formScroll);
    MSG(void, pm.formScroll, "release");
    pm.formDocument = GET(CLS("NSView"), "new");
    ONE(void, pm.formScroll, "setDocumentView:", id, pm.formDocument);
    MSG(void, pm.formDocument, "release");
    id inLabel = panelLabel(pm.formDocument, STR(""), CGRectZero, uiInkColor(.65), 11.5);
    id inScroll = NULL;
    id inText = pmNewInputField(0, &inScroll);
    pm.inputSep = pmMakeHairline();
    ONE(void, pm.inputSep, "setFrame:", CGRect, CGRectMake(16, 98, PmPromptWidth - 32, 1));
    ONE(void, inWrap, "addSubview:", id, pm.inputSep);
    MSG(void, pm.inputSep, "release");
    pm.resolvedText =
        pmMakeTextViewInScroll(inWrap, CGRectMake(8, 6, PmPromptWidth - 16, 86), false, 13, &pm.resolvedScroll);
    ONE(void, pm.resolvedText, "setAccessibilityLabel:", id, STR("Resolved prompt"));
    ONE(void, edText, "setAccessibilityLabel:", id, STR("Content"));
    ONE(void, pvText, "setAccessibilityLabel:", id, STR("Preview"));

    // Footer chrome
    id edCancel = pmMakeFlatButton(CGRectZero, "Esc Cancel", "pmEditorCancel:", 12.0, uiInkColor(0.58));
    id edDiscard =
        pmMakeFlatButton(CGRectZero, "Discard", "pmEditorDiscard:", 11.5, GET(CLS("NSColor"), "systemOrangeColor"));
    id edKeep = pmMakeFlatButton(CGRectZero, "Keep Draft", "pmEditorKeepDraft:", 11.5, uiInkColor(0.80));
    id edSave = pmMakePrimaryButton(CGRectZero, "Save Prompt ⌘S", "pmEditorSave:");
    id inCancel = pmMakeFlatButton(CGRectZero, "Esc Back", "pmInputCancel:", 12.0, uiInkColor(0.58));
    id inConfirm = pmMakePrimaryButton(CGRectZero, "Insert ↵", "pmInputConfirm:");
    ONE(void, fx, "addSubview:", id, edCancel);
    ONE(void, fx, "addSubview:", id, edDiscard);
    ONE(void, fx, "addSubview:", id, edKeep);
    ONE(void, fx, "addSubview:", id, edSave);
    ONE(void, fx, "addSubview:", id, inCancel);
    ONE(void, fx, "addSubview:", id, inConfirm);

    MSG(void, listView, "release");
    MSG(void, scroller, "release");
    MSG(void, prevStrip, "release");
    MSG(void, fullWrap, "release");
    MSG(void, edTitle, "release");
    MSG(void, edSep, "release");
    MSG(void, edWrap, "release");
    MSG(void, fField, "release");
    MSG(void, fScroll, "release");
    MSG(void, fList, "release");
    MSG(void, fWrap, "release");
    MSG(void, inWrap, "release");

    pm.panel = panel;
    pm.fxView = fx;
    pm.searchIcon = surface.searchIcon;
    pm.headerPipe = surface.headerPipe;
    pm.searchField = search;
    pm.headerTitle = hTitle;
    pm.plusBtn = plusBtn;
    pm.closeBtn = surface.closeBtn;
    pm.headerSep = surface.headerSep;
    pm.listWrap = listWrap;
    pm.listView = listView;
    pm.scroller = scroller;
    pm.previewStrip = prevStrip;
    pm.fullPreviewWrap = fullWrap;
    pm.fullPreviewScroll = pvScroll;
    pm.fullPreviewText = pvText;
    pm.fullPreviewMeta = pvMeta;
    pm.editorWrap = edWrap;
    pm.editorTitle = edTitle;
    pm.editorFolderBtn = edFolder;
    pm.editorSep = edSep;
    pm.editorScroll = edScroll;
    pm.editorText = edText;
    pm.editorVarBtn = edVarBtn;
    pm.editorStatus = edStatus;
    pm.editorCancelBtn = edCancel;
    pm.editorSaveBtn = edSave;
    pm.editorDiscardBtn = edDiscard;
    pm.editorKeepDraftBtn = edKeep;
    pm.foldersWrap = fWrap;
    pm.foldersField = fField;
    pm.foldersAddBtn = fAddBtn;
    pm.foldersBackBtn = fBackBtn;
    pm.foldersScroll = fScroll;
    pm.foldersList = fList;
    pm.inputWrap = inWrap;
    pm.inputLabel = inLabel;
    pm.inputScroll = inScroll;
    pm.inputText = inText;
    pm.inputCancelBtn = inCancel;
    pm.inputConfirmBtn = inConfirm;
    pm.footSep = surface.footSep;
    pm.hintLabel = surface.hintLabel;
}

static void pmClosePanel(bool restoreApp) {
    MSG(void, pm.variablePopover, "close");
    pmCloseAppPicker();
    if (!pm.visible)
        return;
    pm.testing = false;
    triggerFree(&pm.testIndex);
    expansionClear(&expansion.form);
    pmClearCapturedContext();
    pmClearAnswers();
    pm.filterId[0] = 0;
    pm.visible = false;
    pm.openGen++;
    pm.confirmingLeave = false;
    pm.deletingIndex = -1;
    pm.deletingFolderIndex = -1;
    if (pm.keyMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pm.keyMonitor);
        pm.keyMonitor = NULL;
    }
    if (pm.outsideMonitor) {
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pm.outsideMonitor);
        pm.outsideMonitor = NULL;
    }
    if (pm.resignObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, pm.resignObserver);
        pm.resignObserver = NULL;
    }
    if (pm.resignKeyObserver) {
        ONE(void, GET(CLS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, pm.resignKeyObserver);
        pm.resignKeyObserver = NULL;
    }
    if (pm.panel)
        ONE(void, pm.panel, "orderOut:", id, NULL);
    if (pm.suspendedKeys) {
        pm.suspendedKeys = false;
        if (!quitting && !captureRunning()) {
            char restore[sizeof boundMode];
            strlcpy(restore, boundMode[0] ? boundMode : "main", sizeof restore);
            mode(restore);
        }
    }
    id prev = pm.prevApp;
    pm.prevApp = NULL;
    if (prev) {
        if (restoreApp)
            ONE(BOOL, prev, "activateWithOptions:", unsigned long, 0);
        MSG(void, prev, "release");
    }
    trimMemory();
}

static void pmOpenInternal(bool keepContext) {
    pmInitIndices();
    if (quitting || sessionLocked || captureRunning())
        return;
    taskClose();
    switcherClosePanel(false);
    clipClosePanel(false);
    closeRules();
    pmEnsureLoaded();
    if (expansion.form.field || expansion.form.expected)
        pm.snippets = true;
    pmEnsurePanel();

    if (!keepContext) {
        if (pm.prevApp) {
            MSG(void, pm.prevApp, "release");
            pm.prevApp = NULL;
        }
        id prev = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
        if (prev && MSG(pid_t, prev, "processIdentifier") != getpid())
            pm.prevApp = MSG(id, prev, "retain");
        pmCaptureContext(pm.prevApp);
    }

    if (!pm.suspendedKeys) {
        clearKeysFrom(0);
        pm.suspendedKeys = true;
    }

    double h = PmHeaderH + pmBodyHeight() + pmFooterHeight();
    CGRect vis = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    double x = round(CGRectGetMidX(vis) - pmWidth() * 0.5);
    double y = round(CGRectGetMidY(vis) - h * 0.5 + vis.size.height * 0.06);
    if (y + h > CGRectGetMaxY(vis) - 8)
        y = CGRectGetMaxY(vis) - h - 8;
    if (y < CGRectGetMinY(vis) + 8)
        y = CGRectGetMinY(vis) + 8;
    CGRect f = CGRectMake(x, y, pmWidth(), h);
    pm.anchorTopY = CGRectGetMaxY(f);
    if (!CGRectEqualToRect(rect(pm.panel, "frame"), f))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(pm.panel, sel_registerName("setFrame:display:"), f, pm.visible);
    if (!pm.styled || pm.styledSnippets != pm.snippets) {
        pm.styled = true;
        pm.styledSnippets = pm.snippets;
        ONE(void, pm.searchField, "setPlaceholderString:", id,
            STR(pm.snippets ? "Search snippets…" : "Search prompts…"));
        styleOrbitSearch((OrbitPanel){.searchField = pm.searchField, .hintLabel = pm.hintLabel});
        ONE(void, pm.plusBtn, "setToolTip:", id, STR(pm.snippets ? "New (⌘N) / Menu" : "New Prompt (⌘N)"));
        pmRefreshLayerColors();
    }
    pmLayoutPanel();
    pm.visible = true;
    uint64_t gen = ++pm.openGen;
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, pm.panel, "makeKeyAndOrderFront:", id, NULL);

    if (pm.keyMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pm.keyMonitor);
    pm.keyMonitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1ULL << 10, ^id(id ev) {
          return pmMonitorKey(ev, gen, GET(app, "keyWindow"));
        });

    if (pm.outsideMonitor)
        ONE(void, CLS("NSEvent"), "removeMonitor:", id, pm.outsideMonitor);
    pm.outsideMonitor = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (pm.visible && pm.openGen == gen)
              pmClosePanel(false);
        });

    void (^dismiss)(id) = ^(id note) {
      if (GET(note, "object") == pm.panel &&
          (MSG(BOOL, pm.variablePopover, "isShown") || MSG(BOOL, pm.appPopover, "isShown")))
          return;
      if (pm.visible && pm.openGen == gen)
          pmClosePanel(false);
    };
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    SEL observe = sel_registerName("addObserverForName:object:queue:usingBlock:");
    id queue = GET(CLS("NSOperationQueue"), "mainQueue");
    if (pm.resignObserver)
        ONE(void, center, "removeObserver:", id, pm.resignObserver);
    if (pm.resignKeyObserver)
        ONE(void, center, "removeObserver:", id, pm.resignKeyObserver);
    pm.resignObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSApplicationDidResignActiveNotification, app, queue, dismiss);
    pm.resignKeyObserver = ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
        center, observe, NSWindowDidResignKeyNotification, pm.panel, queue, dismiss);
}

static void pmToggleLibrary(bool snippets) {
    if (pm.visible) {
        pmClosePanel(true);
        return;
    }
    pm.filterId[0] = 0;
    pm.snippets = snippets;
    pmEnsureLoaded();
    pm.query[0] = '\0';
    pm.selected = 0;
    pm.scrollOffset = 0;
    pm.scrollRemainder = 0;
    pm.hoverRow = -1;
    pmEnsurePanel();

    pm.suppressSearchEvent = true;
    ONE(void, pm.searchField, "setStringValue:", id, STR(""));
    pm.suppressSearchEvent = false;
    pm.page = PmPageLibrary;
    pmRebuildFilter(NULL);
    pmOpenInternal(false);
    ONE(BOOL, pm.panel, "makeFirstResponder:", id, pm.searchField);
}

static void togglePrompts(void) { pmToggleLibrary(false); }
static void snippetAction(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    pmToggleLibrary(true);
}

static void snippetOpen(const char *content) {
    pm.snippets = true;
    pmEnsureLoaded();
    pmEnsurePanel();

    pmOpenInternal(false);
    pmOpenEditorForNew("", content, "", false);
}

static void promptOpenNewWithContent(const char *initialTitle, const char *initialContent) {
    pm.snippets = false;
    pmEnsureLoaded();
    pmEnsurePanel();

    pmOpenInternal(false);
    pmOpenEditorForNew(initialTitle ? initialTitle : "", initialContent ? initialContent : "", "", false);
}

static void promptsAction(id self, SEL action, id sender) {
    (void)self;
    (void)action;
    (void)sender;
    togglePrompts();
}
