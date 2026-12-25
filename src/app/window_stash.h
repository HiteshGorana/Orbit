#pragma once

enum { StashMaxEdges = 16 };

// All geometry except the panel frames is in AX coordinates.
typedef struct {
    AXUIElementRef ax;
    AXObserverRef observer;
    pid_t pid;
    CGWindowID wid;
    CGRect original, area, shown, tab, parked;
    int edge;
    id icon;
    char tooltip[192];
    bool visible, pinned, optionHid;
    uint64_t pending;
} StashedWindow;

typedef struct {
    CGRect area, restRect, stripRect;
    int edge;
    bool expanded;
    int hovered; // Index into stash.windows[], or -1.
    id panel, logoView, stripView, drawView;
    id tipPanel, tipFx, tipLabel;
} StashEdgeStrip;

static struct {
    StashedWindow windows[WINDOWS];
    int count;
    StashEdgeStrip strips[StashMaxEdges];
    int stripCount;
    unsigned cycle;
    double height;
    bool worker;
    id local, global;
    int pressedIndex;
    uint64_t generation;
    bool reordered;
    pid_t peekingPid;
} stash = {.pressedIndex = -1};

static long stashOption(const char *key, long fallback) {
    id value = field(stashPrefs(), key);
    return value ? MSG(long, value, "longValue") : fallback;
}
static CGRect stashFlip(CGRect box) {
    box.origin.y = CGDisplayBounds(CGMainDisplayID()).size.height - CGRectGetMaxY(box);
    return box;
}
static int stashIndex(AXUIElementRef ax) {
    for (int i = 0; i < stash.count; i++)
        if (CFEqual(ax, stash.windows[i].ax))
            return i;
    return -1;
}
static CGRect stashRestRect(CGRect area, int edge) {
    double x = area.origin.x, y = area.origin.y;
    if (edge == 0)
        return CGRectMake(x + 4., round(CGRectGetMidY(area) - 8.), 16., 16.);
    if (edge == 1)
        return CGRectMake(CGRectGetMaxX(area) - 20., round(CGRectGetMidY(area) - 8.), 16., 16.);
    if (edge == 2)
        return CGRectMake(round(CGRectGetMidX(area) - 8.), y + 4., 16., 16.);
    return CGRectMake(round(CGRectGetMidX(area) - 8.), CGRectGetMaxY(area) - 20., 16., 16.);
}
static CGRect stashStripRect(CGRect area, int edge, int count) {
    if (count <= 0)
        return CGRectZero;
    bool vertical = edge < 2;
    double avail = vertical ? area.size.height : area.size.width;
    double step = fmin(38., (avail - 56.) / count);
    double length = round(step * count + 16.);
    double thickness = 40.;
    double offset = round((avail - length) * 0.5);
    double x = area.origin.x, y = area.origin.y;
    if (edge == 0)
        return CGRectMake(x, y + offset, thickness, length);
    if (edge == 1)
        return CGRectMake(CGRectGetMaxX(area) - thickness, y + offset, thickness, length);
    if (edge == 2)
        return CGRectMake(x + offset, y, length, thickness);
    return CGRectMake(x + offset, CGRectGetMaxY(area) - thickness, length, thickness);
}
static CGRect stashTabRect(CGRect area, int edge, int index, int count, bool icons) {
    (void)icons;
    if (count <= 0)
        return CGRectZero;
    CGRect strip = stashStripRect(area, edge, count);
    bool vertical = edge < 2;
    double step = (vertical ? strip.size.height - 16. : strip.size.width - 16.) / count;
    if (vertical)
        return CGRectMake(strip.origin.x, strip.origin.y + 8. + step * index, strip.size.width, step);
    return CGRectMake(strip.origin.x + 8. + step * index, strip.origin.y, step, strip.size.height);
}
static bool stashStripIsDark(id view) {
    id appearance = view ? GET(view, "effectiveAppearance") : NULL;
    id name = appearance ? GET(appearance, "name") : NULL;
    return name && ONE(BOOL, name, "containsString:", id, STR("Dark"));
}
static StashEdgeStrip *findStashStrip(CGRect area, int edge) {
    for (int i = 0; i < stash.stripCount; i++)
        if (stash.strips[i].edge == edge && CGRectEqualToRect(stash.strips[i].area, area))
            return &stash.strips[i];
    return NULL;
}
static void hideStashTooltip(StashEdgeStrip *strip) {
    if (strip && strip->tipPanel)
        ONE(void, strip->tipPanel, "orderOut:", id, NULL);
}
static void updateStashTooltip(StashEdgeStrip *strip) {
    if (!strip || !strip->expanded || strip->hovered < 0 || strip->hovered >= stash.count || stash.pressedIndex >= 0) {
        hideStashTooltip(strip);
        return;
    }
    StashedWindow *w = &stash.windows[strip->hovered];
    if (!w->tooltip[0]) {
        hideStashTooltip(strip);
        return;
    }
    if (!strip->tipPanel) {
        id p = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
            GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
            CGRectMake(0, 0, 120, 26), 1UL << 7, 2, NO);
        ONE(void, p, "setAnimationBehavior:", long, 2);
        ONE(void, p, "setHidesOnDeactivate:", BOOL, NO);
        ONE(void, p, "setIgnoresMouseEvents:", BOOL, YES);
        ONE(void, p, "setHasShadow:", BOOL, YES);
        ONE(void, p, "setOpaque:", BOOL, NO);
        ONE(void, p, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
        ONE(void, p, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey) + 1);
        ONE(void, p, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
        id fx = newGlassView(CGRectMake(0, 0, 120, 26), UIPopover, BehindWindow, 7.);
        ONE(void, GET(fx, "layer"), "setBorderWidth:", double, 0.5);
        ONE(void, p, "setContentView:", id, fx);
        id lbl = panelLabel(fx, STR(""), CGRectMake(10, 4, 100, 18), uiInkColor(.94), 12.);
        ONE(void, lbl, "setFont:", id,
            ((id (*)(id, SEL, double, double))objc_msgSend)((id)CLS("NSFont"),
                                                            sel_registerName("systemFontOfSize:weight:"), 12., .15));
        MSG(void, fx, "release");
        strip->tipPanel = p;
        strip->tipFx = fx;
        strip->tipLabel = lbl;
    }
    id text = STR(w->tooltip);
    ONE(void, strip->tipLabel, "setStringValue:", id, text);
    CGSize fit = MSG(CGSize, strip->tipLabel, "fittingSize");
    double tw = fmin(280., ceil(fit.width) + 20.);
    double th = 26.;
    CGRect slot = w->tab;
    double tx = 0, ty = 0;
    if (strip->edge == 0) {
        tx = CGRectGetMaxX(strip->stripRect) + 8.;
        ty = round(CGRectGetMidY(slot) - th * 0.5);
    } else if (strip->edge == 1) {
        tx = strip->stripRect.origin.x - tw - 8.;
        ty = round(CGRectGetMidY(slot) - th * 0.5);
    } else if (strip->edge == 2) {
        tx = round(CGRectGetMidX(slot) - tw * 0.5);
        ty = CGRectGetMaxY(strip->stripRect) + 8.;
    } else {
        tx = round(CGRectGetMidX(slot) - tw * 0.5);
        ty = strip->stripRect.origin.y - th - 8.;
    }
    tx = fmax(strip->area.origin.x + 4., fmin(tx, CGRectGetMaxX(strip->area) - tw - 4.));
    ty = fmax(strip->area.origin.y + 4., fmin(ty, CGRectGetMaxY(strip->area) - th - 4.));
    CGRect tipBox = stashFlip(CGRectMake(tx, ty, tw, th));
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(strip->tipPanel, sel_registerName("setFrame:display:"), tipBox, NO);
    ONE(void, strip->tipFx, "setFrame:", CGRect, CGRectMake(0, 0, tw, th));
    ONE(void, strip->tipLabel, "setFrame:", CGRect, CGRectMake(10, 4, tw - 16., 18));
    id appearance = GET(strip->tipPanel, "effectiveAppearance");
    void (^apply)(void) = ^{
      ONE(void, GET(strip->tipFx, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, uiInkColor(.12), "CGColor"));
      ONE(void, strip->tipLabel, "setTextColor:", id, uiInkColor(.94));
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
    MSG(void, strip->tipPanel, "orderFrontRegardless");
}
static void stashStripDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    StashEdgeStrip *strip = NULL;
    for (int i = 0; i < stash.stripCount; i++)
        if (stash.strips[i].drawView == self) {
            strip = &stash.strips[i];
            break;
        }
    if (!strip || !strip->expanded)
        return;
    CGRect bounds = rect(self, "bounds");
    bool dark = stashStripIsDark(self);
    bool contrast = MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldIncreaseContrast");
    bool vertical = strip->edge < 2;
    int total = 0;
    for (int i = 0; i < stash.count; i++)
        if (stash.windows[i].edge == strip->edge && CGRectEqualToRect(stash.windows[i].area, strip->area))
            total++;
    if (!total)
        return;
    double step = (vertical ? bounds.size.height - 16. : bounds.size.width - 16.) / total;
    int rank = 0;
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        if (w->edge != strip->edge || !CGRectEqualToRect(w->area, strip->area))
            continue;
        CGRect slot;
        if (vertical)
            // AppKit bottom-left: rank 0 is at the top of the strip.
            slot = CGRectMake(0, bounds.size.height - 8. - step * (rank + 1), bounds.size.width, step);
        else
            slot = CGRectMake(8. + step * rank, 0, step, bounds.size.height);
        if (i == strip->hovered) {
            double hSide = fmin(34., fmin(slot.size.width, slot.size.height) - 2.);
            CGRect hi = CGRectMake(round(CGRectGetMidX(slot) - hSide * 0.5), round(CGRectGetMidY(slot) - hSide * 0.5),
                                   hSide, hSide);
            id path = ((id (*)(id, SEL, CGRect, double, double))objc_msgSend)(
                (id)CLS("NSBezierPath"), sel_registerName("bezierPathWithRoundedRect:xRadius:yRadius:"), hi, 9., 9.);
            MSG(void, uiInkColor(dark ? (contrast ? .22 : .14) : (contrast ? .18 : .11)), "setFill");
            MSG(void, path, "fill");
            ONE(void, path, "setLineWidth:", double, contrast ? 1. : 0.5);
            MSG(void, uiInkColor(contrast ? .36 : .16), "setStroke");
            MSG(void, path, "stroke");
        }
        id icon = w->icon;
        if (!icon) {
            id running =
                ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, w->pid);
            icon = GET(running, "icon");
        }
        if (icon) {
            double side = fmin(24., fmin(slot.size.width, slot.size.height) - 8.);
            CGRect ir = CGRectMake(round(CGRectGetMidX(slot) - side * 0.5), round(CGRectGetMidY(slot) - side * 0.5),
                                   side, side);
            ((void (*)(id, SEL, CGRect, CGRect, unsigned long, double))objc_msgSend)(
                icon, sel_registerName("drawInRect:fromRect:operation:fraction:"), ir, CGRectZero, 2UL, 1.);
        }
        rank++;
    }
}
static void destroyStashStrip(StashEdgeStrip *strip) {
    if (!strip)
        return;
    if (strip->tipPanel) {
        ONE(void, strip->tipPanel, "orderOut:", id, NULL);
        MSG(void, strip->tipPanel, "autorelease");
    }
    if (strip->panel) {
        ONE(void, strip->panel, "orderOut:", id, NULL);
        MSG(void, strip->panel, "autorelease");
    }
    memset(strip, 0, sizeof *strip);
    strip->hovered = -1;
}
static id stashMaskImage(CGSize size, int edge, double radius) {
    return ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), size, NO, ^BOOL(CGRect b) {
          double w = b.size.width, h = b.size.height;
          double r = fmin(radius, fmin(w, h) * 0.5);
          double rBL = (edge == 1 || edge == 2) ? r : 0.;
          double rBR = (edge == 0 || edge == 2) ? r : 0.;
          double rTL = (edge == 1 || edge == 3) ? r : 0.;
          double rTR = (edge == 0 || edge == 3) ? r : 0.;
          CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
          CGMutablePathRef p = CGPathCreateMutable();
          CGPathMoveToPoint(p, NULL, rBL, 0);
          CGPathAddLineToPoint(p, NULL, w - rBR, 0);
          if (rBR > 0)
              CGPathAddArcToPoint(p, NULL, w, 0, w, rBR, rBR);
          CGPathAddLineToPoint(p, NULL, w, h - rTR);
          if (rTR > 0)
              CGPathAddArcToPoint(p, NULL, w, h, w - rTR, h, rTR);
          CGPathAddLineToPoint(p, NULL, rTL, h);
          if (rTL > 0)
              CGPathAddArcToPoint(p, NULL, 0, h, 0, h - rTL, rTL);
          CGPathAddLineToPoint(p, NULL, 0, rBL);
          if (rBL > 0)
              CGPathAddArcToPoint(p, NULL, 0, 0, rBL, 0, rBL);
          CGPathCloseSubpath(p);
          CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
          CGContextAddPath(ctx, p);
          CGContextFillPath(ctx);
          CGPathRelease(p);
          return YES;
        });
}
static StashEdgeStrip *ensureStashStrip(CGRect area, int edge) {
    StashEdgeStrip *strip = findStashStrip(area, edge);
    if (strip)
        return strip;
    if (stash.stripCount >= StashMaxEdges)
        return NULL;
    strip = &stash.strips[stash.stripCount++];
    memset(strip, 0, sizeof *strip);
    strip->area = area;
    strip->edge = edge;
    strip->hovered = -1;

    Class viewCls = CLS("OrbitStashStripView");
    if (!viewCls) {
        viewCls = objc_allocateClassPair(CLS("NSView"), "OrbitStashStripView", 0);
        class_addMethod(viewCls, sel_registerName("drawRect:"), (IMP)stashStripDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        objc_registerClassPair(viewCls);
    }

    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSPanel"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(0, 0, 28, 28), 1UL << 7, 2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, NO);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setBecomesKeyOnlyIfNeeded:", BOOL, YES);
    ONE(void, panel, "setAcceptsMouseMovedEvents:", BOOL, YES);
    ONE(void, panel, "setAccessibilityLabel:", id, STR("Window Stash"));

    id root = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 28, 28));
    ONE(void, root, "setWantsLayer:", BOOL, YES);
    ONE(void, panel, "setContentView:", id, root);

    // Resting 16x16 Orbit logo (original purple gradient + silver) with subtle adaptive shadow.
    id logo = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, orbitMarkImage(16., true));
    ONE(void, logo, "setImageScaling:", long, 3);
    ONE(void, logo, "setFrame:", CGRect, CGRectMake(6, 6, 16, 16));
    ONE(void, logo, "setWantsLayer:", BOOL, YES);
    id logoLayer = GET(logo, "layer");
    ONE(void, logoLayer, "setShadowColor:", CGColorRef, MSG(CGColorRef, GET(CLS("NSColor"), "blackColor"), "CGColor"));
    ONE(void, logoLayer, "setShadowOpacity:", float, 0.28f);
    ONE(void, logoLayer, "setShadowRadius:", double, 4.);
    ONE(void, logoLayer, "setShadowOffset:", CGSize, CGSizeMake(0, -1.5));
    ONE(void, root, "addSubview:", id, logo);

    // Expanded frosted glass strip flush to the screen edge.
    id fx = newGlassView(CGRectMake(0, 0, 40, 64), UIPopover, BehindWindow, 0.);
    ONE(void, fx, "setHidden:", BOOL, YES);
    ONE(void, root, "addSubview:", id, fx);

    id draw = ONE(id, GET((id)viewCls, "alloc"), "initWithFrame:", CGRect, CGRectMake(0, 0, 40, 64));
    ONE(void, fx, "addSubview:", id, draw);

    MSG(void, draw, "release");
    MSG(void, fx, "release");
    MSG(void, root, "release");

    strip->panel = panel;
    strip->logoView = logo;
    strip->stripView = fx;
    strip->drawView = draw;
    return strip;
}
static void applyStashStripFrame(StashEdgeStrip *strip, bool animate) {
    if (!strip || !strip->panel)
        return;
    CGRect target = strip->expanded ? strip->stripRect : CGRectInset(strip->restRect, -6., -6.);
    CGRect box = stashFlip(target);
    double w = box.size.width, h = box.size.height;

    ONE(void, strip->panel, "setHasShadow:", BOOL, strip->expanded);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(strip->panel, sel_registerName("setFrame:display:"), box, NO);
    id root = GET(strip->panel, "contentView");
    ONE(void, root, "setFrame:", CGRect, CGRectMake(0, 0, w, h));

    if (strip->expanded) {
        ONE(void, strip->logoView, "setHidden:", BOOL, YES);
        ONE(void, strip->stripView, "setHidden:", BOOL, NO);
        ONE(void, strip->stripView, "setFrame:", CGRect, CGRectMake(0, 0, w, h));
        ONE(void, strip->stripView, "setMaskImage:", id, stashMaskImage(CGSizeMake(w, h), strip->edge, 14.));
        ONE(void, strip->drawView, "setFrame:", CGRect, CGRectMake(0, 0, w, h));
        ONE(void, strip->drawView, "setNeedsDisplay:", BOOL, YES);
        if (animate && stashOption("animate", 1))
            uiReveal(strip->stripView, .135);
    } else {
        hideStashTooltip(strip);
        strip->hovered = -1;
        ONE(void, strip->stripView, "setHidden:", BOOL, YES);
        ONE(void, strip->logoView, "setHidden:", BOOL, NO);
        ONE(void, strip->logoView, "setFrame:", CGRect, CGRectMake(6., 6., 16., 16.));
        if (animate && stashOption("animate", 1))
            uiReveal(strip->logoView, .135);
    }
    MSG(void, strip->panel, "orderFrontRegardless");
}
static void setStashStripExpanded(StashEdgeStrip *strip, bool expanded, bool animate) {
    if (!strip || strip->expanded == expanded)
        return;
    strip->expanded = expanded;
    if (!expanded)
        strip->hovered = -1;
    applyStashStripFrame(strip, animate);
}
static void layoutStashTabs(void) {
    stash.height = CGDisplayBounds(CGMainDisplayID()).size.height;
    // Mark all strips and remove those with zero stashed windows.
    for (int s = stash.stripCount - 1; s >= 0; s--) {
        StashEdgeStrip *strip = &stash.strips[s];
        int total = 0;
        for (int i = 0; i < stash.count; i++)
            if (stash.windows[i].edge == strip->edge && CGRectEqualToRect(stash.windows[i].area, strip->area))
                total++;
        if (!total) {
            destroyStashStrip(strip);
            memmove(strip, strip + 1, (size_t)(--stash.stripCount - s) * sizeof *strip);
        }
    }
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        int rank = 0, total = 0;
        for (int j = 0; j < stash.count; j++)
            if (w->edge == stash.windows[j].edge && CGRectEqualToRect(w->area, stash.windows[j].area)) {
                total++;
                rank += j < i;
            }
        w->tab = stashTabRect(w->area, w->edge, rank, total, true);
        StashEdgeStrip *strip = ensureStashStrip(w->area, w->edge);
        if (strip) {
            strip->restRect = stashRestRect(w->area, w->edge);
            strip->stripRect = stashStripRect(w->area, w->edge, total);
        }
    }
    for (int s = 0; s < stash.stripCount; s++) {
        applyStashStripFrame(&stash.strips[s], false);
        updateStashTooltip(&stash.strips[s]);
    }
}
static void cancelStashDelay(void) {
    for (int i = 0; i < stash.count; i++)
        stash.windows[i].pending = 0;
}
static void removeStash(int index) {
    StashedWindow *w = &stash.windows[index];
    if (stash.pressedIndex == index)
        stash.pressedIndex = -1;
    else if (stash.pressedIndex > index)
        stash.pressedIndex--;
    if (w->observer) {
        AXObserverRemoveNotification(w->observer, w->ax, kAXUIElementDestroyedNotification);
        bool shared = false;
        for (int i = 0; i < stash.count; i++)
            if (i != index && stash.windows[i].observer == w->observer)
                shared = true;
        if (!shared)
            CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(w->observer), kCFRunLoopCommonModes);
        CFRelease(w->observer);
    }
    if (w->icon)
        MSG(void, w->icon, "release");
    discard(w->pid, w->wid);
    CFRelease(w->ax);
    memmove(w, w + 1, (size_t)(--stash.count - index) * sizeof *w);
    for (int s = 0; s < stash.stripCount; s++) {
        if (stash.strips[s].hovered == index)
            stash.strips[s].hovered = -1;
        else if (stash.strips[s].hovered > index)
            stash.strips[s].hovered--;
    }
    if (!stash.count) {
        stash.cycle = 0;
        stash.pressedIndex = -1;
        for (int s = stash.stripCount - 1; s >= 0; s--)
            destroyStashStrip(&stash.strips[s]);
        stash.stripCount = 0;
        if (stash.local)
            ONE(void, CLS("NSEvent"), "removeMonitor:", id, stash.local);
        if (stash.global)
            ONE(void, CLS("NSEvent"), "removeMonitor:", id, stash.global);
        stash.local = stash.global = NULL;
    } else
        layoutStashTabs();
}
static bool stashMove(StashedWindow *w, CGRect target, bool parking) {
    CGRect before, actual;
    if (!w->visible && !CGRectIsEmpty(w->parked))
        before = w->parked;
    else if (!readWindowFrame(w->ax, &before))
        return false;
    if (!CGRectEqualToRect(before, target) && !applySnapshotFrame(w->ax, before, target, w->area))
        return false;
    if (!readWindowFrame(w->ax, &actual))
        return false;
    // AppKit can clamp the title bar vertically. Only the outside x boundary matters.
    if (parking) {
        if (actual.origin.x < target.origin.x - 2)
            return false;
        w->parked = actual;
        return true;
    }
    w->parked = CGRectZero;
    w->shown = actual;
    return fabs(actual.origin.x - target.origin.x) < 4 && fabs(actual.origin.y - target.origin.y) < 4;
}
static bool hideStash(StashedWindow *w) {
    CGRect areas[SPACES], park = w->shown;
    int n = screens(areas);
    if (!n)
        return false;
    park.origin = parkingCorner(areas, n);
    if (!stashMove(w, park, true))
        return false;
    w->pending = 0;
    w->visible = w->pinned = false;
    if (stash.peekingPid == w->pid)
        stash.peekingPid = 0;
    StashEdgeStrip *strip = findStashStrip(w->area, w->edge);
    if (strip && strip->drawView)
        ONE(void, strip->drawView, "setNeedsDisplay:", BOOL, YES);
    return true;
}
static void showStash(StashedWindow *w, bool pin) {
    w->pending = 0;
    if (!w->visible) {
        CGRect area = w->area;
        CGRect box = restoredFrame(relativeFrame(w->original, area), area);
        if (w->edge == 0)
            box.origin.x = area.origin.x + fmin(46, area.size.width - box.size.width);
        if (w->edge == 1)
            box.origin.x = fmax(area.origin.x, CGRectGetMaxX(area) - box.size.width - 46);
        if (w->edge == 2)
            box.origin.y = area.origin.y + fmin(46, area.size.height - box.size.height);
        if (w->edge == 3)
            box.origin.y = fmax(area.origin.y, CGRectGetMaxY(area) - box.size.height - 46);
        if (!stashMove(w, box, false))
            return;
        w->visible = true;
        // Keep the edge strip expanded while interacting with a revealed window.
        StashEdgeStrip *strip = findStashStrip(w->area, w->edge);
        if (strip && !strip->expanded)
            setStashStripExpanded(strip, true, true);
        // Activate the window's app so a hovered stash pops in front of any other app.
        id running = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, w->pid);
        if (!pin)
            stash.peekingPid = w->pid;
        if (running)
            ONE(BOOL, running, "activateWithOptions:", unsigned long, 1UL << 1);
        AXUIElementPerformAction(w->ax, kAXRaiseAction);
    }
    if (pin && stash.peekingPid == w->pid)
        stash.peekingPid = 0;
    w->pinned |= pin;
}
static bool restoreStash(int index, bool displaysChanged) {
    StashedWindow *w = &stash.windows[index];
    CGRect target = w->original;
    if (displaysChanged) {
        CGRect areas[SPACES];
        int n = screens(areas);
        if (!n)
            return false;
        int best = displayForFrame(target, areas, n);
        w->area = areas[best < 0 ? 0 : best];
        target = restoredFrame(relativeFrame(target, w->area), w->area);
        w->original = target;
    }
    w->parked = CGRectZero;
    if (!stashMove(w, target, false)) {
        CFTypeRef role = NULL;
        AXError error = AXUIElementCopyAttributeValue(w->ax, kAXRoleAttribute, &role);
        if (role)
            CFRelease(role);
        if (error != kAXErrorInvalidUIElement)
            return false;
    }
    removeStash(index);
    return true;
}
static bool restoreStashes(bool displaysChanged) {
    cancelStashDelay();
    for (int i = stash.count - 1; i >= 0; i--)
        restoreStash(i, displaysChanged);
    if (stash.count) {
        layoutStashTabs();
        return false;
    }
    if (stash.worker) {
        stash.worker = false;
        return stopRecovery();
    }
    return true;
}
static void collapseIdleStrips(CGPoint p) {
    for (int s = 0; s < stash.stripCount; s++) {
        StashEdgeStrip *strip = &stash.strips[s];
        if (!strip->expanded || stash.pressedIndex >= 0)
            continue;
        if (CGRectContainsPoint(CGRectInset(strip->stripRect, -6., -6.), p))
            continue;
        bool anyVisible = false;
        for (int i = 0; i < stash.count; i++)
            if (stash.windows[i].visible && stash.windows[i].edge == strip->edge &&
                CGRectEqualToRect(stash.windows[i].area, strip->area)) {
                anyVisible = true;
                break;
            }
        if (!anyVisible)
            setStashStripExpanded(strip, false, true);
    }
}
static void stashDelay(StashedWindow *w, bool hide) {
    if (w->pending)
        return;
    uint64_t generation = w->pending = ++stash.generation;
    long delay = stashOption(hide ? "hide" : "reveal", 3);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay * 100 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (sessionLocked || quitting)
          return;
      for (int i = 0; i < stash.count; i++) {
          StashedWindow *entry = &stash.windows[i];
          if (entry->pending != generation)
              continue;
          entry->pending = 0;
          if (hide) {
              if (!entry->pinned && hideStash(entry)) {
                  CGPoint cur = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
                  cur.y = stash.height - cur.y;
                  collapseIdleStrips(cur);
              }
          } else
              showStash(entry, false);
          break;
      }
    });
}
static void stashPointerWithFlags(long type, CGPoint p, bool option) {
    // Expand resting edge logo on hover without accidentally activating a window on that frame.
    bool justExpanded = false;
    for (int s = 0; s < stash.stripCount; s++) {
        StashEdgeStrip *strip = &stash.strips[s];
        if (!strip->expanded && type == 5 && !option &&
            CGRectContainsPoint(CGRectInset(strip->restRect, -4., -4.), p)) {
            setStashStripExpanded(strip, true, true);
            justExpanded = true;
        }
    }

    int hitIdx = -1;
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        StashEdgeStrip *strip = findStashStrip(w->area, w->edge);
        if (strip && strip->expanded && CGRectContainsPoint(w->tab, p)) {
            hitIdx = i;
            break;
        }
    }
    StashedWindow *hit = hitIdx >= 0 ? &stash.windows[hitIdx] : NULL;
    StashedWindow *pressed =
        (stash.pressedIndex >= 0 && stash.pressedIndex < stash.count) ? &stash.windows[stash.pressedIndex] : NULL;

    // Update hover highlight and native tooltip on each expanded strip.
    for (int s = 0; s < stash.stripCount; s++) {
        StashEdgeStrip *strip = &stash.strips[s];
        int nextHover = (hit && hit->edge == strip->edge && CGRectEqualToRect(hit->area, strip->area)) ? hitIdx : -1;
        if (strip->hovered != nextHover) {
            strip->hovered = nextHover;
            if (strip->expanded && strip->drawView)
                ONE(void, strip->drawView, "setNeedsDisplay:", BOOL, YES);
            updateStashTooltip(strip);
        }
    }

    if (justExpanded)
        return;

    if (type == 1) {
        stash.pressedIndex = hitIdx;
        stash.reordered = false;
        if (hitIdx >= 0) {
            StashEdgeStrip *strip = findStashStrip(hit->area, hit->edge);
            hideStashTooltip(strip);
        }
    }
    if (type == 6 && pressed && hit && hit != pressed && hit->edge == pressed->edge &&
        CGRectEqualToRect(hit->area, pressed->area)) {
        StashedWindow tmp = *pressed;
        *pressed = *hit;
        *hit = tmp;
        stash.pressedIndex = hitIdx;
        stash.reordered = true;
        layoutStashTabs();
        return;
    }
    if (type == 2) {
        if (pressed && pressed == hit && !stash.reordered)
            showStash(hit, true);
        stash.pressedIndex = -1;
    }
    if (option && hit && hit->visible && stash.pressedIndex < 0 && type != 6) {
        if (hideStash(hit))
            hit->optionHid = true;
    }
    // Leaving one tab and entering another can start two independent delays.
    for (int i = 0; i < stash.count; i++) {
        StashedWindow *w = &stash.windows[i];
        if (hit != w)
            w->optionHid = false;
        bool inside = w->visible && CGRectContainsPoint(w->shown, p);
        if (type == 1 && inside && !hit)
            w->pinned = true;
        if (w->visible && !w->pinned && !inside && w != hit)
            stashDelay(w, true);
        else if (!w->visible && hit == w && !option && !w->optionHid && stash.pressedIndex < 0 && type != 6 &&
                 type != 12)
            stashDelay(w, false);
        else
            w->pending = 0;
    }
    collapseIdleStrips(p);
}
static inline void stashPointer(long type, CGPoint p) { stashPointerWithFlags(type, p, false); }
static void stashEvent(id event) {
    if (quitting || sessionLocked)
        return;
    long type = MSG(long, event, "type");
    if (type == 10) {
        if (MSG(unsigned short, event, "keyCode") != kVK_Escape)
            return;
        cancelStashDelay();
        for (int i = 0; i < stash.count; i++)
            if (stash.windows[i].visible && !stash.windows[i].pinned)
                hideStash(&stash.windows[i]);
        CGPoint cur = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
        cur.y = stash.height - cur.y;
        collapseIdleStrips(cur);
        return;
    }
    unsigned long flags = MSG(unsigned long, event, "modifierFlags");
    bool option = (flags & (1UL << 19)) != 0;
    CGPoint p = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    p.y = stash.height - p.y;
    stashPointerWithFlags(type, p, option);
}
static void watchStash(void) {
    if (stash.local)
        return;
    unsigned long mask = (1UL << 1) | (1UL << 2) | (1UL << 5) | (1UL << 6) | (1UL << 10) | (1UL << 12);
    stash.local = ((id (*)(id, SEL, unsigned long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"), mask, ^id(id ev) {
          stashEvent(ev);
          return ev;
        });
    stash.global = ((id (*)(id, SEL, unsigned long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"), mask, ^(id ev) {
          stashEvent(ev);
        });
}
static void stashNotification(AXObserverRef observer, AXUIElementRef ax, CFStringRef name, void *context) {
    (void)observer;
    (void)context;
    int i = stashIndex(ax);
    if (i < 0)
        return;
    if (CFEqual(name, kAXUIElementDestroyedNotification))
        removeStash(i);
    else if (!sessionLocked && !quitting && !stash.windows[i].visible) {
        // Background AXRaise can emit a delayed focus notification after a peek.
        id front = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
        if (MSG(pid_t, front, "processIdentifier") == stash.windows[i].pid)
            showStash(&stash.windows[i], true);
    }
}
static void stashActivated(pid_t pid) {
    if (stash.peekingPid == pid) {
        stash.peekingPid = 0;
        return;
    }
    for (int i = 0; i < stash.count; i++)
        if (stash.windows[i].pid == pid) {
            AXUIElementRef ax = copyFocusedWindow();
            if (ax) {
                int index = stashIndex(ax);
                if (index >= 0)
                    showStash(&stash.windows[index], true);
                CFRelease(ax);
            }
            break;
        }
}
static void stashFormatTooltip(char *out, size_t size, id appName, id winTitle) {
    const char *appStr = appName ? MSG(const char *, appName, "UTF8String") : NULL;
    const char *winStr = winTitle ? MSG(const char *, winTitle, "UTF8String") : NULL;
    if (appStr && *appStr && winStr && *winStr && strcmp(appStr, winStr))
        snprintf(out, size, "%s — %s", appStr, winStr);
    else if (winStr && *winStr)
        strlcpy(out, winStr, size);
    else if (appStr && *appStr)
        strlcpy(out, appStr, size);
    else
        out[0] = 0;
}
static void stashCandidate(AXUIElementRef ax, CGRect original, CGRect area, int edge, id row) {
    int existing = stashIndex(ax);
    if (existing < 0 && stash.count >= WINDOWS)
        return;
    pid_t pid;
    if (AXUIElementGetPid(ax, &pid) || pid == getpid() || pid <= 0)
        return;
    id appInfo = ONE(id, CLS("NSRunningApplication"), "runningApplicationWithProcessIdentifier:", pid_t, pid);
    if (!appInfo || MSG(long, appInfo, "activationPolicy") != 0)
        return;
    CGRect frame;
    CFStringRef title = NULL;
    bool minimized = false;
    CGWindowID wid;
    id label;
    if (row) {
        wid = (CGWindowID)integerField(row, "window");
        label = field(row, "title");
        frame = original;
    } else {
        if (!snapshotFrame(ax, &frame, &wid, &title, &minimized))
            return;
        label = GET((id)title, "autorelease");
    }
    if (minimized)
        return;
    if (CGRectIsEmpty(original))
        original = frame;
    if (CGRectIsEmpty(area)) {
        CGRect list[SPACES];
        int n = screens(list), best = displayForFrame(frame, list, n);
        if (best < 0)
            return;
        area = list[best];
    }
    int count = 1;
    for (int i = 0; i < stash.count; i++)
        if (i != existing && stash.windows[i].edge == edge && CGRectEqualToRect(stash.windows[i].area, area))
            count++;
    if ((edge < 2 ? area.size.height : area.size.width) < 80 + count * 24)
        return;
    if (existing >= 0) {
        // Reuse the entry and keep the recovery frame from the first stash.
        StashedWindow *entry = &stash.windows[existing];
        if (!entry->visible || !hideStash(entry))
            return;
        entry->edge = edge;
        entry->area = area;
        layoutStashTabs();
        return;
    }
    if (!stash.worker && !(stash.worker = startRecovery(stop)))
        return;
    if (!remember(pid, wid, original))
        return;
    StashedWindow *w = &stash.windows[stash.count++];
    *w = (StashedWindow){
        .ax = CFRetain(ax), .pid = pid, .wid = wid, .area = area, .original = original, .shown = frame, .edge = edge};
    id icon = GET(appInfo, "icon");
    if (icon)
        w->icon = MSG(id, icon, "retain");
    stashFormatTooltip(w->tooltip, sizeof w->tooltip, GET(appInfo, "localizedName"), label);
    for (int i = 0; i < stash.count - 1; i++)
        if (stash.windows[i].pid == pid && stash.windows[i].observer) {
            w->observer = (AXObserverRef)CFRetain(stash.windows[i].observer);
            break;
        }
    if (!w->observer && !AXObserverCreate(pid, stashNotification, &w->observer)) {
        AXUIElementRef application = AXUIElementCreateApplication(pid);
        AXObserverAddNotification(w->observer, application, kAXFocusedWindowChangedNotification, NULL);
        CFRelease(application);
        CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(w->observer), kCFRunLoopCommonModes);
    }
    if (w->observer)
        AXObserverAddNotification(w->observer, ax, kAXUIElementDestroyedNotification, NULL);
    if (!hideStash(w) && restoreStash(stash.count - 1, false))
        return;
    layoutStashTabs();
    StashEdgeStrip *strip = findStashStrip(w->area, w->edge);
    if (strip && stashOption("animate", 1))
        uiReveal(strip->expanded ? strip->stripView : strip->logoView, .135);
    watchStash();
}
static void stashWindow(AXUIElementRef ax, CGRect original, CGRect area, int edge) {
    stashCandidate(ax, original, area, edge, NULL);
}
static int stashEdge(CGPoint point, CGRect area, double distance) {
    double gaps[] = {fabs(point.x - area.origin.x), fabs(point.x - CGRectGetMaxX(area)), fabs(point.y - area.origin.y),
                     fabs(point.y - CGRectGetMaxY(area))};
    int edge = -1;
    for (int i = 0; i < 4; i++)
        if (gaps[i] <= distance) {
            distance = gaps[i];
            edge = i;
        }
    return edge;
}
static unsigned stashModifier;
static double stashDistance;
static bool handleStashDrag(AXUIElementRef ax, CGRect original, CGPoint point, unsigned mods, bool commit,
                            CGRect *preview, const CGRect *areas, int n) {
    if (!(mods & stashModifier)) {
        int index = commit ? stashIndex(ax) : -1;
        if (commit && index >= 0) {
            CGRect current;
            if (readWindowFrame(ax, &current) &&
                hypot(current.origin.x - original.origin.x, current.origin.y - original.origin.y) > 18)
                removeStash(index);
        }
        return false;
    }
    for (int i = 0; i < n; i++) {
        CGRect a = areas[i];
        // Reserve the menu bar and Dock. Do not arm a seam between adjacent displays.
        if (!CGRectContainsPoint(a, point))
            continue;
        int edge = stashEdge(point, a, stashDistance);
        if (edge < 0)
            break;
        CGPoint beyond = point;
        if (edge < 2)
            beyond.x = edge ? CGRectGetMaxX(a) + 1 : a.origin.x - 1;
        else
            beyond.y = edge == 3 ? CGRectGetMaxY(a) + 1 : a.origin.y - 1;
        for (int j = 0; j < n; j++)
            if (j != i && CGRectContainsPoint(areas[j], beyond))
                return true;
        if (commit) {
            stashWindow(ax, original, a, edge);
        } else if (edge < 2)
            *preview = CGRectMake(edge ? CGRectGetMaxX(a) - 3 : a.origin.x, a.origin.y + 10, 3, a.size.height - 20);
        else
            *preview = CGRectMake(a.origin.x + 10, edge == 3 ? CGRectGetMaxY(a) - 3 : a.origin.y, a.size.width - 20, 3);
        break;
    }
    return true;
}
static void stashCommand(unsigned action) {
    if (!snappingEnabled || !stashEnabled() || sessionLocked || quitting)
        return;
    if (action == 8) {
        restoreStashes(false);
        return;
    }
    if (action == 6) {
        cancelStashDelay();
        if (stash.count) {
            for (int i = 0; i < stash.count; i++)
                if (stash.windows[i].visible && !stash.windows[i].pinned)
                    hideStash(&stash.windows[i]);
            showStash(&stash.windows[stash.cycle++ % stash.count], false);
        }
        return;
    }
    AXUIElementRef focused = copyFocusedWindow();
    if (!focused)
        return;
    int index = stashIndex(focused);
    if (action == 7) {
        CGRect areas[SPACES];
        int n = screens(areas);
        CFMutableArrayRef elements = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
        id rows = captureLayoutRows(NULL, elements, areas, n);
        id identifiers[SPACES];
        for (int i = 0; i < n; i++)
            identifiers[i] = screenIdentifier(i);
        for (CFIndex i = 0; i < CFArrayGetCount(elements); i++) {
            AXUIElementRef ax = CFArrayGetValueAtIndex(elements, i);
            if (CFEqual(ax, focused) || !n)
                continue;
            id row = at(rows, i);
            CGRect area = areas[layoutDisplay(row, identifiers, n)];
            CGRect ratio = layoutRect(row);
            CGRect original =
                CGRectMake(round(area.origin.x + area.size.width * ratio.origin.x),
                           round(area.origin.y + area.size.height * ratio.origin.y),
                           round(area.size.width * ratio.size.width), round(area.size.height * ratio.size.height));
            stashCandidate(ax, original, area, 1, row);
        }
        CFRelease(elements);
    } else if (index >= 0 && (action == 4 || action == 5))
        restoreStash(index, false);
    else if (action <= 4)
        stashWindow(focused, CGRectZero, CGRectZero, action == 4 ? 1 : (int)action);
    CFRelease(focused);
}
