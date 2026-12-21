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

int main(void) {
    const char *invalid[] = {"[broken",
                             "focus-border-width=9" MAIN,
                             "drag-tiles=42" MAIN,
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
    checkLoad("focus-border-width=0\ndrag-tiles=false\n[[window-rule]]\napp='com.test'\ntitle='Doc'\nworkspace='dev'"
              "\nlayout='floating'" MAIN,
              true);
    assert(!cfg.borderWidth && !cfg.dragTiles && cfg.ruleCount == 1 && !strcmp(cfg.rules[0].workspace, "dev"));
    assert(load(NULL, &cfg) && cfg.n == 9 && cfg.pad == 30 && cfg.x == 6 && cfg.y == 6 && cfg.count == 50);
    assert(cfg.borderWidth == 2 && cfg.dragTiles && !cfg.ruleCount && valid(&cfg, "focus last"));
    return 0;
}
