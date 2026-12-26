#pragma once

static void printConfiguration(void) {
    printf("%s: %d bindings parsed\n", useStarter ? "Orbit defaults" : path, cfg.count);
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
    id button = GET(item, "button");
    bool ok = count > 0 && GET(button, "image") != NULL;
    printf("Screens: %d, menu update: %s\n", count, ok ? "pass" : "fail");
    return ok;
}
