#pragma once

static const char *const previewNames[] = {"Safari", "Notes", "Terminal"};
static id previewIcon(int index) {
    if (!setup.icons[index]) {
        const char *bundles[] = {"com.apple.Safari", "com.apple.Notes", "com.apple.Terminal"};
        id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
        id url = ONE(id, ws, "URLForApplicationWithBundleIdentifier:", id, STR(bundles[index]));
        if (url)
            setup.icons[index] = GET(ONE(id, ws, "iconForFile:", id, GET(url, "path")), "retain");
    }
    return setup.icons[index];
}
static void lineDetail(id view, double x, double y, double width) {
    surface(view, CGRectMake(x, y, width, 4), 2, uiInkColor(.21), NULL);
}
static id miniature(int index, CGRect frame, bool focused) {
    id view = setupSubview(setup.view, "NSView", frame);
    double w = frame.size.width, h = frame.size.height;
    surface(view, CGRectMake(0, 0, w, h), 8, focused ? setupTint(.15) : uiInkColor(.075),
            focused ? setupColor("systemBlueColor") : setupColor("separatorColor"));
    surface(view, CGRectMake(1, h - 13, w - 2, 12), 5, uiInkColor(.055), NULL);
    const char *lights[] = {"systemRedColor", "systemYellowColor", "systemGreenColor"};
    for (int i = 0; i < 3; i++)
        surface(view, CGRectMake(7 + i * 8, h - 9, 5, 5), 2.5, setupColor(lights[i]), NULL);
    bool compact = w < 150;
    double icon = w < 90 ? 12 : compact ? 16 : 23;
    id image = previewIcon(index);
    if (image)
        picture(view, image, CGRectMake(8, h - 15 - icon, icon, icon));
    caption(view, previewNames[index], CGRectMake(12 + icon, h - 33, w - 15 - icon, 17),
            w < 90    ? 10
            : compact ? 11
                      : 12,
            .23);
    if (h > 80) {
        surface(view, CGRectMake(12, 10, 50, h - 54), 5, uiInkColor(.065), NULL);
        for (int i = 0; i < 3; i++)
            lineDetail(view, 19, 22 + i * 11, 34 - i * 4);
        surface(view, CGRectMake(69, 10, w - 81, h - 54), 5, setupTint(.15), NULL);
        lineDetail(view, 78, h - 56, w - 100);
        lineDetail(view, 78, h - 68, w * .36);
    } else if (compact) {
        lineDetail(view, 10, 8, w * .57);
    } else {
        lineDetail(view, 40, 11, w * .45);
        lineDetail(view, 40 + w * .45 + 6, 11, w * .14);
    }
    return view;
}
static void welcomePreview(void) {
    CGRect frames[] = {CGRectMake(55, 58, 255, 112), CGRectMake(320, 118, 209, 52), CGRectMake(320, 58, 209, 52)};
    bool motion = uiMotionEnabled();
    for (int i = 0; i < 3; i++) {
        id view = miniature(i, frames[i], false);
        if (!motion)
            continue;
        id animation = ONE(id, CLS("CABasicAnimation"), "animationWithKeyPath:", id, STR("transform.translation.x"));
        ONE(void, animation, "setFromValue:", id,
            ONE(id, CLS("NSNumber"), "numberWithDouble:", double, i == 0 ? 76. : -84.));
        ONE(void, animation, "setDuration:", double, .38);
        ONE(void, view, "setWantsLayer:", BOOL, YES);
        ((void (*)(id, SEL, id, id))objc_msgSend)(GET(view, "layer"), sel_registerName("addAnimation:forKey:"),
                                                  animation, STR("tile"));
    }
}
static void workspacePreview(int index) {
    bool active = index == (setup.step != 0);
    double x = index ? 337 : 37;
    double width = index ? 210 : 258;
    surface(setup.view, CGRectMake(x, 110, width, 106), 11, active ? setupTint(.14) : uiInkColor(.035),
            active ? setupColor("systemBlueColor") : setupColor("separatorColor"));
    char title[80];
    snprintf(title, sizeof title, "Workspace %s", setup.spaces[index]);
    id label = caption(setup.view, title, CGRectMake(x + 13, 185, width - 45, 20), 13, .23);
    if (active) {
        ONE(void, label, "setAccessibilityValue:", id, STR("Active workspace"));
        symbol("checkmark.circle.fill", CGRectMake(x + width - 29, 188, 15, 15), setupColor("systemBlueColor"));
    }
    if (!index) {
        if (setup.step == 2) {
            for (int i = 0; i < 3; i++)
                miniature(i, CGRectMake(x + 7 + i * 83, 120, 78, 58), i == 2);
        } else {
            miniature(0, CGRectMake(x + 11, 120, 114, 58), false);
            miniature(1, CGRectMake(x + 133, 120, 114, 58), false);
        }
    } else if (setup.step != 2) {
        miniature(2, CGRectMake(x + 14, 120, 118, 58), setup.step == 1);
    } else {
        caption(setup.view, "Empty", CGRectMake(x + 14, 138, 164, 20), 13, -1);
    }
}
