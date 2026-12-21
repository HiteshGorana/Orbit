#pragma once

static void renderWelcome(void) {
    picture(setup.view, indicatorImage(), CGRectMake(270, 251, 44, 44));
    centered("Welcome to " ORBIT_NAME, 216, 23, .3);
    centered("Group windows into workspaces. Try it here without moving your windows.", 190, 14, 0);
    welcomePreview();
    if (offerInstall()) {
        secondary("Use Here", Forward, 12);
        primary("Move to Applications", InstallOrbit);
    } else
        primary("Get Started", Forward);
}

static void configOption(bool starter) {
    bool selected = starter == setup.selectStarter;
    bool enabled = starter || setup.request.validFile;
    CGRect frame = CGRectMake(44, starter ? 94 : 154, 496, starter ? 46 : 62);
    id card = surface(setup.view, frame, 10, selected ? setupTint(.14) : uiInkColor(.035),
                      selected ? setupColor("systemBlueColor") : setupColor("separatorColor"));
    const char *title = starter ? "Use recommended settings" : "Import configuration";
    caption(setup.view, title, CGRectMake(95, starter ? 106 : 184, 310, 22), 15, .23);
    char detail[128] = "";
    if (!starter) {
        if (enabled)
            snprintf(detail, sizeof detail, "%d workspaces · %d shortcuts", setup.fileSpaces, setup.fileBindings);
        else
            strlcpy(detail, ORBIT_NAME " couldn’t read this configuration.", sizeof detail);
        caption(setup.view, detail, CGRectMake(95, 163, 286, 18), 13, -1);
        id path = caption(setup.view, "", CGRectMake(371, 175, 154, 20), 12, -1);
        ONE(void, path, "setStringValue:", id,
            GET(STR(setup.request.configPath), "stringByAbbreviatingWithTildeInPath"));
        ONE(void, path, "setAlignment:", long, 2);
        ONE(void, path, "setLineBreakMode:", long, 5);
        ONE(void, path, "setToolTip:", id, STR(setup.request.configPath));
    }
    id radio = setupButton("", starter ? Starter : Existing, CGRectInset(frame, 14, 0));
    ONE(void, radio, "setButtonType:", long, 4);
    ONE(void, radio, "setImagePosition:", long, 2);
    ONE(void, radio, "setAlignment:", long, 0);
    ONE(void, radio, "setState:", long, selected);
    ONE(void, radio, "setEnabled:", BOOL, enabled);
    ONE(void, radio, "setAccessibilityLabel:", id, STR(title));
    if (!starter)
        ONE(void, radio, "setAccessibilityHelp:", id, STR(detail));
    setup.cards[starter] = card;
    setup.radios[starter] = radio;
}
static void renderConfiguration(void) {
    centered("Choose your settings", 245, 22, .3);
    configOption(false);
    configOption(true);
    centered("Your configuration file will stay unchanged.", 61, 12, -1);
    primary("Continue", ApplyConfiguration);
}

static void renderAccess(void) {
    setup.granted = setupHasAccess();
    centered("Allow window management", 230, 22, .3);
    centered(ORBIT_NAME " uses Accessibility to move and resize windows.", 199, 14, 0);
    surface(setup.view, CGRectMake(116, 116, 352, 56), 12, uiInkColor(.045), setupColor("separatorColor"));
    symbol("accessibility", CGRectMake(136, 129, 30, 30), uiInkColor(1));
    caption(setup.view, setup.granted ? "Accessibility granted" : "Accessibility required",
            CGRectMake(185, 133, 223, 22), 15, .23);
    if (setup.granted) {
        symbol("checkmark.circle.fill", CGRectMake(423, 132, 24, 24), setupColor("systemGreenColor"));
        primary("Continue", Forward);
    } else {
        centered(isPreview() ? "Preview only. Your Mac’s permissions won’t change."
                             : "In Privacy & Security → Accessibility, turn on " ORBIT_NAME " and return here.",
                 77, 13, -1);
        primary(isPreview() ? "Simulate Access" : "Open System Settings", Settings);
        if (!isPreview())
            watchAccess();
    }
}

static void renderPractice(void) {
    const Config *config = setup.request.config;
    setup.spaces[0] = config->n ? config->names[0] : "1";
    setup.spaces[1] = config->n > 1 ? config->names[1] : "2";
    setup.keys[0] = practiceBinding(config, "workspace", setup.spaces[1]);
    setup.keys[1] = practiceBinding(config, "move-node-to-workspace", setup.spaces[0]);
    setup.keys[2] = practiceBinding(config, "workspace", setup.spaces[0]);
    const char *titles[] = {"Switch workspaces", "Move a window", "Switch back"};
    centered(titles[setup.step], 260, 22, .3);
    const char *tips[] = {"Try the keys below or click Show Me. Your windows stay put.",
                          "Send Terminal to the other workspace without switching to it.",
                          "Terminal moved. Switch back to see all three windows."};
    const Binding *binding = setup.keys[setup.step];
    centered(binding && bindingKeyName(binding->key) ? tips[setup.step]
                                                     : "Click Show Me to try this step without a shortcut.",
             231, 14, 0);
    workspacePreview(0);
    workspacePreview(1);
    if (setup.step == 1)
        symbol("arrow.left", CGRectMake(300, 137, 32, 25), setupColor("systemBlueColor"));
    practicePrompt();
    secondary("Skip", Skip, 88);
    primary("Show Me", Demonstrate);
}

static void updateTilingPreview(void) {
    ONE(void, setup.tilingLabel, "setStringValue:", id, STR(setup.result.automatic ? "Pause Tiling" : "Resume Tiling"));
}

static void updateClipboardHint(void) {
    long days = setup.request.retentionDays ? setup.request.retentionDays : 7;
    char hint[80];
    snprintf(hint, sizeof hint, "Encrypted on this Mac for %ld day%s.", days, days == 1 ? "" : "s");
    ONE(void, setup.clipboardHint, "setStringValue:", id,
        STR(setup.result.saveClipboard ? hint : "History clears when you quit."));
}

static void renderReady(void) {
    bool replay = setup.request.mode == SetupReplay;
    centered("You’re ready to go.", setup.step == 3 ? 265 : 252, 22, .3);
    if (setup.step == 3) {
        char message[96];
        snprintf(message, sizeof message, "All three windows are on workspace %s.", setup.spaces[0]);
        centered(message, 238, 13, -1);
    }
    double x = replay ? 194 : 50;
    surface(setup.view, CGRectMake(x + 10, 195, 84, 34), 17, uiInkColor(.06), uiInkColor(.28));
    picture(setup.view, indicatorImage(), CGRectMake(x + 24, 203, 18, 18));
    caption(setup.view, setup.spaces[0], CGRectMake(x + 51, 201, 35, 21), 15, .3);
    surface(setup.view, CGRectMake(x, 86, 201, 101), 12, uiInkColor(.06), uiInkColor(.24));
    setup.tilingLabel = caption(setup.view, "", CGRectMake(x + 34, 154, 155, 20), 13, 0);
    updateTilingPreview();
    caption(setup.view, "Workspace Switcher", CGRectMake(x + 34, 129, 162, 20), 13, 0);
    uiDivider(setup.view, CGRectMake(x + 12, 121, 177, 1));
    caption(setup.view, "Welcome to " ORBIT_NAME "…", CGRectMake(x + 34, 94, 162, 20), 13, 0);
    if (!replay) {
        uiDivider(setup.view, CGRectMake(286, 86, 1, 143));
        if (ORBIT_INSTALLABLE && CLS("SMAppService"))
            setupSwitch("Start at login", Login, 201, setup.result.login);
        setupSwitch("Enable automatic tiling", Automatic, 165, setup.result.automatic);
        setupSwitch("Save clipboard history", SaveClipboard, 126, setup.result.saveClipboard);
        setup.clipboardHint = caption(setup.view, "", CGRectMake(320, 102, 250, 20), 13, -1);
        updateClipboardHint();
    }
    centered(isPreview() ? "Preview only. Start " ORBIT_NAME " closes this window without saving."
                         : "Click the workspace number in the menu bar to find " ORBIT_NAME ".",
             55, 13, -1);
    primary(replay ? "Done" : "Start " ORBIT_NAME, Finish);
}

static void setupFooter(void) {
    uiDivider(setup.view, CGRectMake(20, FooterHeight, SetupWidth - 40, 1));
    bool replay = setup.request.mode == SetupReplay;
    if (setup.page != Welcome && setup.request.mode != SetupAccessOnly)
        secondary("‹  Back", Back, 6);
    else if (setup.page != Welcome || !offerInstall())
        secondary(replay ? "Close" : "Quit", Cancel, 6);
    if (setup.request.mode == SetupAccessOnly)
        return;
    int access = 1 + (setup.request.configPath != NULL);
    int practice = replay ? 1 : access + setup.showAccessStep;
    int current = setup.page == Ready           ? practice + 3
                  : setup.page == Practice      ? practice + setup.step
                  : setup.page == Access        ? access
                  : setup.page == Configuration ? 1
                                                : 0;
    int count = practice + 4;
    for (int i = 0; i < count; i++) {
        double x = SetupWidth / 2. - 4 + (i - (count - 1) / 2.) * 16;
        surface(setup.view, CGRectMake(x, 18, 8, 8), 4, i == current ? setupColor("systemBlueColor") : uiInkColor(.25),
                NULL);
    }
}

static void setupPage(enum SetupPage page) {
    stopAccessTimer();
    // Keep access-only recovery explicit before restarting window management.
    if (page == Access && setup.request.mode != SetupAccessOnly) {
        if (setupHasAccess()) {
            page = setup.resumeReady ? Ready : Practice;
            setup.resumeReady = false;
        } else
            setup.showAccessStep = true;
    }
    if (page == Practice && setup.page != Practice && setup.page != Ready)
        setup.step = 0;
    setup.page = page;
    ONE(void, setup.window, "setDefaultButtonCell:", id, NULL);
    MSG(void, setup.view, "removeFromSuperview");
    setup.view = setupSubview(GET(setup.window, "contentView"), "NSView", CGRectMake(0, 0, SetupWidth, SetupHeight));
    ONE(void, setup.view, "setWantsLayer:", BOOL, YES);
    switch (page) {
    case Welcome:
        renderWelcome();
        break;
    case Configuration:
        renderConfiguration();
        break;
    case Access:
        renderAccess();
        break;
    case Practice:
        renderPractice();
        break;
    case Ready:
        renderReady();
        break;
    }
    setupFooter();
    MSG(void, setup.window, "recalculateKeyViewLoop");
    uiReveal(setup.view, .14);
}
