#include "prompts/store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void makeTempDir(char *out, size_t size) {
    snprintf(out, size, "/tmp/orbit-prompts-test-XXXXXX");
    assert(mkdtemp(out) != NULL);
}

static void testVariablesAndHelpers(void) {
    assert(promptsVarCount() == 8);
    assert(promptsVarFind("selection", 9) != NULL);
    assert(promptsVarFind("clipboard", 9) != NULL);
    assert(promptsVarFind("date", 4) != NULL);
    assert(promptsVarFind("time", 4) != NULL);
    assert(promptsVarFind("app", 3) != NULL);
    assert(promptsVarFind("input", 5) != NULL);
    assert(promptsVarFind("unknown", 7) == NULL);

    assert(promptsNeedsInput("Write about {{input}} now"));
    assert(!promptsNeedsInput("Fix: {{selection}}"));

    PromptVars vars = {
        .selection = "hello world",
        .clipboard = "clip text",
        .date = "2026-12-21",
        .time = "16:30",
        .app = "Xcode",
        .input = "concise tone",
    };
    size_t len = 0;
    char *out = promptsResolve(
        "Sel={{selection}} Clip={{clipboard}} Date={{date}} Time={{time}} App={{app}} In={{input}} Keep={{custom}}",
        &vars, &len);
    assert(out != NULL);
    assert(!strcmp(
        out, "Sel=hello world Clip=clip text Date=2026-12-21 Time=16:30 App=Xcode In=concise tone Keep={{custom}}"));
    assert(len == strlen(out));
    free(out);

    size_t cursor = SIZE_MAX;
    vars.cursor = &cursor;
    vars.tomorrow = "22 December 2026";
    assert(promptsNeedsInput("{{input:name}}"));
    out = promptsResolve("😀\n{{cursor}}{{input:name}} {{tomorrow}}", &vars, &len);
    assert(cursor == 5 && !strcmp(out, "😀\nconcise tone 22 December 2026"));
    free(out);

    char dateBuf[32], timeBuf[16];
    promptsFormatDateTime(0, dateBuf, sizeof dateBuf, timeBuf, sizeof timeBuf);
    assert(strlen(dateBuf) == 10 && dateBuf[4] == '-' && dateBuf[7] == '-');
    assert(strlen(timeBuf) == 5 && timeBuf[2] == ':');

    // UTF-8 boundary trim across 4-byte emoji
    const char *emoji = "a😀b";
    assert(promptsUtf8Trim(emoji, 6, 4) == 1);
    assert(promptsUtf8Trim(emoji, 6, 5) == 5);

    char preview[64];
    promptsMakePreview("\n\n  Line one\n\n\n  Line two\n", preview, sizeof preview);
    assert(!strcmp(preview, "Line one\nLine two"));

    assert(!strcmp(promptsSuggestIcon("Fix my English", "Writing"), "pencil"));
    assert(!strcmp(promptsSuggestIcon("Review code", "Coding"), "chevron.left.forwardslash.chevron.right"));
    assert(!strcmp(promptsSuggestIcon("Explain this error", "Coding"), "exclamationmark.triangle"));
    assert(!strcmp(promptsSuggestIcon("Write a commit message", "Coding"), "arrow.triangle.branch"));
}

static void testCrudAndSearch(void) {
    PromptStore s;
    promptsStoreInit(&s);

    PromptMatch matches[16];
    assert(promptsFilter(&s, "", matches, 16) == 0);

    int fw = promptsCreateFolder(&s, "Writing");
    int fc = promptsCreateFolder(&s, "Coding");
    assert(fw == 0 && fc == 1);
    // Duplicate folder name returns existing index
    assert(promptsCreateFolder(&s, "writing") == 0);
    assert(s.folderCount == 2);

    assert(promptsCreateItem(&s, "   ", "", "empty title", NULL, false, 10) == -1);
    int p1 =
        promptsCreateItem(&s, "Fix my English", s.folders[fw].id, "Correct grammar:\n{{selection}}", NULL, true, 100);
    int p2 = promptsCreateItem(&s, "Review code", s.folders[fc].id, "Find bugs in {{clipboard}}", NULL, false, 110);
    int p3 = promptsCreateItem(&s, "Summarize notes", "", "Summarize:\n{{selection}}", NULL, false, 120);
    assert(p1 == 0 && p2 == 1 && p3 == 2);

    // Mark p2 as recently used -> ordering with empty query: Pinned (p1), Recent (p2), All (p3)
    promptsMarkUsed(&s, p2, 200);
    assert(promptsFilter(&s, "", matches, 16) == 3);
    assert(matches[0].index == p1 && matches[0].section == PromptSecPinned);
    assert(matches[1].index == p2 && matches[1].section == PromptSecRecent);
    assert(matches[2].index == p3 && matches[2].section == PromptSecAll);

    // Fuzzy search across title, folder, content, multi-word
    assert(promptsFilter(&s, "fme", matches, 16) == 1 && matches[0].index == p1);
    assert(promptsFilter(&s, "coding", matches, 16) == 1 && matches[0].index == p2);
    assert(promptsFilter(&s, "grammar", matches, 16) == 1 && matches[0].index == p1);
    assert(promptsFilter(&s, "review clip", matches, 16) == 1 && matches[0].index == p2);
    assert(promptsFilter(&s, "zzzzno", matches, 16) == 0);

    // Update, duplicate, pin, move folder, delete
    assert(promptsUpdateItem(&s, p3, "Summarize meeting", s.folders[fw].id, "Bullet points for {{app}}", NULL, 250));
    assert(!strcmp(promptsFolderName(&s, s.items[p3].folderId), "Writing"));

    int p4 = promptsDuplicateItem(&s, p1, 300);
    assert(p4 == 3 && strstr(s.items[p4].title, "Copy") != NULL && !s.items[p4].pinned);

    assert(promptsTogglePin(&s, p4, 301) && s.items[p4].pinned);
    assert(promptsMoveItemToFolder(&s, p4, s.folders[fc].id, 302));
    assert(!strcmp(promptsFolderName(&s, s.items[p4].folderId), "Coding"));

    // Rename & reorder & delete folder (unfiles prompts in deleted folder)
    assert(!promptsRenameFolder(&s, fc, "Writing"));
    assert(promptsRenameFolder(&s, fc, "Engineering"));
    assert(promptsMoveFolder(&s, fc, fw));
    assert(!strcmp(s.folders[0].name, "Engineering"));
    assert(promptsDeleteFolder(&s, 0));
    assert(s.items[p2].folderId[0] == '\0');
    assert(s.items[p4].folderId[0] == '\0');

    assert(promptsDeleteItem(&s, p4) && s.count == 3);
    promptsStoreFree(&s);
}

static void testPersistenceAndImportExport(void) {
    char dir[128];
    makeTempDir(dir, sizeof dir);

    char storePath[256], draftPath[256], jsonPath[256], mdPath[256], txtPath[256], badPath[256], symPath[256];
    snprintf(storePath, sizeof storePath, "%s/prompts.json", dir);
    snprintf(draftPath, sizeof draftPath, "%s/draft.json", dir);
    snprintf(jsonPath, sizeof jsonPath, "%s/export.json", dir);
    snprintf(mdPath, sizeof mdPath, "%s/export.md", dir);
    snprintf(txtPath, sizeof txtPath, "%s/export.txt", dir);
    snprintf(badPath, sizeof badPath, "%s/bad.json", dir);
    snprintf(symPath, sizeof symPath, "%s/sym.json", dir);

    PromptStore s;
    promptsStoreInit(&s);
    int fw = promptsCreateFolder(&s, "Writing");
    int fc = promptsCreateFolder(&s, "Coding");
    promptsCreateItem(&s, "Fix \"quotes\" & \\slash", s.folders[fw].id, "Line 1\nLine 2\t{{selection}} 😀", NULL, true,
                      1000);
    promptsCreateItem(&s, "Review code", s.folders[fc].id, "Check edge cases in {{clipboard}}", NULL, false, 1001);
    s.items[1].trigger =
        (TriggerRule){.keys = ":review, :pr", .apps = "com.apple.Mail", .flags = TriggerWord | TriggerSpace};
    promptsMarkUsed(&s, 1, 1050);

    assert(promptsStoreSaveFile(&s, storePath));

    // Roundtrip load
    PromptStore loaded;
    promptsStoreInit(&loaded);
    assert(promptsStoreLoadFile(&loaded, storePath));
    assert(loaded.folderCount == 2 && loaded.count == 2);
    assert(!strcmp(loaded.items[0].title, "Fix \"quotes\" & \\slash"));
    assert(!strcmp(loaded.items[0].content, "Line 1\nLine 2\t{{selection}} 😀"));
    assert(loaded.items[0].pinned);
    assert(!memcmp(&loaded.items[1].trigger, &s.items[1].trigger, sizeof(TriggerRule)));
    PromptMatch hits[2];
    assert(promptsFilter(&loaded, ":pr", hits, 2) == 1 && hits[0].index == 1);
    assert(loaded.items[1].lastUsedAt == 1050 && loaded.items[1].useCount == 1);

    // Malformed JSON must fail without wiping loaded store
    FILE *bf = fopen(badPath, "w");
    assert(bf);
    fputs("{not valid json", bf);
    fclose(bf);
    assert(!promptsStoreLoadFile(&loaded, badPath));
    assert(loaded.count == 2);

    // Symlink must be rejected
    assert(symlink(storePath, symPath) == 0);
    assert(!promptsStoreLoadFile(&loaded, symPath));
    assert(loaded.count == 2);

    // Missing file loads cleanly as empty
    char missingPath[256];
    snprintf(missingPath, sizeof missingPath, "%s/missing.json", dir);
    PromptStore empty;
    promptsStoreInit(&empty);
    assert(promptsStoreLoadFile(&empty, missingPath) && empty.count == 0);

    // Draft save / load / clear
    PromptDraft d = {.active = true, .savedAt = 1234};
    d.trigger = s.items[1].trigger;
    strlcpy(d.title, "Draft Title", sizeof d.title);
    d.content = strdup("Unfinished {{selection}}");
    d.contentLen = strlen(d.content);
    assert(promptsDraftSaveFile(&d, draftPath));
    promptsDraftFree(&d);
    assert(promptsDraftLoadFile(&d, draftPath));
    assert(!strcmp(d.trigger.keys, ":review, :pr"));
    assert(d.active && !strcmp(d.title, "Draft Title") && !strcmp(d.content, "Unfinished {{selection}}"));
    assert(promptsDraftClearFile(draftPath));
    promptsDraftFree(&d);

    // Export / Import JSON, Markdown, Plain text
    assert(promptsExportFile(&s, jsonPath, PromptFormatJSON, -1));
    assert(promptsExportFile(&s, mdPath, PromptFormatMarkdown, -1));
    assert(promptsExportFile(&s, txtPath, PromptFormatText, -1));

    PromptStore ij, im, it;
    promptsStoreInit(&ij);
    promptsStoreInit(&im);
    promptsStoreInit(&it);
    assert(promptsImportFile(&ij, jsonPath, PromptFormatJSON, 2000) == 2);
    assert(ij.count == 2 && ij.folderCount == 2 && ij.items[0].pinned);

    assert(ij.items[1].trigger.flags & TriggerOff);
    assert(promptsImportFile(&im, mdPath, PromptFormatMarkdown, 2000) == 2);
    assert(im.count == 2 && im.folderCount == 2 && im.items[0].pinned);
    assert(!strcmp(promptsFolderName(&im, im.items[1].folderId), "Coding"));

    assert(promptsImportFile(&it, txtPath, PromptFormatText, 2000) == 2);
    assert(it.count == 2);

    // Bare JSON array import
    const char *bare = "[{\"title\":\"Quick\",\"body\":\"Hi {{app}}\"}]";
    assert(promptsImportBuffer(&it, bare, strlen(bare), PromptFormatJSON, "fallback", 3000) == 1);
    assert(it.count == 3 && !strcmp(it.items[2].title, "Quick"));

    promptsStoreFree(&s);
    promptsStoreFree(&loaded);
    promptsStoreFree(&empty);
    promptsStoreFree(&ij);
    promptsStoreFree(&im);
    promptsStoreFree(&it);

    unlink(storePath);
    unlink(draftPath);
    unlink(jsonPath);
    unlink(mdPath);
    unlink(txtPath);
    unlink(badPath);
    unlink(symPath);
    rmdir(dir);
}

int main(void) {
    testVariablesAndHelpers();
    testCrudAndSearch();
    testPersistenceAndImportExport();
    puts("Prompt store tests passed");
    return 0;
}
