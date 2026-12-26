#include "orbit.h"
#include "toml.h"
#include "config/defaults.h"
#include "config/shortcuts.h"
#include "config/rule_file.h"

Config cfg;

static bool legacyWorkspaceCommand(const char *cmd) {
    if (!strcmp(cmd, "workspace-back-and-forth") || !strcmp(cmd, "workspace --wrap-around prev") ||
        !strcmp(cmd, "workspace --wrap-around next") || !strcmp(cmd, "move-workspace-to-monitor --wrap-around next"))
        return true;
    char a[64], b[64], extra;
    if (sscanf(cmd, "%63s %63s %c", a, b, &extra) == 2 && strlen(cmd) == strlen(a) + strlen(b) + 1 &&
        cmd[strlen(a)] == ' ' && (!strcmp(a, "workspace") || !strcmp(a, "move-node-to-workspace")))
        return *b != '-' && strlen(b) < 32;
    return false;
}

bool valid(const Config *c, const char *cmd) {
    const char *fixed[] = {"focus last",
                           "master rotate",
                           "master promote",
                           "scroll toggle",
                           "scroll smart",
                           "scroll center",
                           "scroll off",
                           "scroll width 33",
                           "scroll width 50",
                           "scroll width 60",
                           "scroll width 75",
                           "scroll width 100",
                           "fullscreen",
                           "undo",
                           "redo",
                           "fullscreen on",
                           "fullscreen off",
                           "fullscreen --no-outer-gaps",
                           "split horizontal",
                           "split vertical",
                           "split opposite",
                           "layout horizontal",
                           "layout vertical",
                           "layout tiles",
                           "layout accordion",
                           "layout floating",
                           "layout tiling",
                           "layout h_tiles",
                           "layout v_tiles",
                           "layout h_accordion",
                           "layout v_accordion",
                           "balance-sizes",
                           "layout tiles horizontal vertical",
                           "layout accordion horizontal vertical",
                           "layout floating tiling",
                           "flatten-workspace-tree",
                           "close-all-windows-but-current",
                           "reload-config",
                           "prompt-manager",
                           "tasks",
                           "window-layout",
                           NULL};
    for (int i = 0; fixed[i]; i++)
        if (!strcmp(cmd, fixed[i]))
            return true;
    if (!strncmp(cmd, "swap ", 5)) {
        const char *arg = cmd + 5;
        bool wrap = false, focus = false;
        while (!strncmp(arg, "--", 2)) {
            if (!wrap && !strncmp(arg, "--wrap-around ", 14)) {
                wrap = true;
                arg += 14;
            } else if (!focus && !strncmp(arg, "--swap-focus ", 13)) {
                focus = true;
                arg += 13;
            } else
                return false;
        }
        return !strcmp(arg, "dfs-prev") || !strcmp(arg, "dfs-next") || !strcmp(arg, "left") || !strcmp(arg, "right") ||
               !strcmp(arg, "up") || !strcmp(arg, "down");
    }
    char a[64], b[64], extra;
    if (sscanf(cmd, "%63s %63s %c", a, b, &extra) == 2) {
        if (strlen(cmd) != strlen(a) + strlen(b) + 1 || cmd[strlen(a)] != ' ')
            return false;
        if (!strcmp(a, "mode")) {
            if (!strcmp(b, "main"))
                return true;
            for (int i = 0; i < c->count; i++)
                if (!strcmp(c->binds[i].mode, b))
                    return true;
        }
        if (!strcmp(a, "move") || !strcmp(a, "focus") || !strcmp(a, "join-with"))
            return !strcmp(b, "left") || !strcmp(b, "right") || !strcmp(b, "up") || !strcmp(b, "down");
    }
    if (!strncmp(cmd, "resize ", 7) && sscanf(cmd + 7, "%63s %63s %c", a, b, &extra) == 2 &&
        (!strcmp(a, "smart") || !strcmp(a, "width") || !strcmp(a, "height") || !strcmp(a, "smart-opposite")) &&
        strlen(cmd) == 8 + strlen(a) + strlen(b) && (*b == '+' || *b == '-')) {
        char *end;
        long v = strtol(b, &end, 10);
        return !*end && v && v >= -10000 && v <= 10000;
    }
    return false;
}

static bool take(toml_datum_t d, char *dest, size_t size) {
    if (!d.ok)
        return false;
    bool ok = *d.u.s && strlcpy(dest, d.u.s, size) < size;
    free(d.u.s);
    return ok;
}
static int number(toml_table_t *t, const char *key, int fallback) {
    if (!t || !toml_key_exists(t, key))
        return fallback;
    toml_datum_t d = toml_int_in(t, key);
    return d.ok && d.u.i >= 0 && d.u.i < 10000 ? (int)d.u.i : -1;
}
static bool windowOptions(toml_table_t *t, Config *c) {
    c->borderWidth = number(t, "focus-border-width", 0);
    if (c->borderWidth < 0 || c->borderWidth > 8) {
        fprintf(stderr, "focus-border-width must be between 0 and 8\n");
        return false;
    }
    toml_datum_t drag = toml_bool_in(t, "drag-tiles");
    if (!drag.ok && toml_key_exists(t, "drag-tiles")) {
        fprintf(stderr, "drag-tiles must be a boolean\n");
        return false;
    }
    c->dragTiles = !drag.ok || drag.u.b;
    toml_array_t *rules = toml_array_in(t, "window-rule");
    if (!rules) {
        if (toml_key_exists(t, "window-rule")) {
            fprintf(stderr, "window-rule must be an array of tables\n");
            return false;
        }
        return true;
    }
    int total = toml_array_nelem(rules);
    if (total > 64) {
        fprintf(stderr, "window-rule supports at most 64 entries\n");
        return false;
    }
    for (int i = 0; i < total; i++) {
        toml_table_t *table = toml_table_at(rules, i);
        WindowRule r = {0};
        if (!table || !take(toml_string_in(table, "app"), r.app, sizeof r.app)) {
            fprintf(stderr, "window-rule[%d] requires a non-empty app string\n", i);
            return false;
        }
        bool hadLegacyWorkspace = false;
        for (int j = 0;; j++) {
            const char *key = toml_key_in(table, j);
            if (!key)
                break;
            if (!strcmp(key, "app"))
                continue;
            if (!strcmp(key, "enabled")) {
                toml_datum_t value = toml_bool_in(table, key);
                if (!value.ok) {
                    fprintf(stderr, "window-rule[%d].enabled must be a boolean\n", i);
                    return false;
                }
                r.disabled = !value.u.b;
            } else if (!strcmp(key, "title")) {
                if (!take(toml_string_in(table, key), r.title, sizeof r.title)) {
                    fprintf(stderr, "window-rule[%d].title must be a valid string\n", i);
                    return false;
                }
            } else if (!strcmp(key, "layout")) {
                if (!take(toml_string_in(table, key), r.layout, sizeof r.layout) ||
                    (strcmp(r.layout, "floating") && strcmp(r.layout, "tiling"))) {
                    fprintf(stderr, "window-rule[%d].layout must be \"floating\" or \"tiling\"\n", i);
                    return false;
                }
            } else if (!strcmp(key, "workspace")) {
                char ignored[32];
                if (!take(toml_string_in(table, key), ignored, sizeof ignored) || ignored[0] == '-' ||
                    strpbrk(ignored, " \t\r\n")) {
                    fprintf(stderr, "window-rule[%d].workspace must be a valid workspace name\n", i);
                    return false;
                }
                hadLegacyWorkspace = true;
            } else {
                fprintf(stderr, "unknown window-rule key: %s\n", key);
                return false;
            }
        }
        if (!*r.layout) {
            if (hadLegacyWorkspace) {
                c->skippedRuleCount++;
                continue;
            }
            fprintf(stderr, "window-rule[%d] requires layout\n", i);
            return false;
        }
        c->rules[c->ruleCount++] = r;
    }
    return true;
}
static bool parse(toml_table_t *t, Config *c) {
    if (!windowOptions(t, c))
        return false;
    toml_datum_t flat = toml_bool_in(t, "enable-normalization-flatten-containers");
    toml_datum_t opposite = toml_bool_in(t, "enable-normalization-opposite-orientation-for-nested-containers");
    c->flatten = !flat.ok || flat.u.b;
    c->opposite = !opposite.ok || opposite.u.b;
    toml_table_t *g = toml_table_in(t, "gaps"), *in = g ? toml_table_in(g, "inner") : NULL,
                 *out = g ? toml_table_in(g, "outer") : NULL;
    c->x = number(in, "horizontal", 0);
    c->y = number(in, "vertical", 0);
    c->left = number(out, "left", 0);
    c->right = number(out, "right", 0);
    c->top = number(out, "top", 0);
    c->bottom = number(out, "bottom", 0);
    c->pad = number(t, "accordion-padding", 30);
    if ((c->x | c->y | c->left | c->right | c->top | c->bottom | c->pad) < 0)
        return false;
    toml_datum_t d = toml_string_in(t, "default-root-container-orientation");
    c->automatic = !d.ok || !strcmp(d.u.s, "auto");
    c->vertical = d.ok && !strcmp(d.u.s, "vertical");
    if (d.ok)
        free(d.u.s);
    d = toml_string_in(t, "default-root-container-layout");
    c->accordion = d.ok && !strcmp(d.u.s, "accordion");
    if (d.ok)
        free(d.u.s);
    toml_table_t *m = toml_table_in(t, "mode");
    if (!m || !toml_table_in(m, "main"))
        return false;
    bool mainMigrated = false;
    const char *name, *key;
    for (int i = 0; (name = toml_key_in(m, i)); i++) {
        toml_table_t *mt = toml_table_in(m, name), *bt = mt ? toml_table_in(mt, "binding") : NULL;
        if (!bt)
            return false;
        if (!strcmp(name, "main") && !toml_key_in(bt, 0)) {
            fprintf(stderr, "Expected at least one shortcut in [mode.main.binding]\n");
            return false;
        }
        Binding seen[KEYS];
        int seenCount = 0;
        for (int k = 0; (key = toml_key_in(bt, k)); k++) {
            if (seenCount >= KEYS)
                return false;
            Binding b = {0};
            if (strlcpy(b.mode, name, 32) >= 32 || !parseShortcut(key, &b)) {
                fprintf(stderr, "Invalid shortcut %s\n", key);
                return false;
            }
            for (int j = 0; j < seenCount; j++) {
                if (seen[j].key == b.key && seen[j].mods == b.mods) {
                    fprintf(stderr, "Duplicate shortcut %s in mode %s\n", key, name);
                    return false;
                }
            }
            seen[seenCount++] = b;
            toml_array_t *arr = toml_array_in(bt, key);
            int rawCount = arr ? toml_array_nelem(arr) : 1;
            if (rawCount < 1 || rawCount > ACTIONS)
                return false;
            for (int j = 0; j < rawCount; j++) {
                char action[160];
                if (!take(arr ? toml_string_at(arr, j) : toml_string_in(bt, key), action, sizeof action))
                    return false;
                if (legacyWorkspaceCommand(action)) {
                    if (!strcmp(name, "main"))
                        mainMigrated = true;
                    continue;
                }
                strlcpy(b.cmd[b.count++], action, sizeof b.cmd[0]);
            }
            if (!b.count)
                continue;
            if (c->count >= KEYS)
                return false;
            c->binds[c->count++] = b;
        }
    }
    for (int i = 0; i < c->count; i++)
        for (int j = 0; j < c->binds[i].count; j++)
            if (!valid(c, c->binds[i].cmd[j]) ||
                (c->binds[i].count != 1 &&
                 (!strcmp(c->binds[i].cmd[j], "window-layout") || !strcmp(c->binds[i].cmd[j], "tasks")))) {
                fprintf(stderr, "Unsupported command: %s\n", c->binds[i].cmd[j]);
                return false;
            }
    return c->count > 0 || mainMigrated;
}
bool load(const char *path, Config *out) {
    char err[256];
    toml_table_t *t;
    if (!path) {
        t = parseStarter(err, sizeof err);
        path = "Orbit defaults";
    } else {
        FILE *f = fopen(path, "r");
        if (!f) {
            perror(path);
            return false;
        }
        t = toml_parse_file(f, err, sizeof err);
        fclose(f);
    }
    if (!t) {
        fprintf(stderr, "%s\n", err);
        return false;
    }
    memset(out, 0, offsetof(Config, binds));
    bool ok = parse(t, out);
    toml_free(t);
    if (!ok)
        fprintf(stderr, "Invalid or unsupported configuration: %s\n", path);
    return ok;
}
