#pragma once

static id indicatorFont(void) {
    return ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"), sel_registerName("monospacedSystemFontOfSize:weight:"), 15., .4);
}

static void styleIndicatorCapsule(id button) {
    ONE(void, button, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    ONE(void, button, "setWantsLayer:", BOOL, YES);
    id layer = GET(button, "layer");
    id bg = ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), 0., 0., 0., .68);
    ONE(void, layer, "setBackgroundColor:", CGColorRef, MSG(CGColorRef, bg, "CGColor"));
    ONE(void, layer, "setCornerRadius:", double, 11.);
    ONE(void, layer, "setMasksToBounds:", BOOL, YES);
    id null = GET(CLS("NSNull"), "null");
    id keys[] = {STR("bounds"), STR("position"), STR("frame"), STR("contents"), STR("backgroundColor")};
    id vals[] = {null, null, null, null, null};
    id actions = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 5);
    ONE(void, layer, "setActions:", id, actions);
}

static void styleIndicatorStandalone(id button) {
    ONE(void, button, "setAppearance:", id, NULL);
    if (MSG(BOOL, button, "wantsLayer")) {
        id layer = GET(button, "layer");
        ONE(void, layer, "setBackgroundColor:", CGColorRef, NULL);
        ONE(void, layer, "setCornerRadius:", double, 0.);
        ONE(void, layer, "setMasksToBounds:", BOOL, NO);
        ONE(void, layer, "setActions:", id, NULL);
        ONE(void, button, "setWantsLayer:", BOOL, NO);
    }
    ONE(void, button, "setImage:", id, orbitMarkImage(16., true));
    ONE(void, button, "setImagePosition:", long, 1); // NSImageOnly
    ONE(void, button, "setTitle:", id, STR(""));
}

static void styleIndicator(id button, bool standalone) {
    if (standalone) {
        styleIndicatorStandalone(button);
        return;
    }
    ONE(void, button, "setImage:", id, indicatorImage());
    ONE(void, button, "setImagePosition:", long, 2); // NSImageLeft
    ONE(void, button, "setFont:", id, indicatorFont());
    styleIndicatorCapsule(button);
}
