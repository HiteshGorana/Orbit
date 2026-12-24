#pragma once
#include <dlfcn.h>

static bool hudDisabled;
enum { TopLeft, TopCenter, TopRight };
static long hudPosition = TopCenter;

static bool singleDigit(const char *s) { return ((*s >= '0' && *s <= '9') || *s == 'D') && !s[1]; }
static const char *compactTitle(const char *name) { return !strcasecmp(name, "dev") ? "D" : name; }
static char countdown[16];
static void setTimerTitle(id button);
static char indicatorTitle[32];
static double appliedLen;
void indicator(const char *s) {
    s = managementDisabled ? "" : compactTitle(s);
    char *last = indicatorTitle;
    if (deferIndicator || (!managementDisabled && !strcmp(s, last)))
        return;
    id button = GET(item, "button");
    if (!button)
        return;
    ONE(void, button, "setAccessibilityLabel:", id, STR(managementDisabled ? ORBIT_NAME : s));
    if (managementDisabled) {
        last[0] = 0;
        ONE(void, button, "setTitle:", id, STR(""));
        ONE(void, button, "setImagePosition:", long, 1);
        if (appliedLen) {
            ONE(void, item, "setLength:", double, -1.);
            appliedLen = 0;
        }
        return;
    }
    bool hasSuffix = countdown[0] || scratchpadVisible();
    bool compact = singleDigit(s) && !hasSuffix;
    strlcpy(last, s, sizeof indicatorTitle);
    static double compactLen;
    if (compact) {
        if (!compactLen) {
            ONE(void, button, "setTitle:", id, STR("D"));
            compactLen = ceil(MSG(CGSize, button, "intrinsicContentSize").width) + 12.;
        }
        ONE(void, button, "setTitle:", id, STR(s));
        if (appliedLen != compactLen) {
            ONE(void, item, "setLength:", double, compactLen);
            appliedLen = compactLen;
        }
        return;
    }
    if (hasSuffix)
        setTimerTitle(button);
    else
        ONE(void, button, "setTitle:", id, STR(s));
    if (appliedLen) {
        ONE(void, item, "setLength:", double, -1.);
        appliedLen = 0;
    }
}

static id newPanel(CGRect frame) {
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO); // Borderless, nonactivating, buffered
    // Avoid AppKit's automatic order-in/out animations on this transient panel.
    ONE(void, panel, "setAnimationBehavior:", long, 2); // NSWindowAnimationBehaviorNone
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setIgnoresMouseEvents:", BOOL, YES);
    ONE(void, panel, "setHasShadow:", BOOL, NO);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGStatusWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setAppearance:", id,
        ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, STR("NSAppearanceNameDarkAqua")));
    return panel;
}
static id newPanelView(double width, double height) {
    id view = newGlassView(CGRectMake(0, 0, width, height), UIHud, BehindWindow, 16);
    id layer = GET(view, "layer");
    ONE(void, layer, "setBorderWidth:", double, 1);
    id white = GET(CLS("NSColor"), "whiteColor");
    id border = ONE(id, white, "colorWithAlphaComponent:", double, 0.18);
    ONE(void, layer, "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
    return view;
}
static id activeColor(void) {
    return ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), .60, .80, 1., 1.);
}

static id hud, hudLabel;
static unsigned hudGeneration;
static void dismissHUD(void) {
    hudGeneration++;
    if (hud) {
        ONE(void, hud, "orderOut:", id, NULL);
        MSG(void, hud, "release");
        hud = hudLabel = NULL;
    }
}
static id tilingIcon(id view, double y) {
    id icon = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, GET(GET(item, "button"), "image"));
    ONE(void, icon, "setImageScaling:", long, 3); // NSImageScaleProportionallyUpOrDown
    ONE(void, icon, "setFrame:", CGRect, CGRectMake(16, y - 14, 28, 28));
    ONE(void, view, "addSubview:", id, icon);
    return icon;
}
static id workspaceLabel(id view, id title, CGRect frame, double y) {
    tilingIcon(view, y);
    id label = panelLabel(view, title, frame, activeColor(), 22);
    ONE(void, label, "setFont:", id, ONE(id, CLS("NSFont"), "boldSystemFontOfSize:", double, 22));
    return label;
}
static bool inService(void) { return !strcmp(boundMode, "service"); }
static void restoreServiceHUD(void);
static void resetHUD(void) {
    if (inService())
        restoreServiceHUD();
    else
        dismissHUD();
}
static void presentHUD(id title, int hideMs) {
    if (hudDisabled || captureRunning() || quitting || !GET(GET(item, "button"), "image"))
        return;
    unsigned generation = ++hudGeneration;
    CGRect screen = rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame");
    if (!hud) {
        hud = newPanel(CGRectMake(0, 0, 88, 56));
        id view = newPanelView(88, 56);
        hudLabel = workspaceLabel(view, title, CGRectZero, 28);
        ONE(void, hud, "setContentView:", id, view);
        MSG(void, view, "release");
    } else {
        ONE(void, hudLabel, "setStringValue:", id, title);
    }
    // Keep the same rounded backdrop for quick switches between short labels.
    double nameWidth = ceil(MSG(CGSize, GET(hudLabel, "cell"), "cellSize").width);
    double width = fmin(screen.size.width - 24, fmax(88, 66 + nameWidth));
    double x = round(CGRectGetMidX(screen) - width / 2);
    if (hudPosition == TopLeft)
        x = CGRectGetMinX(screen) + 24;
    else if (hudPosition == TopRight)
        x = CGRectGetMaxX(screen) - width - 24;
    CGRect frame = CGRectMake(x, CGRectGetMaxY(screen) - 80, width, 56);
    if (!CGRectEqualToRect(rect(hud, "frame"), frame))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(hud, sel_registerName("setFrame:display:"), frame, NO);
    ONE(void, hudLabel, "setFrame:", CGRect, CGRectMake(50, 14, width - 66, 28));
    if (!MSG(BOOL, hud, "isVisible"))
        MSG(void, hud, "orderFrontRegardless");
    if (hideMs <= 0)
        return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, hideMs * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (generation == hudGeneration)
          resetHUD();
    });
}
static void queueHUD(id message) {
    if (managementDisabled || hudDisabled || captureRunning())
        return;
    if (message)
        MSG(void, message, "retain");
    unsigned generation = ++hudGeneration;
    dispatch_async(dispatch_get_main_queue(), ^{
      if (message)
          MSG(void, message, "autorelease");
      if (generation != hudGeneration || quitting || !GET(GET(item, "button"), "image"))
          return;
      bool persistent = inService();
      id title = persistent ? STR("Service Mode") : message ? message : STR(compactTitle(cfg.names[current]));
      presentHUD(title, persistent ? 0 : 700);
    });
}
static void restoreServiceHUD(void) {
    if (inService() && !quitting)
        queueHUD(NULL);
}
