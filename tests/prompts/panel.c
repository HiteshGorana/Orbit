// Foreground AppKit tests & screenshot capture for Orbit Prompt Manager (no global hotkeys).
#include "orbit.h"
#include <assert.h>
#include <sys/stat.h>

static OSStatus stubRegister(UInt32 code, UInt32 mods, EventHotKeyID key, EventTargetRef target, OptionBits flags,
                             EventHotKeyRef *ref) {
    (void)mods;
    (void)key;
    (void)target;
    (void)flags;
    *ref = (EventHotKeyRef)(uintptr_t)(code + 1);
    return noErr;
}
#define RegisterEventHotKey stubRegister
#define UnregisterEventHotKey(ref) ((void)(ref))
#define main managerMain
#include "main.c"
#undef main
#include "tiling/windows.c"

static id testPBRef;
static char lastInserted[4096];
static int insertCount;
static id getTestPB(void) { return testPBRef; }
static void stubInsert(const char *utf8) {
    strlcpy(lastInserted, utf8 ? utf8 : "", sizeof lastInserted);
    insertCount++;
}

static void pump(double sec) {
    uint64_t end = clock_gettime_nsec_np(CLOCK_MONOTONIC) + (uint64_t)(sec * NSEC_PER_SEC);
    uint64_t now;
    while ((now = clock_gettime_nsec_np(CLOCK_MONOTONIC)) < end)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (end - now) / 1e9, false);
}

static void setTestPBString(const char *s) {
    MSG(long, testPBRef, "clearContents");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setString:forType:"), STR(s),
                                              STR("public.utf8-plain-text"));
}

static void seedSampleLibrary(void) {
    promptsStoreFree(&pm.store);
    promptsStoreInit(&pm.store);
    int fw = promptsCreateFolder(&pm.store, "Writing");
    int fc = promptsCreateFolder(&pm.store, "Coding");
    int fk = promptsCreateFolder(&pm.store, "Work");
    int p0 = promptsCreateItem(&pm.store, "Fix my English", pm.store.folders[fw].id,
                               "Correct the grammar and keep my tone.\n{{selection}}", "pencil", true, 100);
    int p1 = promptsCreateItem(&pm.store, "Review code", pm.store.folders[fc].id,
                               "Review this code for bugs and edge cases:\n{{clipboard}}",
                               "chevron.left.forwardslash.chevron.right", false, 110);
    promptsCreateItem(&pm.store, "Explain this error", pm.store.folders[fc].id,
                      "Explain why this error happened and how to fix it:\n{{selection}}", "exclamationmark.triangle",
                      false, 120);
    promptsCreateItem(&pm.store, "Write a commit message", pm.store.folders[fc].id,
                      "Write a concise commit message for {{input}} in {{app}}.", "arrow.triangle.branch", false, 130);
    promptsCreateItem(&pm.store, "Summarize notes", pm.store.folders[fk].id,
                      "Summarize these notes from {{date}} at {{time}}:\n{{selection}}", "doc.text", false, 140);
    promptsMarkUsed(&pm.store, p1, 200);
    (void)p0;
}

static void capturePanel(const char *dir, const char *name) {
    if (!dir)
        return;
    pump(0.08);
    id view = pm.fxView;
    CGRect bounds = rect(view, "bounds");
    MSG(void, view, "display");
    id rep = ONE(id, view, "bitmapImageRepForCachingDisplayInRect:", CGRect, bounds);
    assert(rep);
    ((void (*)(id, SEL, CGRect, id))objc_msgSend)(view, sel_registerName("cacheDisplayInRect:toBitmapImageRep:"),
                                                  bounds, rep);
    id data =
        ((id (*)(id, SEL, unsigned long, id))objc_msgSend)(rep, sel_registerName("representationUsingType:properties:"),
                                                           4 /* PNG */, MSG(id, CLS("NSDictionary"), "dictionary"));
    assert(data);
    char out[512];
    snprintf(out, sizeof out, "%s/%s", dir, name);
    BOOL ok =
        ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(data, sel_registerName("writeToFile:atomically:"), STR(out), YES);
    assert(ok);
}

static void setAppearanceDark(bool dark) {
    id name = STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua");
    id ap = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, name);
    ONE(void, pm.panel, "setAppearance:", id, ap);
    ONE(void, pm.fxView, "setAppearance:", id, ap);
    pmRefreshLayerColors();
}

#include "probe.h"

int main(int argc, char **argv) {
    const char *captureDir = NULL;
    if (argc >= 3 && !strcmp(argv[1], "--capture")) {
        captureDir = argv[2];
        mkdir(captureDir, 0755);
    }

    // Isolate all files in a temp HOME
    char tmpHome[128] = "/tmp/orbit-prompts-ui-XXXXXX";
    assert(mkdtemp(tmpHome) != NULL);
    setenv("HOME", tmpHome, 1);
    char support[256];
    snprintf(support, sizeof support, "%s/Library", tmpHome);
    assert(!mkdir(support, 0700));
    strlcat(support, "/Application Support", sizeof support);
    assert(!mkdir(support, 0700));

    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    assert(load(NULL, &cfg));

    testPBRef = MSG(id, CLS("NSPasteboard"), "pasteboardWithUniqueName");
    clip.pasteboardFn = getTestPB;
    pm.pasteboardFn = getTestPB;
    pm.insertTextFn = stubInsert;
    setTestPBString("const x = 1;");

    if (argc == 2 && !strcmp(argv[1], "--idle"))
        return probeStore();
    if (argc == 3 && !strcmp(argv[1], "--probe"))
        return probeExpansion(atoi(argv[2]));

    // 1. Empty library state
    pm.loaded = true;
    promptsStoreInit(&pm.store);
    togglePrompts();
    assert(pm.visible && pm.page == PmPageLibrary && pm.matchCount == 0);
    setAppearanceDark(true);
    capturePanel(captureDir, "01_empty.png");

    // 2. Populated library + two-line preview with variable pill
    seedSampleLibrary();
    pm.capturedSelection = strdup("He go to school yesterday.");
    pm.capturedClipboard = strdup("const x = 1;");
    strlcpy(pm.capturedApp, "VS Code", sizeof pm.capturedApp);
    pmRebuildFilter(NULL);
    pmLayoutPanel();
    assert(pm.matchCount == 5);
    capturePanel(captureDir, "02_library.png");

    assert(rect(pm.panel, "frame").size.width == 640);
    pmFilterFolder(pm.store.folders[1].id);
    assert(pm.matchCount == 3 && !MSG(BOOL, pm.filterBtn, "isHidden"));
    ONE(void, pm.searchField, "setStringValue:", id, STR("review"));
    id note = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSNotification"), sel_registerName("notificationWithName:object:"), STR("change"), pm.searchField);
    pmControlTextDidChange(NULL, NULL, note);
    assert(pm.matchCount == 1 && pmSelectedStoreIndex() == 1);
    assert(pmHandleKey(kVK_Tab, 0, false));
    assert(pm.page == PmPagePreview && rect(pm.panel, "frame").size.width == 640);
    assert(pmHandleKey(kVK_Escape, 0, false));
    assert(pmSelectedStoreIndex() == 1 && !strcmp(pm.query, "review") && pm.filterId[0]);
    assert(GET(pm.searchField, "currentEditor"));
    assert(pmHandleKey(kVK_Escape, 0, false) && pm.matchCount == 3);
    assert(pmHandleKey(kVK_Delete, 0, false) && pm.matchCount == 5 && !pm.filterId[0]);

    // 3. Hover state showing ••• contextual button
    pm.hoverRow = 0;
    ONE(void, pm.listView, "setNeedsDisplay:", BOOL, YES);
    capturePanel(captureDir, "03_hover_dots.png");
    pm.hoverRow = -1;

    // 4. Instant fuzzy search
    strlcpy(pm.query, "code", sizeof pm.query);
    pmRebuildFilter(NULL);
    pmLayoutPanel();
    assert(pm.matchCount >= 2);
    ONE(void, pm.searchField, "setStringValue:", id, STR("code"));
    capturePanel(captureDir, "04_search.png");

    // 5. No results -> offer to create prompt using query
    strlcpy(pm.query, "Weekly standup", sizeof pm.query);
    pmRebuildFilter(NULL);
    pmLayoutPanel();
    assert(pm.matchCount == 0);
    ONE(void, pm.searchField, "setStringValue:", id, STR("Weekly standup"));
    capturePanel(captureDir, "05_nomatch.png");

    // Return creates new prompt pre-filled with query
    assert(pmHandleKey(kVK_Return, 0, false));
    assert(pm.page == PmPageEditor);
    assert(!strcmp(MSG(const char *, GET(pm.editorTitle, "stringValue"), "UTF8String"), "Weekly standup"));
    pmClearEditorDraft();
    pmShowPage(PmPageLibrary);

    // Clear search and test Tab full preview
    assert(pmHandleKey(kVK_Escape, 0, false));
    assert(pm.query[0] == '\0' && pm.matchCount == 5);
    assert(pmHandleKey(kVK_Tab, 0, false));
    assert(pm.page == PmPagePreview);
    capturePanel(captureDir, "06_preview.png");
    assert(pmHandleKey(kVK_Escape, 0, false));
    assert(pm.page == PmPageLibrary);

    // 6. Test variable resolution on Insert (preserves clipboard)
    pm.selected = 0;
    assert(pmHandleKey(kVK_Return, 0, false));
    assert(!pm.visible && insertCount == 1);
    assert(strstr(lastInserted, "He go to school yesterday.") != NULL);
    assert(!strcmp(
        MSG(const char *, ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text")), "UTF8String"),
        "const x = 1;"));

    // 7. Test Cmd+C copies resolved prompt
    togglePrompts();
    free(pm.capturedClipboard);
    pm.capturedClipboard = strdup("const x = 1;");
    pm.selected = 1;
    assert(pmHandleKey(kVK_ANSI_C, 1UL << 20, false));
    assert(!pm.visible);
    assert(
        strstr(MSG(const char *, ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text")), "UTF8String"),
               "const x = 1;") != NULL);

    // Reopen and test New Prompt Editor with inline variable pill
    togglePrompts();
    assert(pmHandleKey(kVK_ANSI_N, 1UL << 20, false));
    assert(pm.page == PmPageEditor);
    ONE(void, pm.editorTitle, "setStringValue:", id, STR("Fix my English"));
    strlcpy(pm.editorFolderId, pm.store.folders[0].id, sizeof pm.editorFolderId);
    pmRefreshFolderButton();
    pmLoadEditorFields("Fix my English", pm.store.folders[0].id,
                       "Correct the grammar and keep my tone.\n{{selection}}");
    pmSetEditorDraftState();
    assert(pm.editorDirty && pm.draft.active);
    // Verify lossless serialization back to {{selection}}
    char *ser = pmSerializeEditorText();
    assert(ser && !strcmp(ser, "Correct the grammar and keep my tone.\n{{selection}}"));
    free(ser);
    capturePanel(captureDir, "07_editor_new.png");

    // Test light appearance for Library and Editor
    setAppearanceDark(false);
    capturePanel(captureDir, "07_editor_light.png");
    setAppearanceDark(true);

    // Unsaved draft inline confirmation on Escape
    assert(pmHandleKey(kVK_Escape, 0, false));
    assert(pm.page == PmPageEditor && pm.confirmingLeave);
    capturePanel(captureDir, "08_editor_draft.png");

    // Keep Draft & reopen -> restored!
    pmAction(NULL, sel_registerName("pmEditorKeepDraft:"), NULL);
    assert(pm.page == PmPageLibrary);
    assert(pmHandleKey(kVK_ANSI_N, 1UL << 20, false));
    assert(pm.editorHasRestoredDraft);
    assert(!strcmp(MSG(const char *, GET(pm.editorTitle, "stringValue"), "UTF8String"), "Fix my English"));

    // Cmd+S saves prompt
    assert(pmHandleKey(kVK_ANSI_S, 1UL << 20, false));
    assert(pm.page == PmPageLibrary && pm.store.count == 6 && !pm.draft.active);

    // Cmd+D duplicates, Cmd+P pins, Cmd+Delete two-step confirm deletes
    int beforeCount = pm.store.count;
    assert(pmHandleKey(kVK_ANSI_D, 1UL << 20, false));
    assert(pm.store.count == beforeCount + 1);
    assert(pmHandleKey(kVK_ANSI_P, 1UL << 20, false));
    assert(pm.store.items[pmSelectedStoreIndex()].pinned);
    assert(pmHandleKey(kVK_Delete, 1UL << 20, false));
    assert(pm.deletingIndex >= 0 && pm.store.count == beforeCount + 1);
    assert(pmHandleKey(kVK_Return, 0, false));
    assert(pm.store.count == beforeCount && pm.deletingIndex == -1);

    // 9. Folders page (Cmd+Shift+N)
    assert(pmHandleKey(kVK_ANSI_N, (1UL << 20) | (1UL << 17), false));
    assert(pm.page == PmPageFolders);
    capturePanel(captureDir, "09_folders.png");
    ONE(void, pm.foldersField, "setStringValue:", id, STR("Research"));
    assert(pmHandleKey(kVK_Return, 0, false));
    assert(pm.store.folderCount == 4);
    assert(pmHandleKey(kVK_Escape, 0, false));
    assert(pm.page == PmPageLibrary);

    // 10. {{input}} prompt flow
    int inputIdx = promptsFindItem(&pm.store, pm.store.items[3].id); // "Write a commit message"
    assert(inputIdx >= 0 && promptsNeedsInput(pm.store.items[inputIdx].content));
    pmCommitPrompt(inputIdx, false, false);
    assert(pm.page == PmPageInput);
    capturePanel(captureDir, "10_input.png");
    id storage = GET(pm.inputText, "textStorage");
    ((void (*)(id, SEL, id))objc_msgSend)(
        storage, sel_registerName("setAttributedString:"),
        pmBuildAttributedWithTokens("prompt manager feature", 13.0, uiInkColor(0.92)));
    assert(pmHandleKey(kVK_Return, 0, false));
    assert(strstr(lastInserted, "prompt manager feature") != NULL);

    // 11. Light appearance library snapshot
    assert(!pm.visible);
    togglePrompts();
    assert(pm.visible && pm.page == PmPageLibrary);
    setAppearanceDark(false);
    capturePanel(captureDir, "02_library_light.png");
    setAppearanceDark(true);

    // 11b. 3-line prompt preview must clamp cleanly to 2 lines with ellipsis (no slicing)
    int mlIdx =
        promptsCreateItem(&pm.store, "Multi-line check", "",
                          "First line of prompt\nSecond line of prompt\nThird line should not clip", NULL, false, 300);
    assert(mlIdx >= 0);
    pmRebuildFilter(pm.store.items[mlIdx].id);
    pmLayoutPanel();
    capturePanel(captureDir, "11_multiline_preview.png");

    // 11c. Unfiled single-line prompt with inline variable pill centered cleanly
    int slIdx = promptsCreateItem(&pm.store, "var", "", "hello how are you {{time}}", NULL, false, 310);
    assert(slIdx >= 0);
    promptsMarkUsed(&pm.store, slIdx, 311);
    pmRebuildFilter(pm.store.items[slIdx].id);
    pmLayoutPanel();
    capturePanel(captureDir, "12_single_line_var_preview.png");
    pmClosePanel(false);

    // 12. Clipboard Manager Cmd+S -> opens Prompt Editor pre-filled with text
    ClipItem ci = {0};
    ci.kind = ClipKindText;
    ci.text = strdup("Explain quantum computing simply.");
    ci.textLen = strlen(ci.text);
    clip.items[0] = ci;
    clip.count = 1;
    clip.filtered[0] = 0;
    clip.filteredCount = 1;
    clip.selected = 0;
    clip.visible = true;
    assert(clipHandleKey(kVK_ANSI_S, 1UL << 20, false));
    assert(!clip.visible && pm.visible && pm.page == PmPageEditor);
    char *fromClip = pmSerializeEditorText();
    assert(fromClip && !strcmp(fromClip, "Explain quantum computing simply."));
    free(fromClip);
    pmClearEditorDraft();
    pmClosePanel(false);
    clip.visible = true;
    assert(clipHandleKey(kVK_ANSI_S, (1UL << 20) | (1UL << 17), false));
    assert(pm.snippets && pm.visible && !pm.advanced);
    assert(rect(pm.panel, "frame").size.width == 640 && !MSG(BOOL, pm.chipWrap, "isHidden"));
    pmLoadEditorFields("Email signature", "", "Best regards,\nParth {{cursor}}");
    ONE(void, pm.ruleFields[0], "setStringValue:", id, STR(":sig, :bye"));
    pmSyncChipsFromField();
    pmSetEditorDraftState();
    setAppearanceDark(true);
    capturePanel(captureDir, "13_snippet.png");
    capturePanel(captureDir, "te_editor_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "te_editor_light.png");
    pmAction(NULL, sel_registerName("pmAdvanced:"), NULL);
    assert(pm.advanced && !MSG(BOOL, pm.options[0], "isHidden"));
    ONE(void, pm.options[1], "setState:", long, 1);
    setAppearanceDark(true);
    capturePanel(captureDir, "te_advanced_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "14_advanced.png");
    capturePanel(captureDir, "te_advanced_light.png");
    pmSaveEditor();
    assert(pm.page == PmPageLibrary);
    int saved = pmSelectedStoreIndex();
    assert(saved >= 0 && pm.store.items[saved].isSnippet && pm.store.items[saved].trigger.flags == TriggerWord);
    // Add realistic snippet-only entries to verify separation from Prompt Manager entries.
    int fWork = promptsCreateFolder(&pm.store, "Work");
    int fPersonal = promptsCreateFolder(&pm.store, "Personal");
    int fUtil = promptsCreateFolder(&pm.store, "Utilities");
    assert(fWork >= 0 && fPersonal >= 0 && fUtil >= 0);
    const char *wId = pm.store.folders[fWork].id;
    const char *pId = pm.store.folders[fPersonal].id;
    const char *uId = pm.store.folders[fUtil].id;
    int sEmail = promptsCreateItem(&pm.store, "Work Email", wId, "hello@example.com", NULL, false, 2);
    int sMeet = promptsCreateItem(&pm.store, "Meeting Link", wId, "https://cal.example.com/meet", NULL, false, 3);
    int sAddr = promptsCreateItem(&pm.store, "Home Address", pId, "221B Baker Street", NULL, false, 4);
    int sDate = promptsCreateItem(&pm.store, "Today's Date", uId, "{{date}}", NULL, false, 5);
    int sPlain = promptsCreateItem(&pm.store, "Quick Signoff", pId, "Talk soon!", NULL, false, 6);
    assert(sEmail >= 0 && sMeet >= 0 && sAddr >= 0 && sDate >= 0 && sPlain >= 0);
    pm.store.items[sEmail].isSnippet = true;
    strlcpy(pm.store.items[sEmail].trigger.keys, ":email", sizeof pm.store.items[sEmail].trigger.keys);
    pm.store.items[sMeet].isSnippet = true;
    strlcpy(pm.store.items[sMeet].trigger.keys, ":meet, :call", sizeof pm.store.items[sMeet].trigger.keys);
    pm.store.items[sAddr].isSnippet = true;
    strlcpy(pm.store.items[sAddr].trigger.keys, ":addr", sizeof pm.store.items[sAddr].trigger.keys);
    pm.store.items[sDate].isSnippet = true;
    strlcpy(pm.store.items[sDate].trigger.keys, ":date", sizeof pm.store.items[sDate].trigger.keys);
    pm.store.items[sPlain].isSnippet = true;
    strlcpy(pm.store.items[saved].folderId, wId, sizeof pm.store.items[saved].folderId);
    // Verify Text Expander library contains ONLY snippets (no Prompt Manager entries).
    pmRebuildFilter(pm.store.items[saved].id);
    assert(pm.matchCount == 6);
    for (int i = 0; i < pm.matchCount; i++)
        assert(pm.store.items[pm.matches[i].index].isSnippet);
    pmLayoutPanel();
    setAppearanceDark(true);
    capturePanel(captureDir, "te_library_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "15_badge.png");
    capturePanel(captureDir, "te_library_light.png");
    // Verify trigger search + folder filter chip and dynamic height with no excess gap.
    pmFilterFolder(wId);
    assert(pm.matchCount == 3);
    // Folder filter must still include disabled snippets.
    pm.store.items[sEmail].trigger.flags |= TriggerOff;
    pmRebuildFilter(NULL);
    assert(pm.matchCount == 3);
    pm.store.items[sEmail].trigger.flags &= ~TriggerOff;
    strlcpy(pm.query, ":meet", sizeof pm.query);
    pmRebuildFilter(NULL);
    assert(pm.matchCount == 1 && pmSelectedStoreIndex() == sMeet);
    assert(rect(pm.listView, "frame").size.height == pmRowHeight() + 8.0);
    setAppearanceDark(true);
    capturePanel(captureDir, "te_filtered_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "te_filtered_light.png");
    pm.filterId[0] = 0;
    pm.query[0] = 0;
    pmRebuildFilter(pm.store.items[saved].id);
    // Verify disabled snippet preserves trigger badge text and shows subtle Off indicator.
    pmOpenEditorForIndex(saved, false);
    assert(!pm.editorDirty && !pm.advanced);
    pmAction(NULL, sel_registerName("pmAdvanced:"), NULL);
    ONE(void, pm.options[3], "setState:", long, 1);
    pmSaveEditor();
    assert(pm.store.items[saved].trigger.flags == (TriggerWord | TriggerOff));
    setAppearanceDark(true);
    capturePanel(captureDir, "te_disabled_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "18_disabled.png");
    capturePanel(captureDir, "te_disabled_light.png");
    pmOpenEditorForIndex(saved, false);
    ONE(void, pm.options[3], "setState:", long, 0);
    pmSaveEditor();
    assert(pm.store.items[saved].trigger.flags == TriggerWord);
    // Verify single inline conflict warning (no duplicate footer hint).
    pmOpenEditorForNew("Conflict", "body", "", false);
    ONE(void, pm.ruleFields[0], "setStringValue:", id, STR(":SIG"));
    pmSyncChipsFromField();
    pmSaveEditor();
    assert(pm.page == PmPageEditor);
    assert(!MSG(BOOL, pm.conflictLabel, "isHidden"));
    assert(!MSG(unsigned long, GET(pm.editorStatus, "stringValue"), "length"));
    setAppearanceDark(true);
    capturePanel(captureDir, "te_conflict_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "16_conflict.png");
    capturePanel(captureDir, "te_conflict_light.png");
    pmSetEditorDraftState();
    assert(pm.ruleConflict && pm.draft.active && !MSG(BOOL, pm.editorSaveBtn, "isEnabled"));
    pmAction(NULL, sel_registerName("pmEditorKeepDraft:"), NULL);
    pmOpenEditorForNew("", "", "", true);
    assert(pm.editorHasRestoredDraft && pm.ruleConflict && !strcmp(pm.chips[0], ":SIG"));
    pmAction(NULL, sel_registerName("pmEditorDiscard:"), NULL);

    // Alias resolution is scoped before feeding events. Both aliases stay in the same shared store.
    strlcpy(pm.store.items[saved].trigger.apps, "com.apple.mail", 128);
    const char *work = pm.store.folders[0].id;
    pmOpenEditorForNew("Scoped reply", "Hi {{input:Name|Maya}} 😀{{cursor}}!", work, false);
    pmToggleAppSelection(1, "com.apple.Safari");
    pmBeginChipEdit(0);
    ONE(void, pm.chipEditField, "setStringValue:", id, STR(":sig, :é, :remove"));
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.chipCount == 3);
    pmAction(NULL, sel_registerName("pmRemoveChip:"), pm.chipRemove[2]);
    assert(pm.chipCount == 2 && !pm.ruleConflict);
    pmToggleAppSelection(1, "com.apple.mail");
    assert(pm.ruleConflict);
    pmToggleAppSelection(2, "com.apple.mail");
    assert(!pm.ruleConflict);
    pmHandleKey(kVK_ANSI_S, 1UL << 20, false);
    int scoped = pmSelectedStoreIndex();
    assert(scoped >= 0 && scoped != saved && pm.page == PmPageLibrary);
    assert(!expansionCompile(NULL, false));
    const char *bundles[] = {"com.apple.mail", "com.apple.Safari", "other"};
    for (int i = 0; i < 3; i++) {
        assert(expansionCompile(bundles[i], true));
        TriggerBuffer b = {0};
        const TriggerEntry *hit = NULL;
        for (const char *key = ":SIG"; *key; key++)
            hit = triggerFeed(&expansion.index, &b, (char[]){*key, 0});
        assert(i == 2 ? !hit : hit && hit->item == (i ? scoped : saved));
    }
    triggerFree(&expansion.index);

    pmFilterFolder(work);
    strlcpy(pm.query, ":é", sizeof pm.query);
    pmRebuildFilter(NULL);
    assert(pm.matchCount == 1 && pmSelectedStoreIndex() == scoped);
    int offset = pm.scrollOffset;
    pmHandleKey(kVK_Tab, 0, false);
    assert(pm.page == PmPagePreview &&
           !strcmp(MSG(const char *, GET(pm.fullPreviewText, "string"), "UTF8String"), "Hi Maya 😀!"));
    assert(!strcmp(MSG(const char *, GET(pm.previewScope, "title"), "UTF8String"), "2 allowed · 1 excluded"));
    assert(MSG(unsigned long, GET(pm.previewScope, "toolTip"), "length") > 20);
    setAppearanceDark(true);
    capturePanel(captureDir, "te_preview_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "te_preview_light.png");
    pmHandleKey(kVK_Escape, 0, false);
    assert(pm.scrollOffset == offset && pmSelectedStoreIndex() == scoped && !strcmp(pm.filterId, work) &&
           !strcmp(pm.query, ":é"));
    int previousInserts = insertCount;
    pmAction(NULL, sel_registerName("pmTest:"), NULL);
    assert(pm.testing);
    ONE(void, pm.fullPreviewText, "setString:", id, STR("É :é"));
    ONE(void, pm.fullPreviewText, "setSelectedRange:", PmRange, ((PmRange){4, 0}));
    MSG(void, pm.fullPreviewText, "didChangeText");
    assert(pm.page == PmPageInput && pm.testing);
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.page == PmPagePreview && pm.visible && insertCount == previousInserts);
    assert(!strcmp(MSG(const char *, GET(pm.fullPreviewText, "string"), "UTF8String"), "É Hi Maya 😀!"));
    assert(MSG(PmRange, pm.fullPreviewText, "selectedRange").location == 12);
    setAppearanceDark(true);
    capturePanel(captureDir, "te_test_dark.png");
    setAppearanceDark(false);
    capturePanel(captureDir, "te_test_light.png");
    pmHandleKey(kVK_Escape, 0, false);
    assert(!pm.testing && !pm.testIndex.entries);
    id action = GET(CLS("NSMenuItem"), "new");
    ONE(void, action, "setTag:", long, scoped);
    pmAction(NULL, sel_registerName("pmToggleEnabled:"), action);
    pmAction(NULL, sel_registerName("pmTest:"), NULL);
    assert(!pm.testing && (pm.store.items[scoped].trigger.flags & TriggerOff));
    MSG(void, action, "release");
    assert(promptsDeleteItem(&pm.store, scoped));
    pmClearEditorDraft();
    pmClosePanel(false);
    int form = promptsCreateItem(&pm.store, "Named", "", "Hi {{input:name}}, {{input:topic}} for {{input:name}}", NULL,
                                 false, 1);
    assert(form >= 0);
    // Verify Prompt Manager never shows Text Expander snippets and vice versa.
    pmToggleLibrary(false);
    for (int i = 0; i < pm.matchCount; i++)
        assert(!pm.store.items[pm.matches[i].index].isSnippet);
    pmClosePanel(false);
    pmToggleLibrary(true);
    for (int i = 0; i < pm.matchCount; i++)
        assert(pm.store.items[pm.matches[i].index].isSnippet);
    strlcpy(pm.query, "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
            sizeof pm.query);
    ONE(void, pm.searchField, "setStringValue:", id, STR(pm.query));
    pmRebuildFilter(NULL);
    pmLayoutPanel();
    capturePanel(captureDir, "19_long_query.png");
    pmHandleKey(kVK_Escape, 0, false);
    pmCommitPrompt(form, false, false);
    assert(pm.page == PmPageInput && !strcmp(pm.currentAnswer->name, "name"));
    capturePanel(captureDir, "17_named_input.png");
    ONE(void, pm.inputText, "setString:", id, STR("Maya"));
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.page == PmPageInput && !strcmp(pm.currentAnswer->name, "topic"));
    ONE(void, pmAnswerField(pm.currentAnswer), "setString:", id, STR("{{date}}"));
    pmHandleKey(kVK_Return, 0, false);
    assert(!pm.visible && !strcmp(lastInserted, "Hi Maya, {{date}} for Maya") && !pm.answers);
    togglePrompts();
    assert(rect(pm.panel, "frame").size.width == 640);
    pmOpenEditorForNew("Incomplete", "", "", false);
    assert(!MSG(BOOL, pm.editorSaveBtn, "isEnabled"));
    ONE(void, pm.editorText, "setString:", id, STR(" \n\t　"));
    MSG(void, pm.editorText, "didChangeText");
    pmHandleKey(kVK_ANSI_S, 1UL << 20, false);
    assert(pm.page == PmPageEditor && pm.draft.active && !MSG(BOOL, pm.editorSaveBtn, "isEnabled"));
    pmAction(NULL, sel_registerName("pmEditorKeepDraft:"), NULL);
    pmOpenEditorForNew("", "", "", true);
    assert(pm.editorHasRestoredDraft && !MSG(BOOL, pm.editorSaveBtn, "isEnabled"));
    pmAction(NULL, sel_registerName("pmEditorDiscard:"), NULL);
    pmCommitPrompt(form, false, false);
    assert(!MSG(BOOL, pm.inputConfirmBtn, "isEnabled"));
    assert(MSG(BOOL, GET(pm.resolvedText, "textStorage"), "containsAttachments"));
    ONE(void, pm.inputText, "setString:", id, STR("   "));
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.visible && pm.currentAnswer == pm.answers);
    ONE(void, pm.inputText, "setString:", id, STR("Maya"));
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.currentAnswer == pm.answers->next);
    pmHandleKey(kVK_Escape, 0, false);
    pmOpenEditorForNew("Test chip", "{{input}}", "", false);
    pm.varEditRange = (PmRange){0, 1};
    pmOpenVariable("input", CGRectMake(12, 8, 45, 18));
    ONE(void, pm.variableName, "setStringValue:", id, STR("Language"));
    ONE(void, pm.variableDefault, "setStringValue:", id, STR("C17"));
    pmAction(NULL, sel_registerName("pmVariableDone:"), NULL);
    char *edited = pmSerializeEditorText();
    assert(!strcmp(edited, "{{input:Language|C17}}"));
    free(edited);
    pmOpenVariable("input:Language|C17", CGRectMake(12, 8, 45, 18));
    pmAction(NULL, sel_registerName("pmVarRemove:"), NULL);
    assert(!MSG(BOOL, pm.editorSaveBtn, "isEnabled") && !MSG(unsigned long, GET(pm.editorText, "string"), "length"));
    pmAction(NULL, sel_registerName("pmEditorDiscard:"), NULL);
    const char *body = "Use {{input:Language|Swift}} for {{input:Task|tests}}.\n{{input:Language|Swift}}";
    pmOpenEditorForNew("Review defaults", body, "", false);
    assert(MSG(BOOL, pm.chipWrap, "isHidden") && MSG(BOOL, pm.appsBtn, "isHidden"));
    assert(rect(pm.panel, "frame").size.width == 640);
    pm.varEditRange = (PmRange){4, 1};
    pmOpenVariable("input:Language|Swift", CGRectMake(30, 10, 50, 20));
    assert(MSG(BOOL, pm.variablePopover, "isShown"));
    pmAction(NULL, sel_registerName("pmVariableDone:"), NULL);
    assert(MSG(unsigned long, GET(pm.editorText, "string"), "length") == 14);
    char *roundTrip = pmSerializeEditorText();
    assert(!strcmp(roundTrip, body));
    free(roundTrip);
    pmHandleKey(kVK_ANSI_S, 1UL << 20, false);
    int review = pmSelectedStoreIndex();
    assert(review >= 0 && !strcmp(pm.store.items[review].content, body));
    pmHandleKey(kVK_Tab, 0, false);
    pmHandleKey(kVK_Return, 0, false);
    assert(pm.page == PmPageInput && rect(pm.panel, "frame").size.width == 640);
    assert(GET(pm.panel, "firstResponder") == pm.inputText);
    assert(!strcmp(MSG(const char *, GET(pm.resolvedText, "string"), "UTF8String"), "Use Swift for tests.\nSwift"));
    ONE(void, pm.inputText, "setString:", id, STR("C17"));
    MSG(void, pm.inputText, "didChangeText");
    assert(!strcmp(MSG(const char *, GET(pm.resolvedText, "string"), "UTF8String"), "Use C17 for tests.\nC17"));
    pmHandleKey(kVK_Tab, 0, false);
    ONE(void, pmAnswerField(pm.currentAnswer), "setString:", id, STR("Orbit"));
    pmHandleKey(kVK_Tab, 1UL << 17, false);
    assert(!strcmp(MSG(const char *, GET(pm.inputText, "string"), "UTF8String"), "C17"));
    pmHandleKey(kVK_Return, 0, false);
    assert(!pm.visible && !pm.answers && !strcmp(lastInserted, "Use C17 for Orbit.\nC17"));
    togglePrompts();
    for (int i = 0; i < 7; i++)
        pmHandleKey(kVK_DownArrow, 0, false);
    int selected = pm.selected;
    offset = pm.scrollOffset;
    assert(offset > 0);
    pmHandleKey(kVK_Tab, 0, false);
    pmHandleKey(kVK_Escape, 0, false);
    assert(pm.selected == selected && pm.scrollOffset == offset && GET(pm.searchField, "currentEditor"));
    pmClosePanel(false);
    free(ci.text);
    printf("AX trusted %d, listen %d\n", AXIsProcessTrusted(), CGPreflightListenEventAccess());

    pmClearCapturedContext();
    free(pm.editorOrigContent);
    promptsStoreFree(&pm.store);
    promptsDraftFree(&pm.draft);
    MSG(void, pool, "drain");
    puts("Prompt Manager UI tests passed");
    return 0;
}
