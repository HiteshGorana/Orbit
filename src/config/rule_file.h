#pragma once
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

// Accept ordinary single-line rule fields. Leave comments and all other
// tables intact. Refuse ambiguous input instead of guessing at TOML boundaries.
static bool copyWithoutRules(FILE *src, FILE *out, int expected) {
    char *line = NULL;
    size_t cap = 0;
    bool inside = false, ok = true, needsNewline = false;
    int headers = 0;
    ssize_t n;
    while ((n = getline(&line, &cap, src)) >= 0) {
        if (strlen(line) != (size_t)n) {
            ok = false;
            break;
        }
        char *p = line + strspn(line, " \t");
        if (*p == '[')
            inside = false;
        if (!strncmp(p, "[[window-rule]]", 15)) {
            inside = true;
            headers++;
            p += 15;
        } else if (inside && *p && !strchr("#\r\n", *p)) {
            char *eq = strchr(p, '=');
            if (!eq) {
                ok = false;
                break;
            }
            p = eq + 1;
            p += strspn(p, " \t");
            if (*p == '"' || *p == '\'') {
                char quote = *p++;
                while (*p && *p != quote) {
                    if (quote == '"' && *p == '\\' && p[1])
                        p++;
                    p++;
                }
                if (!*p) {
                    ok = false;
                    break;
                }
                p++;
            } else
                p += strcspn(p, " \t\r\n#");
        } else {
            fputs(line, out);
            needsNewline = n && line[n - 1] != '\n';
            continue;
        }
        p += strspn(p, " \t");
        if (*p == '#') {
            fputs(p, out);
            needsNewline = line[n - 1] != '\n';
        } else if (*p && !strchr("\r\n", *p)) {
            ok = false;
            break;
        }
    }
    if (needsNewline)
        fputc('\n', out);
    free(line);
    return ok && feof(src) && !ferror(src) && headers == expected;
}
static void ruleField(FILE *out, const char *name, const char *value) {
    if (!*value)
        return;
    fprintf(out, "%s = \"", name);
    for (const unsigned char *s = (const unsigned char *)value; *s; s++) {
        if (*s < 32 || *s == 127)
            fprintf(out, "\\u%04x", *s);
        else {
            if (*s == '"' || *s == '\\')
                fputc('\\', out);
            fputc(*s, out);
        }
    }
    fputs("\"\n", out);
}
static bool sameRule(const WindowRule *a, const WindowRule *b) {
    return !strcmp(a->app, b->app) && !strcmp(a->workspace, b->workspace) && !strcmp(a->title, b->title) &&
           !strcmp(a->layout, b->layout) && a->disabled == b->disabled;
}
static bool sameRules(const Config *c, const WindowRule *rules, int count) {
    if (count != c->ruleCount)
        return false;
    for (int i = 0; i < count; i++)
        if (!sameRule(&c->rules[i], &rules[i]))
            return false;
    return true;
}
static bool unchangedFile(const char *file, const struct stat *original) {
    struct stat now;
    return !lstat(file, &now) && now.st_dev == original->st_dev && now.st_ino == original->st_ino &&
           now.st_size == original->st_size && now.st_mtimespec.tv_sec == original->st_mtimespec.tv_sec &&
           now.st_mtimespec.tv_nsec == original->st_mtimespec.tv_nsec;
}
const char *saveWindowRules(const char *file, Config *active, const WindowRule *rules, int count) {
    const char *io = "Couldn’t save the configuration. Check folder and file permissions.";
    const char *changed = "The rules changed on disk. Reload Orbit’s configuration before editing again.";
    const char *invalid = "Check the workspace name, layout and application, then try again.";
    if (count < 0 || count > 64)
        return "Orbit supports up to 64 rules.";
    char dir[PATH_MAX], temp[PATH_MAX];
    if (strlcpy(dir, file, sizeof dir) >= sizeof dir)
        return io;
    char *slash = strrchr(dir, '/');
    if (!slash)
        return io;
    *slash = 0;
    int error = mkpath_np(dir, 0700);
    if ((error && error != EEXIST) || snprintf(temp, sizeof temp, "%s/.orbit-rules.XXXXXX", dir) >= PATH_MAX)
        return io;
    struct stat original;
    bool exists = !lstat(file, &original);
    if (!exists && errno != ENOENT)
        return io;
    if (exists && (!S_ISREG(original.st_mode) || original.st_nlink != 1))
        return "This configuration is linked. Edit its rules in a text editor.";
    Config *parsed = calloc(1, sizeof *parsed);
    if (!parsed)
        return io;
    if (exists && !load(file, parsed)) {
        free(parsed);
        return "Correct the configuration file before saving rules.";
    }
    if ((exists && !sameRules(parsed, active->rules, active->ruleCount)) || (!exists && active->ruleCount)) {
        free(parsed);
        return changed;
    }
    int fd = mkstemp(temp);
    if (fd < 0) {
        free(parsed);
        return io;
    }
    FILE *out = fdopen(fd, "w");
    if (!out) {
        close(fd);
        unlink(temp);
        free(parsed);
        return io;
    }
    const char *failure = NULL;
    if (exists) {
        FILE *src = fopen(file, "r");
        if (!src)
            failure = io;
        else {
            if (!copyWithoutRules(src, out, active->ruleCount))
                failure = "Use [[window-rule]] with one field per line to edit rules here.";
            fclose(src);
        }
    } else
        fputs(starterConfig(), out);
    if (count && !exists)
        fputc('\n', out);
    for (int i = 0; i < count; i++) {
        const WindowRule *r = &rules[i];
        fputs("[[window-rule]]\n", out);
        ruleField(out, "app", r->app);
        ruleField(out, "title", r->title);
        ruleField(out, "workspace", r->workspace);
        ruleField(out, "layout", r->layout);
        if (r->disabled)
            fputs("enabled = false\n", out);
    }
    bool written = !ferror(out) && !fflush(out) && !fsync(fd);
    if (fclose(out) || !written)
        failure = io;
    if (!failure && (!load(temp, parsed) || !sameRules(parsed, rules, count)))
        failure = invalid;
    if (!failure && exists && !unchangedFile(file, &original))
        failure = changed;
    if (!failure && renamex_np(temp, file, exists ? 0 : RENAME_EXCL))
        failure = io;
    if (failure)
        unlink(temp);
    else {
        active->ruleCount = count;
        memcpy(active->rules, parsed->rules, sizeof active->rules);
    }
    free(parsed);
    return failure;
}
