#pragma once

static void printConfiguration(void) {
    printf("%s: %d workspaces, %d bindings parsed\n", useStarter ? "Orbit defaults" : path, cfg.n, cfg.count);
    for (int i = 0; i < cfg.count; i++) {
        Binding *b = &cfg.binds[i];
        printf("%s key=%u modifiers=%u:", b->mode, b->key, b->mods);
        for (int j = 0; j < b->count; j++)
            printf(" %s;", b->cmd[j]);
        puts("");
    }
}

static bool checkMenu(void) {
    menu();
    CGRect rects[SPACES];
    int count = screens(rects);
    indicator("9");
    id title = GET(GET(item, "button"), "title");
    bool ok = count > 0 && (countdown[0] ? ONE(BOOL, title, "hasPrefix:", id, STR("9  │"))
                                         : ONE(BOOL, title, "isEqualToString:", id, STR("9")));
    printf("Screens: %d, menu update: %s\n", count, ok ? "pass" : "fail");
    return ok;
}
