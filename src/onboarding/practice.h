#pragma once

static const Binding *practiceBinding(const char *commandName, const char *name) {
    char commandText[160];
    snprintf(commandText, sizeof commandText, "%s %s", commandName, name);
    for (int i = 0; i < setup.request.config->count; i++) {
        Binding *b = &setup.request.config->binds[i];
        if (!strcmp(b->mode, "main") && b->count == 1 && !strcmp(b->cmd[0], commandText))
            return b;
    }
    return NULL;
}
static void practicePrompt(void) {
    const Binding *binding = setup.keys[setup.step];
    const char *key = binding ? bindingKeyName(binding->key) : NULL;
    id keys[5];
    int count = 0;
    if (key) {
        if (binding->mods & controlKey)
            keys[count++] = STR("⌃");
        if (binding->mods & optionKey)
            keys[count++] = STR("⌥");
        if (binding->mods & shiftKey)
            keys[count++] = STR("⇧");
        if (binding->mods & cmdKey)
            keys[count++] = STR("⌘");
        keys[count++] = GET(STR(key), "uppercaseString");
    }
    char prompt[128];
    snprintf(prompt, sizeof prompt, "%s workspace %s", setup.step == 1 ? "Move Terminal to" : "Switch to",
             setup.spaces[setup.step == 0]);
    id label = caption(setup.view, prompt, CGRectZero, 14, 0);
    MSG(void, label, "sizeToFit");
    double widths[5], total = 0;
    for (int i = 0; i < count; i++) {
        widths[i] = fmin(114, fmax(34, 12 + 9 * MSG(unsigned long, keys[i], "length")));
        total += widths[i] + 6;
    }
    double textWidth = fmin(SetupWidth - 62 - total, ceil(rect(label, "frame").size.width) + 2);
    double x = round((SetupWidth - total - textWidth) / 2);
    for (int i = 0; i < count; i++) {
        surface(setup.view, CGRectMake(x, 64, widths[i], 28), 7, uiInkColor(.09), uiInkColor(.28));
        id cap = panelLabel(setup.view, keys[i], CGRectMake(x, 67, widths[i], 21), uiInkColor(1), 14);
        ONE(void, cap, "setAlignment:", long, 1);
        x += widths[i] + 6;
    }
    ONE(void, label, "setFrame:", CGRect, CGRectMake(x + 4, 68, textWidth, 20));
    ONE(void, label, "setToolTip:", id, STR(prompt));
}

static void advancePractice(void) { setupPage(++setup.step < 3 ? Practice : Ready); }

bool onboardingHandlesKey(const Binding *binding) {
    if (!setup.window)
        return false;
    if (setup.page == Practice && binding && binding == setup.keys[setup.step])
        advancePractice();
    return true;
}

static id monitorPracticeKeys(void) {
    return ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), 1UL << 10,
        ^id(id event) {
          if (setup.page != Practice || GET(event, "window") != setup.window)
              return event;
          const Binding *b = setup.keys[setup.step];
          unsigned long flags = MSG(unsigned long, event, "modifierFlags");
          unsigned mods = (flags & (1UL << 17) ? shiftKey : 0) | (flags & (1UL << 18) ? controlKey : 0) |
                          (flags & (1UL << 19) ? optionKey : 0) | (flags & (1UL << 20) ? cmdKey : 0);
          if (b && MSG(unsigned short, event, "keyCode") == b->key && mods == b->mods) {
              if (!MSG(BOOL, event, "isARepeat"))
                  advancePractice();
              return NULL;
          }
          return event;
        });
}
