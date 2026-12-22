#include "orbit.h"
#include <assert.h>
#include <unistd.h>

#define MAIN "\n[mode.main.binding]\nalt-1='workspace 1'\n"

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
    strcpy(next[0].workspace, "bad space");
    assert(saveWindowRules(file, &cfg, next, 1));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && !*cfg.rules[0].workspace);
    out = fopen(file, "a");
    assert(out);
    fputs("[[window-rule]]\napp='com.external'\nworkspace='dev'\n", out);
    assert(!fclose(out));
    assert(saveWindowRules(file, &cfg, NULL, 0));
    assert(load(file, &cfg) && cfg.ruleCount == 2);
    assert(!saveWindowRules(file, &cfg, NULL, 0) && !cfg.ruleCount);
    assert(!unlink(file));
    assert(!saveWindowRules(file, &cfg, next + 1, 1));
    assert(load(file, &cfg) && cfg.ruleCount == 1 && cfg.count == 52);
    assert(!unlink(file));
}

int main(void) {
    checkRuleFile();
    const char *invalid[] = {"[broken",
                             "focus-border-width=9" MAIN,
                             "drag-tiles=42" MAIN,
                             "[[window-rule]]\napp='com.example'\nworkspace='dev'\nenabled='no'" MAIN,
                             "[[window-rule]]\napp='com.test'" MAIN,
                             "[[window-rule]]\napp='com.test'\nlayout='bad'" MAIN,
                             "[[window-rule]]\napp='com.test'\nworkspace='-x'" MAIN,
                             "[[window-rule]]\napp='com.test'\nlayout='tiling'\nunknown=true" MAIN,
                             "persistent-workspaces=['a','a']" MAIN,
                             "persistent-workspaces=['']" MAIN,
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
        checkLoad("persistent-workspaces=[]\naccordion-padding=9999" MAIN, true);
        assert(cfg.n == 1 && cfg.pad == 9999 && cfg.count == 1 && !strcmp(cfg.names[0], "1"));
        assert(!valid(&cfg, "mode service"));
    }
    checkLoad(MAIN "[mode.service.binding]\nalt-1='mode main'", true);
    assert(valid(&cfg, "resize width -10000"));
    assert(valid(&cfg, "swap --swap-focus --wrap-around right"));
    checkLoad("focus-border-width=2\ndrag-tiles=false\n[[window-rule]]\napp='com.test'\ntitle='Doc'\nworkspace='dev'"
              "\nlayout='floating'" MAIN,
              true);
    assert(cfg.borderWidth == 2 && !cfg.dragTiles && cfg.ruleCount == 1 && !strcmp(cfg.rules[0].workspace, "dev"));
    assert(load(NULL, &cfg) && cfg.n == 9 && cfg.pad == 30 && cfg.x == 6 && cfg.y == 6 && cfg.count == 52);
    assert(!cfg.borderWidth && cfg.dragTiles && !cfg.ruleCount && valid(&cfg, "focus last"));
    return 0;
}
