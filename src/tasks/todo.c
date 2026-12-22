#include "tasks/todo.h"
#include <CoreFoundation/CoreFoundation.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

bool todoDate(const char *s) {
    for (int i = 0; i < 10; i++)
        if (i == 4 || i == 7 ? s[i] != '-' : !isdigit((unsigned char)s[i]))
            return false;
    if (s[10] && !isspace((unsigned char)s[10]))
        return false;
    struct tm t = {.tm_isdst = -1};
    if (!strptime(s, "%Y-%m-%d", &t))
        return false;
    mktime(&t);
    char date[11];
    return strftime(date, sizeof date, "%Y-%m-%d", &t) && !strncmp(date, s, 10);
}
void todoDay(char out[11], int offset) {
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = 12;
    t.tm_mday += offset;
    t.tm_isdst = -1;
    mktime(&t);
    strftime(out, 11, "%Y-%m-%d", &t);
}
static const char *nextWord(const char *p) {
    p += strcspn(p, " \t");
    return p + strspn(p, " \t");
}
static Todo parse(const char *p) {
    Todo t = {.text = p, .done = !strncmp(p, "x ", 2)};
    if (*p == '(' && p[1] >= 'A' && p[1] <= 'Z' && p[2] == ')' && p[3] == ' ')
        t.priority = p[1];
    const char *prefix = p + (t.done ? 2 : t.priority ? 4 : 0);
    if (t.done && todoDate(prefix)) {
        memcpy(t.completed, prefix, 10);
        prefix = nextWord(prefix);
    }
    if (todoDate(prefix))
        memcpy(t.created, prefix, 10);
    for (; *p; p = nextWord(p))
        if (!strncmp(p, "due:", 4) && todoDate(p + 4)) {
            memcpy(t.due, p + 4, 10);
            break;
        }
    return t;
}
void todoFree(TodoFile *f) {
    free(f->raw);
    free(f->split);
    free(f->rows);
    free(f->results);
    *f = (TodoFile){0};
}
static char *readText(const char *path, bool *exists) {
    FILE *in = fopen(path, "rb");
    *exists = in != NULL;
    if (!in)
        return errno == ENOENT ? strdup("") : NULL;
    struct stat st;
    char *s = NULL;
    if (!fstat(fileno(in), &st) && S_ISREG(st.st_mode) && st.st_size >= 0 && st.st_size < INT_MAX) {
        size_t n = st.st_size;
        s = malloc(n + 1);
        if (s) {
            s[n] = 0;
            if (fread(s, 1, n, in) != n || getc(in) != EOF || ferror(in) || memchr(s, 0, n)) {
                free(s);
                s = NULL;
            }
        }
    }
    fclose(in);
    return s;
}
bool todoRead(const char *path, TodoFile *file) {
    TodoFile f = {0};
    f.raw = readText(path, &f.exists);
    if (!f.raw)
        return false;
    CFStringRef valid = CFStringCreateWithCString(NULL, f.raw, kCFStringEncodingUTF8);
    if (!valid)
        goto fail;
    CFRelease(valid);
    size_t n = 1;
    for (char *p = f.raw; *p; p++)
        n += *p == '\n';
    f.split = strdup(f.raw);
    f.rows = calloc(n, sizeof(Todo));
    f.results = calloc(n, sizeof(Todo *));
    if (!f.split || !f.rows || !f.results)
        goto fail;
    char *cursor = f.split + (!strncmp(f.split, "\xef\xbb\xbf", 3) ? 3 : 0), *line;
    while ((line = strsep(&cursor, "\n"))) {
        size_t len = strlen(line);
        size_t start = line - f.split, end = start + len + (cursor != NULL);
        if (len && line[len - 1] == '\r')
            line[--len] = 0;
        if (!line[strspn(line, " \t")] || *line == '#')
            continue;
        Todo t = parse(line);
        t.start = start;
        t.end = end;
        f.rows[f.count++] = t;
    }
    todoFree(file);
    *file = f;
    return true;
fail:
    todoFree(&f);
    return false;
}
static int compare(const void *a, const void *b, bool due) {
    const Todo *x = *(Todo *const *)a, *y = *(Todo *const *)b;
    if (x->done != y->done)
        return x->done ? 1 : -1;
    int d = due ? strcmp(*x->due ? x->due : "~", *y->due ? y->due : "~")
                : (x->priority ? x->priority : 127) - (y->priority ? y->priority : 127);
    return d ? d : (x->start > y->start) - (x->start < y->start);
}
static bool matches(Todo *t, const char *q, const char *today, const char *tomorrow) {
    if (!strcasecmp(q, "done"))
        return t->done;
    if (!strcasecmp(q, "today"))
        return !strcmp(today, t->due);
    if (!strcasecmp(q, "tomorrow"))
        return !strcmp(tomorrow, t->due);
    if (!strcasecmp(q, "overdue"))
        return *t->due && strcmp(t->due, today) < 0 && !t->done;
    if (*q == '(' && strlen(q) == 3 && q[2] == ')')
        return t->priority == toupper((unsigned char)q[1]);
    if (*q == '+' || *q == '@') {
        size_t n = strlen(q);
        for (const char *p = t->text; *p; p = nextWord(p))
            if (!strncmp(p, q, n) && (!p[n] || isspace((unsigned char)p[n])))
                return true;
        return false;
    }
    return strcasestr(t->text, q) != NULL;
}
void todoFilter(TodoFile *f, const char *query, bool byDate) {
    char today[11], tomorrow[11];
    todoDay(today, 0);
    todoDay(tomorrow, 1);
    size_t n = f->count;
    for (size_t i = 0; i < n; i++)
        f->results[i] = f->rows + i;
    char *buf = strdup(query), *cursor = buf, *q;
    while ((q = strsep(&cursor, " \t"))) {
        if (!*q)
            continue;
        size_t keep = 0;
        for (size_t i = 0; i < n; i++)
            if (matches(f->results[i], q, today, tomorrow))
                f->results[keep++] = f->results[i];
        n = keep;
    }
    free(buf);
    qsort_b(f->results, n, sizeof(Todo *), ^int(const void *a, const void *b) {
      return compare(a, b, byDate);
    });
    f->active = 0;
    while (f->active < n && !f->results[f->active]->done)
        f->active++;
    f->completed = n - f->active;
}
// Display only. Keep the underlying UTF-8 line intact for editing and persistence.
char *todoCompletedLabel(const Todo *t) {
    const char *start = t->text + 2;
    if (todoDate(start))
        start = nextWord(start);
    if (todoDate(start))
        start = nextWord(start);
    char *out = malloc(strlen(start) + 1);
    if (!out)
        return NULL;
    size_t used = 0;
    for (const char *word = start; *word; word = nextWord(word)) {
        size_t n = strcspn(word, " \t");
        const char *colon = memchr(word, ':', n);
        if (colon && colon > word && isalpha((unsigned char)*word) && colon + 1 < word + n && colon[1] != '/' &&
            !memchr(colon + 1, ':', word + n - colon - 1))
            continue;
        if (word == start && n == 3 && word[0] == '(' && word[2] == ')' && isupper((unsigned char)word[1]))
            continue;
        if (!n)
            continue;
        if (used)
            out[used++] = ' ';
        memcpy(out + used, word, n);
        used += n;
    }
    out[used] = 0;
    return out;
}
char *todoToggle(const Todo *t) {
    char *out = NULL, day[11];
    todoDay(day, 0);
    if (!t->done) {
        if (t->priority)
            asprintf(&out, "x %s %s pri:%c", day, t->text + 4, t->priority);
        else
            asprintf(&out, "x %s %s", day, t->text);
    } else {
        const char *base = t->text + 2;
        if (todoDate(base))
            base = nextWord(base);
        const char *pri = NULL;
        for (const char *p = base; *p; p = nextWord(p))
            if (!strncmp(p, "pri:", 4) && p[4] >= 'A' && p[4] <= 'Z' && (!p[5] || p[5] == ' '))
                pri = p;
        if (pri)
            asprintf(&out, "(%c) %.*s%s", pri[4], (int)(pri - base - (pri > base && !pri[5])), base, nextWord(pri));
        else
            out = strdup(base);
    }
    return out;
}
char *todoChange(const TodoFile *f, const Todo *row, const char *replacement, bool archive) {
    char *out = NULL;
    size_t size = 0, offset = 0;
    FILE *stream = open_memstream(&out, &size);
    if (!stream)
        return NULL;
    for (size_t i = 0; i < f->count; i++) {
        Todo *t = f->rows + i;
        if (archive ? !t->done : t != row)
            continue;
        fwrite(f->raw + offset, 1, t->start - offset, stream);
        if (replacement) {
            fputs(replacement, stream);
            offset = t->start + strlen(t->text);
        } else
            offset = t->end;
    }
    fputs(f->raw + offset, stream);
    if (!row && !archive && replacement) {
        const char *nl = strstr(f->raw, "\r\n") ? "\r\n" : "\n";
        if (*f->raw && f->raw[strlen(f->raw) - 1] != '\n')
            fputs(nl, stream);
        fputs(replacement, stream);
        fputs(nl, stream);
    }
    bool failed = ferror(stream);
    if (fclose(stream) || failed) {
        free(out);
        return NULL;
    }
    return out;
}
static bool unchanged(const char *path, const TodoFile *f) {
    bool exists;
    char *s = readText(path, &exists);
    bool ok = s && exists == f->exists && !strcmp(s, f->raw);
    free(s);
    return ok;
}
bool todoWrite(const char *path, const TodoFile *f, const char *next) {
    char tmp[PATH_MAX];
    if (!next || !f->raw || snprintf(tmp, sizeof tmp, "%s.XXXXXX", path) >= (int)sizeof tmp)
        return false;
    int fd = mkstemp(tmp);
    if (fd < 0)
        return false;
    size_t len = strlen(next);
    bool ok = write(fd, next, len) == (ssize_t)len && !fsync(fd);
    if (close(fd) || !ok || !unchanged(path, f))
        goto fail;
    if (!f->exists) {
        if (!renamex_np(tmp, path, RENAME_EXCL))
            return true;
        goto fail;
    }
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode) || renamex_np(tmp, path, RENAME_SWAP))
        goto fail;
    // Inspect the displaced inode too, closing the gap between validation and publication.
    if (!unchanged(tmp, f)) {
        TodoFile published = {.raw = (char *)next, .exists = true};
        if (unchanged(path, &published))
            renamex_np(tmp, path, RENAME_SWAP);
        fprintf(stderr, "Tasks conflict. Retained alternate version at %s\n", tmp);
        return false;
    }
    unlink(tmp);
    return true;
fail:
    unlink(tmp);
    return false;
}
bool todoArchive(const char *path, const TodoFile *f) {
    char dest[PATH_MAX];
    if (strlcpy(dest, path, sizeof dest) >= sizeof dest)
        return false;
    char *slash = strrchr(dest, '/');
    if (!slash)
        return false;
    slash[1] = 0;
    if (strlcat(dest, "done.txt", sizeof dest) >= sizeof dest || !strcasecmp(path, dest))
        return false;
    TodoFile done = {0};
    if (!todoRead(dest, &done))
        return false;
    char *lines = NULL;
    size_t size = 0;
    FILE *s = open_memstream(&lines, &size);
    bool ok = false;
    if (s) {
        bool any = false;
        for (size_t i = 0; i < f->count; i++)
            if (f->rows[i].done) {
                if (any)
                    fputc('\n', s);
                fputs(f->rows[i].text, s);
                any = true;
            }
        bool failed = ferror(s);
        if (!fclose(s) && !failed && any) {
            char *append = todoChange(&done, NULL, lines, false), *keep = todoChange(f, NULL, NULL, true);
            TodoFile published = {.raw = append, .exists = true};
            ok = keep && unchanged(path, f) && todoWrite(dest, &done, append) && unchanged(dest, &published) &&
                 todoWrite(path, f, keep);
            free(append);
            free(keep);
        }
    }
    free(lines);
    todoFree(&done);
    return ok;
}
