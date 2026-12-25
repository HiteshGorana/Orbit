#include "prompts/store.h"
#include "shared/channel.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static const PromptVar kPromptVars[] = {
    {"selection", "{{selection}}", "Selected text", "Selected text  {{selection}}"},
    {"clipboard", "{{clipboard}}", "Clipboard", "Clipboard  {{clipboard}}"},
    {"date", "{{date}}", "Date", "Date  {{date}}"},
    {"time", "{{time}}", "Time", "Time  {{time}}"},
    {"app", "{{app}}", "App", "Active app  {{app}}"},
    {"tomorrow", "{{tomorrow}}", "Tomorrow", "Tomorrow  {{tomorrow}}"},
    {"cursor", "{{cursor}}", "Cursor", "Cursor  {{cursor}}"},
    {"input", "{{input}}", "Input", "Custom input  {{input}}"},
};

enum { PromptVarTotal = (int)(sizeof kPromptVars / sizeof *kPromptVars) };

int promptsVarCount(void) { return PromptVarTotal; }
const PromptVar *promptsVarAt(int index) { return (index >= 0 && index < PromptVarTotal) ? &kPromptVars[index] : NULL; }
const PromptVar *promptsVarFind(const char *name, size_t len) {
    for (int i = 0; i < PromptVarTotal; i++)
        if (strlen(kPromptVars[i].name) == len && !memcmp(kPromptVars[i].name, name, len))
            return &kPromptVars[i];
    return NULL;
}

void promptsStoreInit(PromptStore *s) {
    if (!s)
        return;
    s->folderCount = 0;
    s->count = 0;
    s->seq = 0;
}

void promptsStoreFree(PromptStore *s) {
    if (!s)
        return;
    for (int i = 0; i < s->count; i++)
        free(s->items[i].content);
    s->folderCount = 0;
    s->count = 0;
    s->seq = 0;
}

void promptsDraftFree(PromptDraft *d) {
    if (!d)
        return;
    free(d->content);
    memset(d, 0, sizeof *d);
}

// Dynamic byte buffer for JSON/Markdown/Text serialization and variable expansion.
typedef struct {
    char *data;
    size_t len;
    size_t cap;
    bool oom;
} PromptBuf;

static bool bufReserve(PromptBuf *b, size_t extra) {
    if (b->oom)
        return false;
    if (extra > SIZE_MAX - b->len - 1) {
        b->oom = true;
        return false;
    }
    size_t need = b->len + extra + 1;
    if (need <= b->cap)
        return true;
    size_t next = b->cap ? b->cap * 2 : 256;
    while (next < need) {
        if (next > SIZE_MAX / 2) {
            next = need;
            break;
        }
        next *= 2;
    }
    char *p = realloc(b->data, next);
    if (!p) {
        b->oom = true;
        return false;
    }
    b->data = p;
    b->cap = next;
    return true;
}

static void bufAppend(PromptBuf *b, const char *s, size_t n) {
    if (!n || !bufReserve(b, n))
        return;
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void bufAppendStr(PromptBuf *b, const char *s) {
    if (s)
        bufAppend(b, s, strlen(s));
}

static void bufAppendChar(PromptBuf *b, char c) { bufAppend(b, &c, 1); }

static void bufAppendJSONStr(PromptBuf *b, const char *s, size_t len) {
    bufAppendChar(b, '"');
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '"':
            bufAppend(b, "\\\"", 2);
            break;
        case '\\':
            bufAppend(b, "\\\\", 2);
            break;
        case '\b':
            bufAppend(b, "\\b", 2);
            break;
        case '\f':
            bufAppend(b, "\\f", 2);
            break;
        case '\n':
            bufAppend(b, "\\n", 2);
            break;
        case '\r':
            bufAppend(b, "\\r", 2);
            break;
        case '\t':
            bufAppend(b, "\\t", 2);
            break;
        default:
            if (c < 0x20) {
                char esc[8];
                snprintf(esc, sizeof esc, "\\u%04x", c);
                bufAppend(b, esc, 6);
            } else {
                bufAppendChar(b, (char)c);
            }
            break;
        }
    }
    bufAppendChar(b, '"');
}

size_t promptsUtf8Trim(const char *s, size_t len, size_t maxBytes) {
    if (!s || len == 0 || maxBytes == 0)
        return 0;
    if (len <= maxBytes)
        return len;
    size_t n = maxBytes;
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80)
        n--;
    return n;
}

static void copyTrimmed(char *dst, size_t dstSize, const char *src) {
    if (!dst || dstSize == 0)
        return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (*src && (*src == ' ' || *src == '\t' || *src == '\r' || *src == '\n'))
        src++;
    size_t len = strlen(src);
    while (len > 0 && (src[len - 1] == ' ' || src[len - 1] == '\t' || src[len - 1] == '\r' || src[len - 1] == '\n'))
        len--;
    size_t keep = promptsUtf8Trim(src, len, dstSize - 1);
    memmove(dst, src, keep);
    dst[keep] = '\0';
}

static char *dupClamped(const char *src, size_t srcLen, size_t *outLen) {
    if (!src) {
        src = "";
        srcLen = 0;
    }
    size_t n = promptsUtf8Trim(src, srcLen, PromptContentMax);
    char *copy = malloc(n + 1);
    if (!copy)
        return NULL;
    if (n)
        memcpy(copy, src, n);
    copy[n] = '\0';
    if (outLen)
        *outLen = n;
    return copy;
}

static void nextId(PromptStore *s, char prefix, char out[PromptIdLen]) {
    uint64_t t = (uint64_t)time(NULL);
    uint64_t seq = ++s->seq;
    snprintf(out, PromptIdLen, "%c_%llx_%llx", prefix, (unsigned long long)t, (unsigned long long)seq);
}

static bool strContainsCI(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0])
        return false;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == nlen)
            return true;
    }
    return false;
}

const char *promptsSuggestIcon(const char *title, const char *folderName) {
    const char *t = title ? title : "";
    const char *f = folderName ? folderName : "";
    if (strContainsCI(t, "error") || strContainsCI(t, "bug") || strContainsCI(t, "crash") ||
        strContainsCI(t, "exception") || strContainsCI(t, "warning"))
        return "exclamationmark.triangle";
    if (strContainsCI(t, "commit") || strContainsCI(t, "git") || strContainsCI(t, "branch") ||
        strContainsCI(t, "pull request") || strContainsCI(t, " pr "))
        return "arrow.triangle.branch";
    if (strContainsCI(t, "code") || strContainsCI(t, "review") || strContainsCI(t, "refactor") ||
        strContainsCI(t, "debug") || strContainsCI(t, "function") || strContainsCI(f, "coding") ||
        strContainsCI(f, "code") || strContainsCI(f, "dev"))
        return "chevron.left.forwardslash.chevron.right";
    if (strContainsCI(t, "fix") || strContainsCI(t, "write") || strContainsCI(t, "rewrite") ||
        strContainsCI(t, "grammar") || strContainsCI(t, "english") || strContainsCI(t, "edit") ||
        strContainsCI(t, "tone") || strContainsCI(f, "writing"))
        return "pencil";
    if (strContainsCI(t, "summarize") || strContainsCI(t, "summary") || strContainsCI(t, "note") ||
        strContainsCI(t, "meeting") || strContainsCI(f, "work"))
        return "doc.text";
    if (strContainsCI(t, "email") || strContainsCI(t, "reply") || strContainsCI(t, "message"))
        return "envelope";
    if (strContainsCI(t, "translate"))
        return "globe";
    return "doc.text";
}

static const char *promptAnswer(const PromptAnswer *a, const char *name, size_t n) {
    for (; a; a = a->next)
        if (strlen(a->name) == n && !memcmp(a->name, name, n))
            return a->value;
    return NULL;
}

char *promptsNextInput(const char **content, const PromptAnswer *answers) {
    const char *p = *content;
    while (p && (p = strstr(p, "{{input"))) {
        p += 7;
        const char *end = strstr(p, "}}");
        if (!end)
            break;
        if (p == end || (*p == ':' && end > p + 1)) {
            if (*p == ':')
                p++;
            size_t n = (size_t)(end - p);
            *content = end + 2;
            if (!promptAnswer(answers, p, n))
                return strndup(p, n);
            p = end + 2;
        }
    }
    return NULL;
}

bool promptsNeedsInput(const char *content) {
    char *name = promptsNextInput(&content, NULL);
    if (!name)
        return false;
    free(name);
    return true;
}

char *promptsResolve(const char *content, const PromptVars *vars, size_t *outLen) {
    PromptBuf b = {0};
    if (!content) {
        bufAppendChar(&b, '\0');
        b.len = 0;
        if (outLen)
            *outLen = 0;
        return b.data;
    }
    const char *p = content;
    while (*p) {
        if (p[0] == '{' && p[1] == '{') {
            const char *close = strstr(p + 2, "}}");
            if (close) {
                const char *name = p + 2;
                size_t nameLen = (size_t)(close - name);
                const PromptVar *v = nameLen > 6 && !memcmp(name, "input:", 6) ? promptsVarFind("input", 5)
                                                                               : promptsVarFind(name, nameLen);
                if (v) {
                    const char *rep = "";
                    if (vars) {
                        if (!strcmp(v->name, "selection") && vars->selection)
                            rep = vars->selection;
                        else if (!strcmp(v->name, "clipboard") && vars->clipboard)
                            rep = vars->clipboard;
                        else if (!strcmp(v->name, "date") && vars->date)
                            rep = vars->date;
                        else if (!strcmp(v->name, "time") && vars->time)
                            rep = vars->time;
                        else if (!strcmp(v->name, "app") && vars->app)
                            rep = vars->app;
                        else if (!strcmp(v->name, "tomorrow") && vars->tomorrow)
                            rep = vars->tomorrow;
                        else if (!strcmp(v->name, "cursor") && vars->cursor && *vars->cursor == SIZE_MAX)
                            *vars->cursor = b.len;
                        else if (!strcmp(v->name, "input")) {
                            const char *answer =
                                promptAnswer(vars->answers, nameLen > 6 ? name + 6 : "", nameLen > 6 ? nameLen - 6 : 0);
                            rep = answer ? answer : vars->input ? vars->input : "";
                            if (!*rep && vars->placeholder)
                                vars->placeholder(b.data, b.len, name, nameLen);
                        }
                    }
                    bufAppendStr(&b, rep);
                    p = close + 2;
                    continue;
                }
            }
        }
        bufAppendChar(&b, *p++);
    }
    if (!bufReserve(&b, 0)) {
        free(b.data);
        if (outLen)
            *outLen = 0;
        return NULL;
    }
    b.data[b.len] = '\0';
    if (outLen)
        *outLen = b.len;
    return b.data;
}

void promptsFormatDateTime(time_t now, char *dateOut, size_t dateSize, char *timeOut, size_t timeSize) {
    struct tm tmBuf;
    localtime_r(&now, &tmBuf);
    if (dateOut && dateSize)
        strftime(dateOut, dateSize, "%Y-%m-%d", &tmBuf);
    if (timeOut && timeSize)
        strftime(timeOut, timeSize, "%H:%M", &tmBuf);
}

void promptsMakePreview(const char *content, char *out, size_t outSize) {
    if (!out || outSize == 0)
        return;
    out[0] = '\0';
    if (!content)
        return;
    size_t j = 0;
    int newlines = 0;
    const char *p = content;
    while (*p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
        p++;
    while (*p && j + 1 < outSize) {
        char c = *p++;
        if (c == '\r') {
            if (*p == '\n')
                p++;
            c = '\n';
        }
        if (c == '\n') {
            while (*p == ' ' || *p == '\t')
                p++;
            if (newlines >= 1)
                continue;
            newlines++;
            out[j++] = '\n';
            continue;
        }
        newlines = 0;
        out[j++] = c;
    }
    while (j > 0 && (out[j - 1] == '\n' || out[j - 1] == ' ' || out[j - 1] == '\t'))
        j--;
    j = promptsUtf8Trim(out, j, outSize - 1);
    out[j] = '\0';
}

// --- Folders ---
int promptsFindFolder(const PromptStore *s, const char *id) {
    if (!s || !id || !id[0])
        return -1;
    for (int i = 0; i < s->folderCount; i++)
        if (!strcmp(s->folders[i].id, id))
            return i;
    return -1;
}

int promptsFindFolderByName(const PromptStore *s, const char *name) {
    if (!s || !name || !name[0])
        return -1;
    for (int i = 0; i < s->folderCount; i++)
        if (!strcasecmp(s->folders[i].name, name))
            return i;
    return -1;
}

const char *promptsFolderName(const PromptStore *s, const char *folderId) {
    int idx = promptsFindFolder(s, folderId);
    return idx >= 0 ? s->folders[idx].name : "";
}

int promptsCreateFolder(PromptStore *s, const char *name) {
    if (!s || s->folderCount >= PromptMaxFolders)
        return -1;
    char clean[PromptFolderNameMax];
    copyTrimmed(clean, sizeof clean, name);
    if (!clean[0])
        return -1;
    int existing = promptsFindFolderByName(s, clean);
    if (existing >= 0)
        return existing;
    int idx = s->folderCount++;
    nextId(s, 'f', s->folders[idx].id);
    strlcpy(s->folders[idx].name, clean, sizeof s->folders[idx].name);
    return idx;
}

bool promptsRenameFolder(PromptStore *s, int index, const char *name) {
    if (!s || index < 0 || index >= s->folderCount)
        return false;
    char clean[PromptFolderNameMax];
    copyTrimmed(clean, sizeof clean, name);
    if (!clean[0])
        return false;
    int dup = promptsFindFolderByName(s, clean);
    if (dup >= 0 && dup != index)
        return false;
    strlcpy(s->folders[index].name, clean, sizeof s->folders[index].name);
    return true;
}

bool promptsDeleteFolder(PromptStore *s, int index) {
    if (!s || index < 0 || index >= s->folderCount)
        return false;
    char removed[PromptIdLen];
    strlcpy(removed, s->folders[index].id, sizeof removed);
    for (int i = 0; i < s->count; i++)
        if (!strcmp(s->items[i].folderId, removed))
            s->items[i].folderId[0] = '\0';
    memmove(&s->folders[index], &s->folders[index + 1], (size_t)(s->folderCount - index - 1) * sizeof *s->folders);
    s->folderCount--;
    return true;
}

bool promptsMoveFolder(PromptStore *s, int from, int to) {
    if (!s || from < 0 || from >= s->folderCount || to < 0 || to >= s->folderCount || from == to)
        return false;
    PromptFolder tmp = s->folders[from];
    if (from < to)
        memmove(&s->folders[from], &s->folders[from + 1], (size_t)(to - from) * sizeof *s->folders);
    else
        memmove(&s->folders[to + 1], &s->folders[to], (size_t)(from - to) * sizeof *s->folders);
    s->folders[to] = tmp;
    return true;
}

// --- Prompts ---
int promptsFindItem(const PromptStore *s, const char *id) {
    if (!s || !id || !id[0])
        return -1;
    for (int i = 0; i < s->count; i++)
        if (!strcmp(s->items[i].id, id))
            return i;
    return -1;
}

int promptsCreateItem(PromptStore *s, const char *title, const char *folderId, const char *content, const char *icon,
                      bool pinned, int64_t now) {
    if (!s || s->count >= PromptMaxItems)
        return -1;
    char cleanTitle[PromptTitleMax];
    copyTrimmed(cleanTitle, sizeof cleanTitle, title);
    if (!cleanTitle[0])
        return -1;
    size_t contentLen = 0;
    char *copy = dupClamped(content ? content : "", content ? strlen(content) : 0, &contentLen);
    if (!copy)
        return -1;
    int idx = s->count++;
    PromptItem *it = &s->items[idx];
    memset(it, 0, sizeof *it);
    nextId(s, 'p', it->id);
    strlcpy(it->title, cleanTitle, sizeof it->title);
    if (folderId && promptsFindFolder(s, folderId) >= 0)
        strlcpy(it->folderId, folderId, sizeof it->folderId);
    const char *fname = promptsFolderName(s, it->folderId);
    const char *sym = (icon && icon[0]) ? icon : promptsSuggestIcon(it->title, fname);
    strlcpy(it->icon, sym, sizeof it->icon);
    it->content = copy;
    it->contentLen = contentLen;
    it->pinned = pinned;
    it->createdAt = now;
    it->updatedAt = now;
    return idx;
}

bool promptsUpdateItem(PromptStore *s, int index, const char *title, const char *folderId, const char *content,
                       const char *icon, int64_t now) {
    if (!s || index < 0 || index >= s->count)
        return false;
    char cleanTitle[PromptTitleMax];
    copyTrimmed(cleanTitle, sizeof cleanTitle, title);
    if (!cleanTitle[0])
        return false;
    size_t contentLen = 0;
    char *copy = dupClamped(content ? content : "", content ? strlen(content) : 0, &contentLen);
    if (!copy)
        return false;
    PromptItem *it = &s->items[index];
    free(it->content);
    it->content = copy;
    it->contentLen = contentLen;
    strlcpy(it->title, cleanTitle, sizeof it->title);
    if (folderId && promptsFindFolder(s, folderId) >= 0)
        strlcpy(it->folderId, folderId, sizeof it->folderId);
    else
        it->folderId[0] = '\0';
    if (icon && icon[0])
        strlcpy(it->icon, icon, sizeof it->icon);
    else
        strlcpy(it->icon, promptsSuggestIcon(it->title, promptsFolderName(s, it->folderId)), sizeof it->icon);
    it->updatedAt = now;
    return true;
}

int promptsDuplicateItem(PromptStore *s, int index, int64_t now) {
    if (!s || index < 0 || index >= s->count || s->count >= PromptMaxItems)
        return -1;
    const PromptItem *src = &s->items[index];
    char title[PromptTitleMax];
    snprintf(title, sizeof title, "%s Copy", src->title);
    int dup = promptsCreateItem(s, title, src->folderId, src->content, src->icon, false, now);
    if (dup >= 0)
        s->items[dup].isSnippet = src->isSnippet;
    return dup;
}

bool promptsDeleteItem(PromptStore *s, int index) {
    if (!s || index < 0 || index >= s->count)
        return false;
    free(s->items[index].content);
    memmove(&s->items[index], &s->items[index + 1], (size_t)(s->count - index - 1) * sizeof *s->items);
    s->count--;
    return true;
}

bool promptsTogglePin(PromptStore *s, int index, int64_t now) {
    if (!s || index < 0 || index >= s->count)
        return false;
    s->items[index].pinned = !s->items[index].pinned;
    s->items[index].updatedAt = now;
    return true;
}

bool promptsMoveItemToFolder(PromptStore *s, int index, const char *folderId, int64_t now) {
    if (!s || index < 0 || index >= s->count)
        return false;
    if (folderId && folderId[0] && promptsFindFolder(s, folderId) < 0)
        return false;
    if (folderId && folderId[0])
        strlcpy(s->items[index].folderId, folderId, sizeof s->items[index].folderId);
    else
        s->items[index].folderId[0] = '\0';
    s->items[index].updatedAt = now;
    return true;
}

void promptsMarkUsed(PromptStore *s, int index, int64_t now) {
    if (!s || index < 0 || index >= s->count)
        return;
    s->items[index].lastUsedAt = now;
    s->items[index].useCount++;
}

// --- Fuzzy Search ---
static bool isBoundary(const char *s, size_t pos) {
    if (pos == 0)
        return true;
    unsigned char prev = (unsigned char)s[pos - 1];
    return prev == ' ' || prev == '\t' || prev == '\n' || prev == '-' || prev == '_' || prev == '/' || prev == '.';
}

static int fuzzyScoreField(const char *hay, const char *tok, size_t tokLen) {
    if (!hay || !hay[0] || !tokLen)
        return 0;
    size_t hlen = strlen(hay);
    // Exact prefix bonus.
    if (hlen >= tokLen && !strncasecmp(hay, tok, tokLen))
        return 120 + (hlen == tokLen ? 40 : 0);
    // Contiguous substring bonus.
    for (size_t i = 0; i + tokLen <= hlen; i++) {
        if (!strncasecmp(hay + i, tok, tokLen))
            return 85 + (isBoundary(hay, i) ? 20 : 0) - (int)(i > 30 ? 30 : i);
    }
    // Fuzzy subsequence matching.
    size_t ti = 0;
    int score = 0;
    int streak = 0;
    for (size_t hi = 0; hi < hlen && ti < tokLen; hi++) {
        if (tolower((unsigned char)hay[hi]) == tolower((unsigned char)tok[ti])) {
            score += 10 + (streak * 6) + (isBoundary(hay, hi) ? 8 : 0);
            streak++;
            ti++;
        } else {
            streak = 0;
            score -= 1;
        }
    }
    if (ti < tokLen)
        return 0;
    return score < 1 ? 1 : score;
}

static const PromptStore *gSortStore;

static int cmpMatch(const void *a, const void *b) {
    const PromptMatch *ma = (const PromptMatch *)a;
    const PromptMatch *mb = (const PromptMatch *)b;
    if (ma->section != mb->section)
        return (int)ma->section - (int)mb->section;
    if (ma->score != mb->score)
        return mb->score - ma->score;
    const PromptItem *ia = &gSortStore->items[ma->index];
    const PromptItem *ib = &gSortStore->items[mb->index];
    if (ma->section == PromptSecPinned || ma->section == PromptSecRecent) {
        if (ia->lastUsedAt != ib->lastUsedAt)
            return ia->lastUsedAt > ib->lastUsedAt ? -1 : 1;
    }
    if (ia->updatedAt != ib->updatedAt)
        return ia->updatedAt > ib->updatedAt ? -1 : 1;
    return strcasecmp(ia->title, ib->title);
}

int promptsFilter(const PromptStore *s, const char *query, PromptMatch *out, int cap) {
    if (!s || !out || cap <= 0)
        return 0;
    char q[256];
    copyTrimmed(q, sizeof q, query ? query : "");
    int count = 0;
    if (!q[0]) {
        // Assign section: Pinned, Recent (up to PromptRecentLimit with lastUsedAt > 0), All.
        int recentSeen = 0;
        for (int i = 0; i < s->count && count < cap; i++) {
            const PromptItem *it = &s->items[i];
            PromptSection sec = it->pinned ? PromptSecPinned : (it->lastUsedAt > 0 ? PromptSecRecent : PromptSecAll);
            out[count++] = (PromptMatch){.index = i, .score = 0, .section = sec};
        }
        gSortStore = s;
        qsort(out, (size_t)count, sizeof *out, cmpMatch);
        for (int i = 0; i < count; i++) {
            if (out[i].section == PromptSecRecent) {
                if (recentSeen < PromptRecentLimit)
                    recentSeen++;
                else
                    out[i].section = PromptSecAll;
            }
        }
        return count;
    }
    // Tokenize query on whitespace; every token must match title, folder, or content.
    const char *toks[16];
    size_t tokLens[16];
    int nTok = 0;
    const char *p = q;
    while (*p && nTok < 16) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        toks[nTok] = start;
        tokLens[nTok] = (size_t)(p - start);
        nTok++;
    }
    for (int i = 0; i < s->count && count < cap; i++) {
        const PromptItem *it = &s->items[i];
        const char *fname = promptsFolderName(s, it->folderId);
        int total = 0;
        bool matched = true;
        for (int t = 0; t < nTok; t++) {
            int st = fuzzyScoreField(it->title, toks[t], tokLens[t]) * 3;
            int sf = fuzzyScoreField(fname, toks[t], tokLens[t]) * 2;
            int sc = fuzzyScoreField(it->content, toks[t], tokLens[t]);
            int sk = fuzzyScoreField(it->trigger.keys, toks[t], tokLens[t]) * 3;
            int best = st > sk ? st : sk;
            if (sf > best)
                best = sf;
            if (sc > best)
                best = sc;
            if (best <= 0) {
                matched = false;
                break;
            }
            total += best;
        }
        if (matched) {
            if (it->pinned)
                total += 15;
            out[count++] = (PromptMatch){.index = i, .score = total, .section = PromptSecAll};
        }
    }
    gSortStore = s;
    qsort(out, (size_t)count, sizeof *out, cmpMatch);
    return count;
}

// --- Atomic File I/O ---
static bool ensureOrbitSupportDir(const char *home, char *dirOut, size_t size) {
    if (!home || !*home)
        return false;
    int n = snprintf(dirOut, size, "%s/Library/Application Support/" ORBIT_NAME, home);
    if (n < 0 || (size_t)n + 32 >= size)
        return false;
    if (mkdir(dirOut, 0700) && errno != EEXIST)
        return false;
    return true;
}

bool promptsStorePath(const char *home, char *out, size_t size) {
    char dir[PATH_MAX];
    if (!ensureOrbitSupportDir(home, dir, sizeof dir))
        return false;
    return snprintf(out, size, "%s/prompts.json", dir) < (int)size;
}

bool promptsDraftPath(const char *home, char *out, size_t size) {
    char dir[PATH_MAX];
    if (!ensureOrbitSupportDir(home, dir, sizeof dir))
        return false;
    return snprintf(out, size, "%s/prompts-draft.json", dir) < (int)size;
}

static bool atomicWriteFile(const char *dest, const char *bytes, size_t len) {
    if (!dest || !bytes)
        return false;
    char tmp[PATH_MAX];
    int n = snprintf(tmp, sizeof tmp, "%s.XXXXXX", dest);
    if (n <= 0 || (size_t)n >= sizeof tmp)
        return false;
    int fd = mkstemp(tmp);
    if (fd < 0)
        return false;
    fchmod(fd, 0600);
    size_t off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, bytes + off, len - off);
        if (w <= 0) {
            if (w < 0 && errno == EINTR)
                continue;
            ok = false;
            break;
        }
        off += (size_t)w;
    }
    if (ok && fsync(fd) != 0)
        ok = false;
    if (close(fd) != 0)
        ok = false;
    if (ok && rename(tmp, dest) == 0)
        return true;
    unlink(tmp);
    return false;
}

static char *readFileBounded(const char *path, size_t *outLen, bool *missingOut) {
    if (missingOut)
        *missingOut = false;
    if (outLen)
        *outLen = 0;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        if (missingOut && errno == ENOENT)
            *missingOut = true;
        return NULL;
    }
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > PromptMaxFileBytes) {
        close(fd);
        return NULL;
    }
    size_t len = (size_t)st.st_size;
    char *buf = malloc(len + 1);
    if (!buf) {
        close(fd);
        return NULL;
    }
    size_t total = 0;
    while (total < len) {
        ssize_t r = read(fd, buf + total, len - total);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            break;
        total += (size_t)r;
    }
    close(fd);
    if (total != len) {
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    if (outLen)
        *outLen = len;
    return buf;
}

// --- Minimal strict JSON parser ---
typedef struct {
    const char *p;
    const char *end;
    bool err;
    int depth;
} JParser;

static void jSkipWS(JParser *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r'))
        j->p++;
}

static int hexVal(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F')
        return 10 + (c - 'A');
    return -1;
}

static bool jParseHex4(JParser *j, uint32_t *out) {
    if (j->end - j->p < 4)
        return false;
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        int h = hexVal(j->p[i]);
        if (h < 0)
            return false;
        v = (v << 4) | (uint32_t)h;
    }
    j->p += 4;
    *out = v;
    return true;
}

static void bufAppendUtf8(PromptBuf *b, uint32_t cp) {
    char tmp[4];
    if (cp <= 0x7F) {
        tmp[0] = (char)cp;
        bufAppend(b, tmp, 1);
    } else if (cp <= 0x7FF) {
        tmp[0] = (char)(0xC0 | (cp >> 6));
        tmp[1] = (char)(0x80 | (cp & 0x3F));
        bufAppend(b, tmp, 2);
    } else if (cp <= 0xFFFF) {
        tmp[0] = (char)(0xE0 | (cp >> 12));
        tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[2] = (char)(0x80 | (cp & 0x3F));
        bufAppend(b, tmp, 3);
    } else if (cp <= 0x10FFFF) {
        tmp[0] = (char)(0xF0 | (cp >> 18));
        tmp[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[3] = (char)(0x80 | (cp & 0x3F));
        bufAppend(b, tmp, 4);
    }
}

static char *jParseString(JParser *j, size_t *outLen) {
    jSkipWS(j);
    if (j->p >= j->end || *j->p != '"') {
        j->err = true;
        return NULL;
    }
    j->p++;
    PromptBuf b = {0};
    while (j->p < j->end && *j->p != '"') {
        unsigned char c = (unsigned char)*j->p++;
        if (c == '\\') {
            if (j->p >= j->end) {
                j->err = true;
                break;
            }
            char e = *j->p++;
            switch (e) {
            case '"':
            case '\\':
            case '/':
                bufAppendChar(&b, e);
                break;
            case 'b':
                bufAppendChar(&b, '\b');
                break;
            case 'f':
                bufAppendChar(&b, '\f');
                break;
            case 'n':
                bufAppendChar(&b, '\n');
                break;
            case 'r':
                bufAppendChar(&b, '\r');
                break;
            case 't':
                bufAppendChar(&b, '\t');
                break;
            case 'u': {
                uint32_t cp = 0;
                if (!jParseHex4(j, &cp)) {
                    j->err = true;
                    break;
                }
                if (cp >= 0xD800 && cp <= 0xDBFF && j->end - j->p >= 6 && j->p[0] == '\\' && j->p[1] == 'u') {
                    j->p += 2;
                    uint32_t low = 0;
                    if (!jParseHex4(j, &low) || low < 0xDC00 || low > 0xDFFF) {
                        j->err = true;
                        break;
                    }
                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                }
                bufAppendUtf8(&b, cp);
                break;
            }
            default:
                j->err = true;
                break;
            }
        } else if (c < 0x20) {
            j->err = true;
            break;
        } else {
            bufAppendChar(&b, (char)c);
        }
        if (j->err || b.oom)
            break;
    }
    if (j->err || b.oom || j->p >= j->end || *j->p != '"') {
        j->err = true;
        free(b.data);
        return NULL;
    }
    j->p++;
    if (!bufReserve(&b, 0)) {
        free(b.data);
        return NULL;
    }
    b.data[b.len] = '\0';
    if (outLen)
        *outLen = b.len;
    return b.data;
}

static bool jMatch(JParser *j, const char *lit) {
    size_t n = strlen(lit);
    if ((size_t)(j->end - j->p) < n || memcmp(j->p, lit, n))
        return false;
    j->p += n;
    return true;
}

static bool jParseInt64(JParser *j, int64_t *out) {
    jSkipWS(j);
    if (j->p >= j->end) {
        j->err = true;
        return false;
    }
    bool neg = false;
    if (*j->p == '-') {
        neg = true;
        j->p++;
    }
    if (j->p >= j->end || !isdigit((unsigned char)*j->p)) {
        j->err = true;
        return false;
    }
    uint64_t val = 0;
    while (j->p < j->end && isdigit((unsigned char)*j->p)) {
        val = val * 10 + (uint64_t)(*j->p - '0');
        j->p++;
    }
    if (j->p < j->end && (*j->p == '.' || *j->p == 'e' || *j->p == 'E')) {
        while (j->p < j->end && (isdigit((unsigned char)*j->p) || *j->p == '.' || *j->p == 'e' || *j->p == 'E' ||
                                 *j->p == '+' || *j->p == '-'))
            j->p++;
    }
    *out = neg ? -(int64_t)val : (int64_t)val;
    return true;
}

static bool jParseBool(JParser *j, bool *out) {
    jSkipWS(j);
    if (jMatch(j, "true")) {
        *out = true;
        return true;
    }
    if (jMatch(j, "false")) {
        *out = false;
        return true;
    }
    j->err = true;
    return false;
}

static void jSkipValue(JParser *j) {
    jSkipWS(j);
    if (j->err || j->p >= j->end || ++j->depth > 32) {
        j->err = true;
        return;
    }
    char c = *j->p;
    if (c == '"') {
        free(jParseString(j, NULL));
    } else if (c == 't') {
        if (!jMatch(j, "true"))
            j->err = true;
    } else if (c == 'f') {
        if (!jMatch(j, "false"))
            j->err = true;
    } else if (c == 'n') {
        if (!jMatch(j, "null"))
            j->err = true;
    } else if (c == '-' || isdigit((unsigned char)c)) {
        int64_t dummy;
        jParseInt64(j, &dummy);
    } else if (c == '[') {
        j->p++;
        jSkipWS(j);
        if (j->p < j->end && *j->p == ']') {
            j->p++;
        } else {
            while (!j->err) {
                jSkipValue(j);
                jSkipWS(j);
                if (j->p < j->end && *j->p == ',') {
                    j->p++;
                    continue;
                }
                if (j->p < j->end && *j->p == ']') {
                    j->p++;
                    break;
                }
                j->err = true;
                break;
            }
        }
    } else if (c == '{') {
        j->p++;
        jSkipWS(j);
        if (j->p < j->end && *j->p == '}') {
            j->p++;
        } else {
            while (!j->err) {
                free(jParseString(j, NULL));
                jSkipWS(j);
                if (j->p >= j->end || *j->p != ':') {
                    j->err = true;
                    break;
                }
                j->p++;
                jSkipValue(j);
                jSkipWS(j);
                if (j->p < j->end && *j->p == ',') {
                    j->p++;
                    continue;
                }
                if (j->p < j->end && *j->p == '}') {
                    j->p++;
                    break;
                }
                j->err = true;
                break;
            }
        }
    } else {
        j->err = true;
    }
    j->depth--;
}

static void writeRule(PromptBuf *b, const TriggerRule *rule) {
    if (rule->keys[0] || rule->apps[0] || rule->excluded[0] || rule->flags) {
        bufAppendStr(b, ",\"triggers\":");
        bufAppendJSONStr(b, rule->keys, strlen(rule->keys));
        bufAppendStr(b, ",\"apps\":");
        bufAppendJSONStr(b, rule->apps, strlen(rule->apps));
        bufAppendStr(b, ",\"excluded\":");
        bufAppendJSONStr(b, rule->excluded, strlen(rule->excluded));
        char flags[48];
        snprintf(flags, sizeof flags, ",\"triggerFlags\":%u", rule->flags);
        bufAppendStr(b, flags);
    }
}
static bool readRule(JParser *j, const char *key, TriggerRule *rule) {
    if (!strcmp(key, "triggerFlags")) {
        int64_t flags = 0;
        if (!jParseInt64(j, &flags) || flags < 0 || flags > 15)
            j->err = true;
        rule->flags = (unsigned)flags;
    } else if (!strcmp(key, "triggers") || !strcmp(key, "apps") || !strcmp(key, "excluded")) {
        char *field = !strcmp(key, "triggers") ? rule->keys : !strcmp(key, "apps") ? rule->apps : rule->excluded;
        char *v = jParseString(j, NULL);
        if (!v || strlcpy(field, v, sizeof rule->keys) >= sizeof rule->keys)
            j->err = true;
        free(v);
    } else
        return false;
    return true;
}

static char *serializeStoreJSON(const PromptStore *s, int singleIndex, size_t *outLen) {
    PromptBuf b = {0};
    bufAppendStr(&b, "{\n  \"version\": 1,\n");
    if (singleIndex < 0) {
        char seqBuf[48];
        snprintf(seqBuf, sizeof seqBuf, "  \"seq\": %llu,\n", (unsigned long long)s->seq);
        bufAppendStr(&b, seqBuf);
    }
    bufAppendStr(&b, "  \"folders\": [");
    int fCount = 0;
    for (int i = 0; i < s->folderCount; i++) {
        if (singleIndex >= 0 && strcmp(s->folders[i].id, s->items[singleIndex].folderId))
            continue;
        if (fCount++)
            bufAppendChar(&b, ',');
        bufAppendStr(&b, "\n    {\"id\": ");
        bufAppendJSONStr(&b, s->folders[i].id, strlen(s->folders[i].id));
        bufAppendStr(&b, ", \"name\": ");
        bufAppendJSONStr(&b, s->folders[i].name, strlen(s->folders[i].name));
        bufAppendChar(&b, '}');
    }
    if (fCount)
        bufAppendStr(&b, "\n  ");
    bufAppendStr(&b, "],\n  \"prompts\": [");
    int start = singleIndex >= 0 ? singleIndex : 0;
    int end = singleIndex >= 0 ? singleIndex + 1 : s->count;
    int pCount = 0;
    for (int i = start; i < end; i++) {
        const PromptItem *it = &s->items[i];
        if (pCount++)
            bufAppendChar(&b, ',');
        bufAppendStr(&b, "\n    {\n      \"id\": ");
        bufAppendJSONStr(&b, it->id, strlen(it->id));
        bufAppendStr(&b, ",\n      \"title\": ");
        bufAppendJSONStr(&b, it->title, strlen(it->title));
        bufAppendStr(&b, ",\n      \"folderId\": ");
        bufAppendJSONStr(&b, it->folderId, strlen(it->folderId));
        bufAppendStr(&b, ",\n      \"folder\": ");
        const char *fname = promptsFolderName(s, it->folderId);
        bufAppendJSONStr(&b, fname, strlen(fname));
        bufAppendStr(&b, ",\n      \"icon\": ");
        bufAppendJSONStr(&b, it->icon, strlen(it->icon));
        bufAppendStr(&b, ",\n      \"content\": ");
        bufAppendJSONStr(&b, it->content ? it->content : "", it->contentLen);
        writeRule(&b, &it->trigger);
        if (it->isSnippet)
            bufAppendStr(&b, ",\n      \"isSnippet\": true");
        bufAppendStr(&b, ",\n      \"pinned\": ");
        bufAppendStr(&b, it->pinned ? "true" : "false");
        char meta[192];
        snprintf(meta, sizeof meta,
                 ",\n      \"createdAt\": %lld,\n      \"updatedAt\": %lld,\n      \"lastUsedAt\": %lld,\n      "
                 "\"useCount\": %u\n    }",
                 (long long)it->createdAt, (long long)it->updatedAt, (long long)it->lastUsedAt, it->useCount);
        bufAppendStr(&b, meta);
    }
    if (pCount)
        bufAppendStr(&b, "\n  ");
    bufAppendStr(&b, "]\n}\n");
    if (b.oom || !b.data) {
        free(b.data);
        if (outLen)
            *outLen = 0;
        return NULL;
    }
    if (outLen)
        *outLen = b.len;
    return b.data;
}

static void parseFolderObject(JParser *j, PromptStore *s, bool importMode, char oldIds[][PromptIdLen],
                              char newIds[][PromptIdLen], int *idMapCount, int idMapCap) {
    char id[PromptIdLen] = {0};
    char name[PromptFolderNameMax] = {0};
    jSkipWS(j);
    if (j->p >= j->end || *j->p != '{') {
        j->err = true;
        return;
    }
    j->p++;
    jSkipWS(j);
    if (j->p < j->end && *j->p == '}') {
        j->p++;
        return;
    }
    while (!j->err) {
        char *key = jParseString(j, NULL);
        if (!key)
            return;
        jSkipWS(j);
        if (j->p >= j->end || *j->p != ':') {
            free(key);
            j->err = true;
            return;
        }
        j->p++;
        if (!strcmp(key, "id")) {
            char *v = jParseString(j, NULL);
            if (v) {
                strlcpy(id, v, sizeof id);
                free(v);
            }
        } else if (!strcmp(key, "name")) {
            char *v = jParseString(j, NULL);
            if (v) {
                copyTrimmed(name, sizeof name, v);
                free(v);
            }
        } else {
            jSkipValue(j);
        }
        free(key);
        jSkipWS(j);
        if (j->p < j->end && *j->p == ',') {
            j->p++;
            continue;
        }
        if (j->p < j->end && *j->p == '}') {
            j->p++;
            break;
        }
        j->err = true;
        return;
    }
    if (!name[0])
        return;
    if (importMode) {
        int fi = promptsCreateFolder(s, name);
        if (fi >= 0 && id[0] && idMapCount && *idMapCount < idMapCap) {
            strlcpy(oldIds[*idMapCount], id, PromptIdLen);
            strlcpy(newIds[*idMapCount], s->folders[fi].id, PromptIdLen);
            (*idMapCount)++;
        }
    } else if (s->folderCount < PromptMaxFolders) {
        int idx = s->folderCount++;
        if (id[0])
            strlcpy(s->folders[idx].id, id, PromptIdLen);
        else
            nextId(s, 'f', s->folders[idx].id);
        strlcpy(s->folders[idx].name, name, PromptFolderNameMax);
    }
}

static int parsePromptObject(JParser *j, PromptStore *s, bool importMode, char oldIds[][PromptIdLen],
                             char newIds[][PromptIdLen], int idMapCount, int64_t now) {
    char id[PromptIdLen] = {0};
    char title[PromptTitleMax] = {0};
    char folderId[PromptIdLen] = {0};
    char folderName[PromptFolderNameMax] = {0};
    char icon[PromptIconMax] = {0};
    char *content = NULL;
    size_t contentLen = 0;
    TriggerRule rule = {0};
    bool isSnippet = false;
    bool pinned = false;
    int64_t createdAt = now, updatedAt = now, lastUsedAt = 0, useCount = 0;

    jSkipWS(j);
    if (j->p >= j->end || *j->p != '{') {
        j->err = true;
        return 0;
    }
    j->p++;
    jSkipWS(j);
    if (j->p < j->end && *j->p == '}') {
        j->p++;
        return 0;
    }
    while (!j->err) {
        char *key = jParseString(j, NULL);
        if (!key) {
            free(content);
            return 0;
        }
        jSkipWS(j);
        if (j->p >= j->end || *j->p != ':') {
            free(key);
            free(content);
            j->err = true;
            return 0;
        }
        j->p++;
        if (!strcmp(key, "id")) {
            char *v = jParseString(j, NULL);
            if (v) {
                strlcpy(id, v, sizeof id);
                free(v);
            }
        } else if (!strcmp(key, "title") || !strcmp(key, "name")) {
            char *v = jParseString(j, NULL);
            if (v) {
                copyTrimmed(title, sizeof title, v);
                free(v);
            }
        } else if (!strcmp(key, "folderId")) {
            char *v = jParseString(j, NULL);
            if (v) {
                strlcpy(folderId, v, sizeof folderId);
                free(v);
            }
        } else if (!strcmp(key, "folder")) {
            char *v = jParseString(j, NULL);
            if (v) {
                copyTrimmed(folderName, sizeof folderName, v);
                free(v);
            }
        } else if (!strcmp(key, "icon")) {
            char *v = jParseString(j, NULL);
            if (v) {
                strlcpy(icon, v, sizeof icon);
                free(v);
            }
        } else if (!strcmp(key, "content") || !strcmp(key, "text") || !strcmp(key, "body")) {
            char *v = jParseString(j, &contentLen);
            if (v) {
                free(content);
                content = v;
            }
        } else if (readRule(j, key, &rule)) {
            // Trigger settings only become active on local load.
        } else if (!strcmp(key, "isSnippet")) {
            jParseBool(j, &isSnippet);
        } else if (!strcmp(key, "pinned")) {
            jParseBool(j, &pinned);
        } else if (!strcmp(key, "createdAt")) {
            jParseInt64(j, &createdAt);
        } else if (!strcmp(key, "updatedAt")) {
            jParseInt64(j, &updatedAt);
        } else if (!strcmp(key, "lastUsedAt")) {
            jParseInt64(j, &lastUsedAt);
        } else if (!strcmp(key, "useCount")) {
            jParseInt64(j, &useCount);
        } else {
            jSkipValue(j);
        }
        free(key);
        jSkipWS(j);
        if (j->p < j->end && *j->p == ',') {
            j->p++;
            continue;
        }
        if (j->p < j->end && *j->p == '}') {
            j->p++;
            break;
        }
        free(content);
        j->err = true;
        return 0;
    }
    if (!title[0] || s->count >= PromptMaxItems) {
        free(content);
        return 0;
    }
    char resolvedFolder[PromptIdLen] = {0};
    if (importMode) {
        if (folderName[0]) {
            int fi = promptsCreateFolder(s, folderName);
            if (fi >= 0)
                strlcpy(resolvedFolder, s->folders[fi].id, sizeof resolvedFolder);
        } else if (folderId[0]) {
            for (int k = 0; k < idMapCount; k++)
                if (!strcmp(oldIds[k], folderId)) {
                    strlcpy(resolvedFolder, newIds[k], sizeof resolvedFolder);
                    break;
                }
        }
        int idx = promptsCreateItem(s, title, resolvedFolder, content ? content : "", icon, pinned, now);
        if (idx >= 0) {
            s->items[idx].isSnippet = isSnippet;
            if (rule.keys[0]) {
                rule.flags |= TriggerOff;
                s->items[idx].trigger = rule;
            }
        }
        free(content);
        return idx >= 0 ? 1 : 0;
    }
    if (folderId[0] && promptsFindFolder(s, folderId) >= 0)
        strlcpy(resolvedFolder, folderId, sizeof resolvedFolder);
    size_t clampedLen = 0;
    char *copy = dupClamped(content ? content : "", content ? contentLen : 0, &clampedLen);
    free(content);
    if (!copy)
        return 0;
    int idx = s->count++;
    PromptItem *it = &s->items[idx];
    memset(it, 0, sizeof *it);
    if (id[0])
        strlcpy(it->id, id, sizeof it->id);
    else
        nextId(s, 'p', it->id);
    strlcpy(it->title, title, sizeof it->title);
    strlcpy(it->folderId, resolvedFolder, sizeof it->folderId);
    const char *sym = icon[0] ? icon : promptsSuggestIcon(it->title, promptsFolderName(s, it->folderId));
    strlcpy(it->icon, sym, sizeof it->icon);
    it->content = copy;
    it->contentLen = clampedLen;
    it->trigger = rule;
    it->isSnippet = isSnippet;
    it->pinned = pinned;
    it->createdAt = createdAt;
    it->updatedAt = updatedAt;
    it->lastUsedAt = lastUsedAt;
    it->useCount = useCount > 0 ? (uint32_t)useCount : 0;
    return 1;
}

static int parseStoreJSON(PromptStore *s, const char *data, size_t len, bool importMode, int64_t now) {
    JParser j = {.p = data, .end = data + len, .err = false, .depth = 0};
    char oldIds[PromptMaxFolders][PromptIdLen];
    char newIds[PromptMaxFolders][PromptIdLen];
    int idMapCount = 0;
    int imported = 0;
    PromptStore *tmp = importMode ? NULL : calloc(1, sizeof *tmp);
    if (!importMode && !tmp)
        return -1;
    PromptStore *target = importMode ? s : tmp;

    jSkipWS(&j);
    if (j.p < j.end && *j.p == '[') {
        // Bare JSON array of prompts (import convenience).
        j.p++;
        jSkipWS(&j);
        if (j.p < j.end && *j.p == ']') {
            j.p++;
        } else {
            while (!j.err) {
                imported += parsePromptObject(&j, target, importMode, oldIds, newIds, idMapCount, now);
                jSkipWS(&j);
                if (j.p < j.end && *j.p == ',') {
                    j.p++;
                    continue;
                }
                if (j.p < j.end && *j.p == ']') {
                    j.p++;
                    break;
                }
                j.err = true;
                break;
            }
        }
    } else if (j.p < j.end && *j.p == '{') {
        j.p++;
        jSkipWS(&j);
        if (j.p < j.end && *j.p == '}') {
            j.p++;
        } else {
            while (!j.err) {
                char *key = jParseString(&j, NULL);
                if (!key) {
                    j.err = true;
                    break;
                }
                jSkipWS(&j);
                if (j.p >= j.end || *j.p != ':') {
                    free(key);
                    j.err = true;
                    break;
                }
                j.p++;
                if (!strcmp(key, "seq")) {
                    int64_t seq = 0;
                    if (jParseInt64(&j, &seq) && !importMode && seq > 0)
                        target->seq = (uint64_t)seq;
                } else if (!strcmp(key, "folders")) {
                    jSkipWS(&j);
                    if (j.p < j.end && *j.p == '[') {
                        j.p++;
                        jSkipWS(&j);
                        if (j.p < j.end && *j.p == ']') {
                            j.p++;
                        } else {
                            while (!j.err) {
                                parseFolderObject(&j, target, importMode, oldIds, newIds, &idMapCount,
                                                  PromptMaxFolders);
                                jSkipWS(&j);
                                if (j.p < j.end && *j.p == ',') {
                                    j.p++;
                                    continue;
                                }
                                if (j.p < j.end && *j.p == ']') {
                                    j.p++;
                                    break;
                                }
                                j.err = true;
                                break;
                            }
                        }
                    } else {
                        j.err = true;
                    }
                } else if (!strcmp(key, "prompts")) {
                    jSkipWS(&j);
                    if (j.p < j.end && *j.p == '[') {
                        j.p++;
                        jSkipWS(&j);
                        if (j.p < j.end && *j.p == ']') {
                            j.p++;
                        } else {
                            while (!j.err) {
                                imported += parsePromptObject(&j, target, importMode, oldIds, newIds, idMapCount, now);
                                jSkipWS(&j);
                                if (j.p < j.end && *j.p == ',') {
                                    j.p++;
                                    continue;
                                }
                                if (j.p < j.end && *j.p == ']') {
                                    j.p++;
                                    break;
                                }
                                j.err = true;
                                break;
                            }
                        }
                    } else {
                        j.err = true;
                    }
                } else {
                    jSkipValue(&j);
                }
                free(key);
                jSkipWS(&j);
                if (j.p < j.end && *j.p == ',') {
                    j.p++;
                    continue;
                }
                if (j.p < j.end && *j.p == '}') {
                    j.p++;
                    break;
                }
                j.err = true;
                break;
            }
        }
    } else {
        j.err = true;
    }

    if (j.err) {
        if (!importMode) {
            promptsStoreFree(tmp);
            free(tmp);
        }
        return -1;
    }
    if (!importMode) {
        promptsStoreFree(s);
        s->folderCount = tmp->folderCount;
        if (tmp->folderCount > 0)
            memcpy(s->folders, tmp->folders, (size_t)tmp->folderCount * sizeof *s->folders);
        s->count = tmp->count;
        if (tmp->count > 0)
            memcpy(s->items, tmp->items, (size_t)tmp->count * sizeof *s->items);
        s->seq = tmp->seq;
        free(tmp);
        // Ensure sequence counter stays ahead of any loaded IDs.
        uint64_t minSeq = (uint64_t)(s->count + s->folderCount);
        if (s->seq < minSeq)
            s->seq = minSeq;
        return s->count;
    }
    return imported;
}

bool promptsStoreLoadFile(PromptStore *s, const char *path) {
    if (!s || !path)
        return false;
    bool missing = false;
    size_t len = 0;
    char *buf = readFileBounded(path, &len, &missing);
    if (!buf) {
        if (missing) {
            promptsStoreFree(s);
            return true;
        }
        return false;
    }
    int r = parseStoreJSON(s, buf, len, false, (int64_t)time(NULL));
    free(buf);
    return r >= 0;
}

bool promptsStoreSaveFile(const PromptStore *s, const char *path) {
    if (!s || !path)
        return false;
    size_t len = 0;
    char *json = serializeStoreJSON(s, -1, &len);
    if (!json)
        return false;
    bool ok = len <= PromptMaxFileBytes && atomicWriteFile(path, json, len);
    free(json);
    return ok;
}

bool promptsStoreLoad(PromptStore *s, const char *home) {
    char path[PATH_MAX];
    if (!promptsStorePath(home, path, sizeof path))
        return false;
    return promptsStoreLoadFile(s, path);
}

bool promptsStoreSave(const PromptStore *s, const char *home) {
    char path[PATH_MAX];
    if (!promptsStorePath(home, path, sizeof path))
        return false;
    return promptsStoreSaveFile(s, path);
}

// --- Draft persistence ---
bool promptsDraftSaveFile(const PromptDraft *d, const char *path) {
    if (!d || !path)
        return false;
    if (!d->active)
        return promptsDraftClearFile(path);
    PromptBuf b = {0};
    bufAppendStr(&b, "{\"targetId\":");
    bufAppendJSONStr(&b, d->targetId, strlen(d->targetId));
    bufAppendStr(&b, ",\"title\":");
    bufAppendJSONStr(&b, d->title, strlen(d->title));
    bufAppendStr(&b, ",\"folderId\":");
    bufAppendJSONStr(&b, d->folderId, strlen(d->folderId));
    bufAppendStr(&b, ",\"content\":");
    bufAppendJSONStr(&b, d->content ? d->content : "", d->contentLen);
    writeRule(&b, &d->trigger);
    if (d->isSnippet)
        bufAppendStr(&b, ",\"isSnippet\":true");
    char tail[64];
    snprintf(tail, sizeof tail, ",\"savedAt\":%lld}\n", (long long)d->savedAt);
    bufAppendStr(&b, tail);
    if (b.oom || !b.data) {
        free(b.data);
        return false;
    }
    bool ok = atomicWriteFile(path, b.data, b.len);
    free(b.data);
    return ok;
}

bool promptsDraftLoadFile(PromptDraft *d, const char *path) {
    if (!d || !path)
        return false;
    promptsDraftFree(d);
    bool missing = false;
    size_t len = 0;
    char *buf = readFileBounded(path, &len, &missing);
    if (!buf)
        return missing;
    JParser j = {.p = buf, .end = buf + len, .err = false, .depth = 0};
    jSkipWS(&j);
    if (j.p >= j.end || *j.p != '{') {
        free(buf);
        return false;
    }
    j.p++;
    jSkipWS(&j);
    while (!j.err && j.p < j.end && *j.p != '}') {
        char *key = jParseString(&j, NULL);
        if (!key)
            break;
        jSkipWS(&j);
        if (j.p >= j.end || *j.p != ':') {
            free(key);
            j.err = true;
            break;
        }
        j.p++;
        if (!strcmp(key, "targetId")) {
            char *v = jParseString(&j, NULL);
            if (v) {
                strlcpy(d->targetId, v, sizeof d->targetId);
                free(v);
            }
        } else if (!strcmp(key, "title")) {
            char *v = jParseString(&j, NULL);
            if (v) {
                strlcpy(d->title, v, sizeof d->title);
                free(v);
            }
        } else if (!strcmp(key, "folderId")) {
            char *v = jParseString(&j, NULL);
            if (v) {
                strlcpy(d->folderId, v, sizeof d->folderId);
                free(v);
            }
        } else if (!strcmp(key, "content")) {
            size_t cl = 0;
            char *v = jParseString(&j, &cl);
            if (v) {
                free(d->content);
                d->content = v;
                d->contentLen = cl;
            }
        } else if (readRule(&j, key, &d->trigger)) {
            // Restored when the editor reopens.
        } else if (!strcmp(key, "isSnippet")) {
            jParseBool(&j, &d->isSnippet);
        } else if (!strcmp(key, "savedAt")) {
            jParseInt64(&j, &d->savedAt);
        } else {
            jSkipValue(&j);
        }
        free(key);
        jSkipWS(&j);
        if (j.p < j.end && *j.p == ',') {
            j.p++;
            continue;
        }
        if (j.p < j.end && *j.p == '}')
            break;
        j.err = true;
        break;
    }
    free(buf);
    if (j.err) {
        promptsDraftFree(d);
        return false;
    }
    d->active = true;
    return true;
}

bool promptsDraftClearFile(const char *path) {
    if (!path)
        return false;
    return unlink(path) == 0 || errno == ENOENT;
}

bool promptsDraftLoad(PromptDraft *d, const char *home) {
    char path[PATH_MAX];
    if (!promptsDraftPath(home, path, sizeof path))
        return false;
    return promptsDraftLoadFile(d, path);
}

bool promptsDraftSave(const PromptDraft *d, const char *home) {
    char path[PATH_MAX];
    if (!promptsDraftPath(home, path, sizeof path))
        return false;
    return promptsDraftSaveFile(d, path);
}

bool promptsDraftClear(const char *home) {
    char path[PATH_MAX];
    if (!promptsDraftPath(home, path, sizeof path))
        return false;
    return promptsDraftClearFile(path);
}

// --- Import / Export ---
PromptFormat promptsFormatForPath(const char *path) {
    if (!path)
        return PromptFormatJSON;
    const char *dot = strrchr(path, '.');
    if (!dot)
        return PromptFormatText;
    if (!strcasecmp(dot, ".json"))
        return PromptFormatJSON;
    if (!strcasecmp(dot, ".md") || !strcasecmp(dot, ".markdown"))
        return PromptFormatMarkdown;
    return PromptFormatText;
}

char *promptsExportStore(const PromptStore *s, PromptFormat fmt, int singleIndex, size_t *outLen) {
    if (!s || (singleIndex >= s->count))
        return NULL;
    if (fmt == PromptFormatJSON)
        return serializeStoreJSON(s, singleIndex, outLen);
    PromptBuf b = {0};
    int start = singleIndex >= 0 ? singleIndex : 0;
    int end = singleIndex >= 0 ? singleIndex + 1 : s->count;
    for (int i = start; i < end; i++) {
        const PromptItem *it = &s->items[i];
        const char *fname = promptsFolderName(s, it->folderId);
        if (i > start)
            bufAppendStr(&b, "\n---\n\n");
        if (fmt == PromptFormatMarkdown) {
            bufAppendStr(&b, "## ");
            bufAppendStr(&b, it->title);
            bufAppendChar(&b, '\n');
            if (fname[0]) {
                bufAppendStr(&b, "Folder: ");
                bufAppendStr(&b, fname);
                bufAppendChar(&b, '\n');
            }
            if (it->pinned)
                bufAppendStr(&b, "Pinned: true\n");
            bufAppendChar(&b, '\n');
            if (it->content && it->contentLen)
                bufAppend(&b, it->content, it->contentLen);
            bufAppendChar(&b, '\n');
        } else {
            bufAppendStr(&b, it->title);
            if (fname[0]) {
                bufAppendStr(&b, " [");
                bufAppendStr(&b, fname);
                bufAppendChar(&b, ']');
            }
            bufAppendStr(&b, "\n\n");
            if (it->content && it->contentLen)
                bufAppend(&b, it->content, it->contentLen);
            bufAppendChar(&b, '\n');
        }
    }
    if (!bufReserve(&b, 0)) {
        free(b.data);
        if (outLen)
            *outLen = 0;
        return NULL;
    }
    b.data[b.len] = '\0';
    if (outLen)
        *outLen = b.len;
    return b.data;
}

static int importMarkdownOrText(PromptStore *s, const char *data, size_t len, bool isMarkdown,
                                const char *fallbackTitle, int64_t now) {
    char *copy = malloc(len + 1);
    if (!copy)
        return -1;
    memcpy(copy, data, len);
    copy[len] = '\0';
    int imported = 0;
    const char *p = copy;
    const char *end = copy + len;

    bool hasHeadings = false;
    if (isMarkdown) {
        for (const char *scan = copy; scan < end;) {
            if ((scan == copy || scan[-1] == '\n') && !strncmp(scan, "## ", 3)) {
                hasHeadings = true;
                break;
            }
            const char *nl = memchr(scan, '\n', (size_t)(end - scan));
            if (!nl)
                break;
            scan = nl + 1;
        }
    }

    if (hasHeadings) {
        while (p < end) {
            // Skip until "## "
            while (p < end && !((p == copy || p[-1] == '\n') && !strncmp(p, "## ", 3))) {
                const char *nl = memchr(p, '\n', (size_t)(end - p));
                if (!nl) {
                    p = end;
                    break;
                }
                p = nl + 1;
            }
            if (p >= end)
                break;
            p += 3;
            const char *titleEnd = memchr(p, '\n', (size_t)(end - p));
            if (!titleEnd)
                titleEnd = end;
            char title[PromptTitleMax];
            size_t tlen = (size_t)(titleEnd - p);
            if (tlen > 0 && p[tlen - 1] == '\r')
                tlen--;
            size_t keep = promptsUtf8Trim(p, tlen, sizeof title - 1);
            memcpy(title, p, keep);
            title[keep] = '\0';
            copyTrimmed(title, sizeof title, title);
            p = titleEnd < end ? titleEnd + 1 : end;

            // Optional Folder: / Pinned: header lines.
            char folderId[PromptIdLen] = {0};
            bool pinned = false;
            while (p < end) {
                const char *lineEnd = memchr(p, '\n', (size_t)(end - p));
                if (!lineEnd)
                    lineEnd = end;
                size_t llen = (size_t)(lineEnd - p);
                if (llen > 0 && p[llen - 1] == '\r')
                    llen--;
                if (llen == 0) {
                    p = lineEnd < end ? lineEnd + 1 : end;
                    break;
                }
                if (llen > 8 && !strncasecmp(p, "Folder: ", 8)) {
                    char fname[PromptFolderNameMax];
                    size_t fk = promptsUtf8Trim(p + 8, llen - 8, sizeof fname - 1);
                    memcpy(fname, p + 8, fk);
                    fname[fk] = '\0';
                    int fi = promptsCreateFolder(s, fname);
                    if (fi >= 0)
                        strlcpy(folderId, s->folders[fi].id, sizeof folderId);
                    p = lineEnd < end ? lineEnd + 1 : end;
                } else if (llen >= 8 && !strncasecmp(p, "Pinned: ", 8)) {
                    pinned = (llen >= 12 && !strncasecmp(p + 8, "true", 4));
                    p = lineEnd < end ? lineEnd + 1 : end;
                } else {
                    break;
                }
            }
            const char *bodyStart = p;
            const char *bodyEnd = end;
            while (p < end) {
                const char *lineEnd = memchr(p, '\n', (size_t)(end - p));
                if (!lineEnd)
                    lineEnd = end;
                size_t llen = (size_t)(lineEnd - p);
                if (llen > 0 && p[llen - 1] == '\r')
                    llen--;
                if (!strncmp(p, "## ", 3) || (llen == 3 && !memcmp(p, "---", 3))) {
                    bodyEnd = p;
                    if (llen == 3 && !memcmp(p, "---", 3))
                        p = lineEnd < end ? lineEnd + 1 : end;
                    break;
                }
                p = lineEnd < end ? lineEnd + 1 : end;
            }
            while (bodyEnd > bodyStart && (bodyEnd[-1] == '\n' || bodyEnd[-1] == '\r'))
                bodyEnd--;
            size_t blen = (size_t)(bodyEnd - bodyStart);
            char *body = dupClamped(bodyStart, blen, NULL);
            if (body && title[0] && promptsCreateItem(s, title, folderId, body, NULL, pinned, now) >= 0)
                imported++;
            free(body);
        }
    } else {
        // Split plain text / heading-less markdown on standalone "---" separator lines.
        int part = 0;
        while (p < end) {
            const char *blockStart = p;
            const char *blockEnd = end;
            while (p < end) {
                const char *lineEnd = memchr(p, '\n', (size_t)(end - p));
                if (!lineEnd)
                    lineEnd = end;
                size_t llen = (size_t)(lineEnd - p);
                if (llen > 0 && p[llen - 1] == '\r')
                    llen--;
                if (llen == 3 && !memcmp(p, "---", 3)) {
                    blockEnd = p;
                    p = lineEnd < end ? lineEnd + 1 : end;
                    break;
                }
                p = lineEnd < end ? lineEnd + 1 : end;
            }
            while (blockStart < blockEnd &&
                   (*blockStart == '\n' || *blockStart == '\r' || *blockStart == ' ' || *blockStart == '\t'))
                blockStart++;
            while (blockEnd > blockStart && (blockEnd[-1] == '\n' || blockEnd[-1] == '\r'))
                blockEnd--;
            if (blockStart >= blockEnd)
                continue;
            part++;
            char title[PromptTitleMax];
            const char *body = blockStart;
            size_t bodyLen = (size_t)(blockEnd - blockStart);
            const char *nl = memchr(blockStart, '\n', bodyLen);
            if (nl && nl + 1 < blockEnd && (nl[1] == '\n' || (nl[1] == '\r' && nl + 2 < blockEnd && nl[2] == '\n'))) {
                size_t tlen = (size_t)(nl - blockStart);
                if (tlen > 0 && blockStart[tlen - 1] == '\r')
                    tlen--;
                size_t keep = promptsUtf8Trim(blockStart, tlen, sizeof title - 1);
                memcpy(title, blockStart, keep);
                title[keep] = '\0';
                copyTrimmed(title, sizeof title, title);
                body = nl + 1;
                while (body < blockEnd && (*body == '\n' || *body == '\r'))
                    body++;
                bodyLen = (size_t)(blockEnd - body);
            } else {
                const char *base = (fallbackTitle && fallbackTitle[0]) ? fallbackTitle : "Imported Prompt";
                if (part > 1)
                    snprintf(title, sizeof title, "%s %d", base, part);
                else
                    copyTrimmed(title, sizeof title, base);
            }
            char *bcopy = dupClamped(body, bodyLen, NULL);
            if (bcopy && title[0] && promptsCreateItem(s, title, "", bcopy, NULL, false, now) >= 0)
                imported++;
            free(bcopy);
        }
    }
    free(copy);
    return imported;
}

int promptsImportBuffer(PromptStore *s, const char *data, size_t len, PromptFormat fmt, const char *fallbackTitle,
                        int64_t now) {
    if (!s || !data || len == 0 || len > PromptMaxFileBytes)
        return -1;
    if (fmt == PromptFormatJSON)
        return parseStoreJSON(s, data, len, true, now);
    return importMarkdownOrText(s, data, len, fmt == PromptFormatMarkdown, fallbackTitle, now);
}

bool promptsExportFile(const PromptStore *s, const char *path, PromptFormat fmt, int singleIndex) {
    if (!s || !path)
        return false;
    size_t len = 0;
    char *buf = promptsExportStore(s, fmt, singleIndex, &len);
    if (!buf)
        return false;
    bool ok = atomicWriteFile(path, buf, len);
    free(buf);
    return ok;
}

int promptsImportFile(PromptStore *s, const char *path, PromptFormat fmt, int64_t now) {
    if (!s || !path)
        return -1;
    size_t len = 0;
    char *buf = readFileBounded(path, &len, NULL);
    if (!buf)
        return -1;
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char fallback[PromptTitleMax];
    strlcpy(fallback, base, sizeof fallback);
    char *dot = strrchr(fallback, '.');
    if (dot && dot != fallback)
        *dot = '\0';
    int count = promptsImportBuffer(s, buf, len, fmt, fallback, now);
    free(buf);
    return count;
}
