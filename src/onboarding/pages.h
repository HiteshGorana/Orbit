#pragma once

static void renderWelcome(void) {
    picture(setup.view, indicatorImage(), CGRectMake(270, 251, 44, 44));
    centered("Welcome to " ORBIT_NAME, 216, 23, .3);
    centered("Workspaces, shortcuts, clipboard and screenshots from one menu bar app.", 190, 14, 0);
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
    CGRect frame = CGRectMake(44, starter ? 94 : 154, 496, starter ? 46 : 64);
    id card = surface(setup.view, frame, 6.5, selected ? setupTint(0.18) : uiInkColor(0.045),
                      selected ? setupTint(0.40) : uiInkColor(0.08));
    const char *title = starter ? "Use recommended settings" : "Import configuration";
    caption(setup.view, title, CGRectMake(95, starter ? 106 : 186, 310, 22), 13.5, 0.23);
    char detail[128] = "";
    if (!starter) {
        if (enabled)
            snprintf(detail, sizeof detail, "%d workspaces · %d shortcuts", setup.fileSpaces, setup.fileBindings);
        else
            strlcpy(detail, ORBIT_NAME " couldn’t read this configuration.", sizeof detail);
        caption(setup.view, detail, CGRectMake(95, 165, 220, 18), 12, -1);
        id path = caption(setup.view, "", CGRectMake(305, 165, 218, 18), 11.5, -1);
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
    surface(setup.view, CGRectMake(116, 116, 352, 56), 8, uiInkColor(0.045), uiInkColor(0.10));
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
    const char *space = setup.request.config->n ? setup.request.config->names[0] : "1";
    centered("You’re ready to go.", 252, 22, .3);
    double x = replay ? 194 : 50;
    surface(setup.view, CGRectMake(x + 10, 195, 84, 34), 17, uiInkColor(0.06), uiInkColor(0.14));
    picture(setup.view, indicatorImage(), CGRectMake(x + 24, 203, 18, 18));
    caption(setup.view, space, CGRectMake(x + 51, 201, 35, 21), 15, .3);
    surface(setup.view, CGRectMake(x, 86, 201, 104), 8, uiInkColor(0.045), uiInkColor(0.10));
    caption(setup.view, "Workspace Switcher", CGRectMake(x + 16, 164, 170, 19), 12.5, 0);
    setup.tilingLabel = caption(setup.view, "", CGRectMake(x + 16, 144, 170, 19), 12.5, 0);
    updateTilingPreview();
    caption(setup.view, "Application Rules…", CGRectMake(x + 16, 124, 170, 19), 12.5, 0);
    setupBox(setup.view, CGRectMake(x + 12, 117, 177, 1), 0, uiInkColor(0.07), NULL, 0);
    caption(setup.view, "Capture Screenshot", CGRectMake(x + 16, 93, 170, 19), 12.5, 0);
    setup.tracks[0] = setup.tracks[1] = setup.tracks[2] = NULL;
    if (!replay) {
        setupBox(setup.view, CGRectMake(286, 86, 1, 143), 0, uiInkColor(0.07), NULL, 0);
        if (ORBIT_INSTALLABLE && CLS("SMAppService"))
            setup.tracks[0] = setupSwitch("Start at login", Login, 201, setup.result.login);
        setup.tracks[1] = setupSwitch("Enable automatic tiling", Automatic, 165, setup.result.automatic);
        setup.tracks[2] = setupSwitch("Save clipboard history", SaveClipboard, 126, setup.result.saveClipboard);
        setup.clipboardHint = caption(setup.view, "", CGRectMake(312, 102, 240, 20), 12, -1);
        updateClipboardHint();
    }
    centered(isPreview() ? "Preview only. Start " ORBIT_NAME " closes this window without saving."
                         : "Click the workspace number in the menu bar to find " ORBIT_NAME ".",
             55, 13, -1);
    primary(replay ? "Done" : "Start " ORBIT_NAME, Finish);
}

static void setupFooter(void) {
    setupBox(setup.view, CGRectMake(0, FooterHeight, SetupWidth, 1), 0, uiInkColor(0.07), NULL, 0);
    bool replay = setup.request.mode == SetupReplay;
    if (setup.page != Welcome && setup.request.mode != SetupAccessOnly)
        secondary("‹  Back", Back, 6);
    else if (setup.page != Welcome || !offerInstall())
        secondary(replay ? "Close" : "Quit", Cancel, 6);
    if (setup.request.mode == SetupAccessOnly)
        return;
    bool showConfig = setup.request.configPath != NULL && !replay;
    int count = 2 + showConfig + setup.showAccessStep;
    int current = setup.page == Welcome         ? 0
                  : setup.page == Configuration ? 1
                  : setup.page == Access        ? 1 + showConfig
                                                : count - 1;
    for (int i = 0; i < count; i++) {
        double x = SetupWidth / 2. - 3 + (i - (count - 1) / 2.) * 13;
        surface(setup.view, CGRectMake(x, 19, 6, 6), 3, i == current ? setupColor("systemBlueColor") : uiInkColor(0.22),
                NULL);
    }
}

static void setupPage(enum SetupPage page) {
    stopAccessTimer();
    // Keep access-only recovery explicit before restarting window management.
    if (page == Access && setup.request.mode != SetupAccessOnly && setupHasAccess()) {
        page = Ready;
        setup.resumeReady = false;
    } else if (page == Access && setup.request.mode != SetupAccessOnly)
        setup.showAccessStep = true;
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
    case Ready:
        renderReady();
        break;
    }
    setupFooter();
    MSG(void, setup.window, "recalculateKeyViewLoop");
    uiReveal(setup.view, .14);
}
