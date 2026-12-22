#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "prompts/trigger.h"

enum {
    PromptMaxItems = 1024,
    PromptMaxFolders = 64,
    PromptIdLen = 37,
    PromptTitleMax = 128,
    PromptFolderNameMax = 64,
    PromptIconMax = 48,
    PromptContentMax = 16384,
    PromptMaxFileBytes = 4 * 1024 * 1024,
    PromptPreviewMax = 512,
    PromptInputMax = 4096,
    PromptRecentLimit = 8
};

typedef enum {
    PromptSecPinned = 0,
    PromptSecRecent = 1,
    PromptSecAll = 2,
} PromptSection;

typedef struct {
    const char *name;  // e.g. "selection"
    const char *token; // e.g. "{{selection}}"
    const char *label; // e.g. "Selected text"
    const char *menu;  // e.g. "Selected text  {{selection}}"
} PromptVar;

typedef struct {
    char id[PromptIdLen];
    char name[PromptFolderNameMax];
} PromptFolder;

typedef struct {
    char id[PromptIdLen];
    char title[PromptTitleMax];
    char folderId[PromptIdLen];
    char icon[PromptIconMax];
    char *content;
    size_t contentLen;
    TriggerRule trigger;
    bool isSnippet;
    bool pinned;
    int64_t createdAt;
    int64_t updatedAt;
    int64_t lastUsedAt;
    uint32_t useCount;
} PromptItem;

typedef struct {
    TriggerRule trigger;
    bool active;
    bool isSnippet;
    char targetId[PromptIdLen]; // empty for new prompt draft
    char title[PromptTitleMax];
    char folderId[PromptIdLen];
    char *content;
    size_t contentLen;
    int64_t savedAt;
} PromptDraft;

typedef struct {
    PromptFolder folders[PromptMaxFolders];
    int folderCount;
    PromptItem items[PromptMaxItems];
    int count;
    uint64_t seq;
} PromptStore;

typedef struct {
    int index;
    int score;
    PromptSection section;
} PromptMatch;

typedef struct PromptAnswer {
    char *name, *value;
    struct PromptAnswer *next;
} PromptAnswer;

typedef struct {
    const PromptAnswer *answers;
    const char *selection;
    const char *clipboard;
    const char *date;
    const char *time;
    const char *app;
    const char *input;
    const char *tomorrow;
    size_t *cursor;
    // Preview only. Report missing inputs without parsing user-provided values as templates.
    void (*placeholder)(const char *output, size_t length, const char *token, size_t tokenLength);
} PromptVars;

typedef enum {
    PromptFormatJSON = 0,
    PromptFormatMarkdown = 1,
    PromptFormatText = 2,
} PromptFormat;

// Lifecycle
void promptsStoreInit(PromptStore *s);
void promptsStoreFree(PromptStore *s);
void promptsDraftFree(PromptDraft *d);

// Variables
int promptsVarCount(void);
const PromptVar *promptsVarAt(int index);
const PromptVar *promptsVarFind(const char *name, size_t len);
char *promptsNextInput(const char **content, const PromptAnswer *answers);
bool promptsNeedsInput(const char *content);
char *promptsResolve(const char *content, const PromptVars *vars, size_t *outLen);
void promptsFormatDateTime(time_t now, char *dateOut, size_t dateSize, char *timeOut, size_t timeSize);

// Helpers
const char *promptsSuggestIcon(const char *title, const char *folderName);
size_t promptsUtf8Trim(const char *s, size_t len, size_t maxBytes);
void promptsMakePreview(const char *content, char *out, size_t outSize);

// Folders
int promptsFindFolder(const PromptStore *s, const char *id);
int promptsFindFolderByName(const PromptStore *s, const char *name);
const char *promptsFolderName(const PromptStore *s, const char *folderId);
int promptsCreateFolder(PromptStore *s, const char *name);
bool promptsRenameFolder(PromptStore *s, int index, const char *name);
bool promptsDeleteFolder(PromptStore *s, int index);
bool promptsMoveFolder(PromptStore *s, int from, int to);

// Prompts
int promptsFindItem(const PromptStore *s, const char *id);
int promptsCreateItem(PromptStore *s, const char *title, const char *folderId, const char *content, const char *icon,
                      bool pinned, int64_t now);
bool promptsUpdateItem(PromptStore *s, int index, const char *title, const char *folderId, const char *content,
                       const char *icon, int64_t now);
int promptsDuplicateItem(PromptStore *s, int index, int64_t now);
bool promptsDeleteItem(PromptStore *s, int index);
bool promptsTogglePin(PromptStore *s, int index, int64_t now);
bool promptsMoveItemToFolder(PromptStore *s, int index, const char *folderId, int64_t now);
void promptsMarkUsed(PromptStore *s, int index, int64_t now);

// Fuzzy search & ordering
int promptsFilter(const PromptStore *s, const char *query, PromptMatch *out, int cap);

// Local persistent storage (atomic, O_NOFOLLOW)
bool promptsStorePath(const char *home, char *out, size_t size);
bool promptsDraftPath(const char *home, char *out, size_t size);
bool promptsStoreLoadFile(PromptStore *s, const char *path);
bool promptsStoreSaveFile(const PromptStore *s, const char *path);
bool promptsStoreLoad(PromptStore *s, const char *home);
bool promptsStoreSave(const PromptStore *s, const char *home);
bool promptsDraftLoadFile(PromptDraft *d, const char *path);
bool promptsDraftSaveFile(const PromptDraft *d, const char *path);
bool promptsDraftClearFile(const char *path);
bool promptsDraftLoad(PromptDraft *d, const char *home);
bool promptsDraftSave(const PromptDraft *d, const char *home);
bool promptsDraftClear(const char *home);

// Import / Export
char *promptsExportStore(const PromptStore *s, PromptFormat fmt, int singleIndex, size_t *outLen);
int promptsImportBuffer(PromptStore *s, const char *data, size_t len, PromptFormat fmt, const char *fallbackTitle,
                        int64_t now);
bool promptsExportFile(const PromptStore *s, const char *path, PromptFormat fmt, int singleIndex);
int promptsImportFile(PromptStore *s, const char *path, PromptFormat fmt, int64_t now);
PromptFormat promptsFormatForPath(const char *path);
