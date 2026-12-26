#include "orbit.h"
#include <assert.h>
#include <unistd.h>

#define MAIN "\n[mode.main.binding]\nalt-h='focus left'\n"

static void checkLoad(const char *toml, bool expected) {
    char path[] = "build/config.XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    assert(write(fd, toml, strlen(toml)) == (ssize_t)strlen(toml));
    assert(close(fd) == 0);
    bool loaded = load(path, &cfg);
    assert(unlink(path) == 0);
    assert(loaded == expected);
}

static void checkRuleFile(void) {
    char file[] = "build/rules.XXXXXX";
    int fd = mkstemp(file);
    assert(fd >= 0);
    FILE *out = fdopen(fd, "w");
    assert(out);
    fputs("# keep this comment\n[[window-rule]]\napp='com.example' # inline\nlayout='tiling'" MAIN, out);
    assert(!fclose(out));
    assert(load(file, &cfg));
    WindowRule next[] = {
        {.app = "com.test", .title = "A \"quote\" # and \\ path", .layout = "floating", .disabled = true},
        cfg.rules[0]};
    assert(!saveWindowRules(file, &cfg, next, 2));
    assert(cfg.ruleCount == 2 && cfg.rules[0].disabled && !strcmp(cfg.rules[0].title, next[0].title));
    FILE *in = fopen(file, "r");
    assert(in);
    char buffer[2048] = {0};
    assert(fread(buffer, 1, sizeof buffer - 1, in) > 0 && !fclose(in));
    assert(strstr(buffer, "# keep this comment") && strstr(buffer, "# inline") && strstr(buffer, MAIN));
    next[0].disabled = false;
    assert(!saveWindowRules(file, &cfg, next, 1));
    assert(!cfg.rules[0].disabled);
    strcpy(next[0].layout, "invalid");
    assert(saveWindowRules(file, &cfg, next, 1));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && !strcmp(cfg.rules[0].layout, "floating"));
    // Legacy workspace-only rule appended on disk is migrated cleanly without data loss.
    out = fopen(file, "a");
    assert(out);
    fputs("[[window-rule]]\napp='com.external'\nworkspace='dev'\n", out);
    assert(!fclose(out));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && cfg.skippedRuleCount == 1);
    assert(!saveWindowRules(file, &cfg, cfg.rules, cfg.ruleCount));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && cfg.skippedRuleCount == 0);
    assert(!saveWindowRules(file, &cfg, NULL, 0) && !cfg.ruleCount);
    assert(!unlink(file));
    assert(!saveWindowRules(file, &cfg, next + 1, 1));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && cfg.count == 28);
    assert(!unlink(file));
}

static void checkLegacyMigration(void) {
    // Legacy persistent-workspaces, workspace bindings, mixed arrays, and rules with workspace load without error.
    const char *legacy =
        "persistent-workspaces = ['1', '2', 'dev']\n"
        "focus-border-width = 2\n"
        "[[window-rule]]\napp = 'com.legacy.only'\nworkspace = 'dev'\n"
        "[[window-rule]]\napp = 'com.legacy.both'\ntitle = 'Doc'\nworkspace = '2'\nlayout = 'floating'\n"
        "[mode.main.binding]\n"
        "alt-1 = 'workspace 1'\n"
        "alt-d = 'workspace dev'\n"
        "ctrl-alt-1 = 'move-node-to-workspace 1'\n"
        "ctrl-alt-left = 'workspace --wrap-around prev'\n"
        "ctrl-alt-right = 'workspace --wrap-around next'\n"
        "alt-tab = 'workspace-back-and-forth'\n"
        "alt-shift-tab = 'move-workspace-to-monitor --wrap-around next'\n"
        "alt-x = ['layout floating', 'move-node-to-workspace 2', 'workspace 2']\n"
        "alt-h = 'focus left'\n";
    checkLoad(legacy, true);
    assert(cfg.borderWidth == 2 && cfg.ruleCount == 1 && cfg.skippedRuleCount == 1);
    assert(!strcmp(cfg.rules[0].app, "com.legacy.both") && !strcmp(cfg.rules[0].layout, "floating"));
    assert(cfg.count == 2);
    assert(cfg.binds[0].count == 1 && !strcmp(cfg.binds[0].cmd[0], "focus left"));
    assert(cfg.binds[1].count == 1 && !strcmp(cfg.binds[1].cmd[0], "layout floating"));

    // Config containing ONLY legacy workspace bindings in main still loads safely (0 active bindings, not an error).
    const char *onlyWorkspace = "persistent-workspaces = ['1', '2']\n"
                                "[mode.main.binding]\n"
                                "alt-1 = 'workspace 1'\n"
                                "alt-2 = ['move-node-to-workspace 2', 'workspace 2']\n";
    checkLoad(onlyWorkspace, true);
    assert(cfg.count == 0);
}

int main(void) {
    checkRuleFile();
    checkLegacyMigration();
    const char *invalid[] = {"[broken",
                             "focus-border-width=9" MAIN,
                             "drag-tiles=42" MAIN,
                             "[[window-rule]]\napp='com.example'\nworkspace='dev'\nenabled='no'" MAIN,
                             "[[window-rule]]\napp='com.test'" MAIN,
                             "[[window-rule]]\napp='com.test'\nlayout='bad'" MAIN,
                             "[[window-rule]]\napp='com.test'\nworkspace='-x'" MAIN,
                             "[[window-rule]]\napp='com.test'\nlayout='tiling'\nunknown=true" MAIN,
                             "accordion-padding=10000" MAIN,
                             "gaps.inner.horizontal=-1" MAIN,
                             "gaps.outer.left='2'" MAIN,
                             "[mode.service.binding]\nesc='mode main'",
                             MAIN "alt-x=[]",
                             MAIN "alt-shift-x='undo'\nshift-alt-x='redo'",
                             MAIN "alt-x=['undo',false]",
                             MAIN "alt-x='mode missing'",
                             MAIN "alt-x='swap --swap-focus --swap-focus left'",
                             MAIN "alt-x='resize width +10001'",
                             MAIN "alt-x='resize height -0'",
                             MAIN "alt-x='workspace  2'",
                             MAIN "alt-x='workspace --bad'",
                             MAIN "alt-no-such-key='redo'"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        checkLoad(invalid[i], false);
        checkLoad("accordion-padding=9999" MAIN, true);
        assert(cfg.pad == 9999 && cfg.count == 1);
        assert(!valid(&cfg, "mode service"));
    }
    checkLoad(MAIN "[mode.service.binding]\nalt-1='mode main'", true);
    assert(valid(&cfg, "resize width -10000"));
    assert(valid(&cfg, "swap --swap-focus --wrap-around right"));
    assert(!valid(&cfg, "workspace 1") && !valid(&cfg, "move-node-to-workspace 1") &&
           !valid(&cfg, "workspace-back-and-forth"));
    checkLoad("focus-border-width=2\ndrag-tiles=false\n[[window-rule]]\napp='com.test'\ntitle='Doc'\n"
              "layout='floating'" MAIN,
              true);
    assert(cfg.borderWidth == 2 && !cfg.dragTiles && cfg.ruleCount == 1 && !strcmp(cfg.rules[0].layout, "floating"));
    assert(load(NULL, &cfg) && cfg.pad == 30 && cfg.x == 6 && cfg.y == 6 && cfg.count == 28);
    assert(!cfg.borderWidth && cfg.dragTiles && !cfg.ruleCount && valid(&cfg, "focus last"));
    return 0;
}
