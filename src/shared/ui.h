#pragma once
#include "shared/native.h"
#include <stdbool.h>

enum { UIPopover = 6, UIHud = 13 };
enum { BehindWindow = 0, WithinWindow = 1 };

// The caller owns the view. Keep the material active in nonactivating panels.
static inline id newGlassView(CGRect frame, long material, long blending, double radius) {
    id view = ONE(id, GET(CLS("NSVisualEffectView"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, view, "setMaterial:", long, material);
    ONE(void, view, "setBlendingMode:", long, blending);
    ONE(void, view, "setState:", long, 1);
    ONE(void, view, "setWantsLayer:", BOOL, YES);
    if (radius > 0) {
        id layer = GET(view, "layer");
        ONE(void, layer, "setCornerRadius:", double, radius);
        ONE(void, layer, "setMasksToBounds:", BOOL, YES);
    }
    return view;
}

static inline bool uiMotionEnabled(void) {
    return !MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"), "accessibilityDisplayShouldReduceMotion");
}

static inline void uiReveal(id view, double duration) {
    if (!uiMotionEnabled())
        return;
    id animation = ONE(id, CLS("CABasicAnimation"), "animationWithKeyPath:", id, STR("opacity"));
    ONE(void, animation, "setFromValue:", id, ONE(id, CLS("NSNumber"), "numberWithDouble:", double, 0));
    ONE(void, animation, "setDuration:", double, duration);
    ((void (*)(id, SEL, id, id))objc_msgSend)(GET(view, "layer"), sel_registerName("addAnimation:forKey:"), animation,
                                              STR("reveal"));
}

static inline void uiDivider(id view, CGRect frame) {
    id box = ONE(id, GET(CLS("NSBox"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, box, "setBoxType:", long, 2);
    ONE(void, view, "addSubview:", id, box);
    MSG(void, box, "release");
}

static inline id orbitMarkImage(double side, bool purple) {
    // Render at the destination size so AppKit caches the mark at the display's backing scale.
    return ((id (*)(id, SEL, CGSize, BOOL, BOOL (^)(CGRect)))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSize:flipped:drawingHandler:"), CGSizeMake(side, side), NO,
        ^BOOL(CGRect bounds) {
          (void)bounds;
          CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
          CGFloat scale = side / 14.;
          CGContextSaveGState(ctx);
          CGContextScaleCTM(ctx, scale, scale);
          CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
          const CGFloat purpleFill[8] = {.48, .18, .98, 1, .85, .64, 1, 1};
          const CGFloat blueFill[8] = {.28, .70, 1, 1, .65, .89, 1, 1};
          const CGFloat grayTiles[][8] = {
              {.79, .81, .85, 1, 1, 1, 1, 1},
              {.69, .71, .75, 1, .90, .91, .94, 1},
          };
          const CGFloat *fills[3] = {purple ? purpleFill : blueFill, grayTiles[0], grayTiles[1]};
          CGRect tiles[] = {CGRectMake(.25, 1.25, 5.5, 11.5), CGRectMake(7.25, 7.75, 5.5, 5),
                            CGRectMake(7.25, 1.25, 5.5, 5)};
          for (int i = 0; i < 3; i++) {
              CGRect r = tiles[i];
              CGPathRef tile = CGPathCreateWithRoundedRect(r, 1.25, 1.25, NULL);
              CGGradientRef fill = CGGradientCreateWithColorComponents(space, fills[i], NULL, 2);
              CGContextSaveGState(ctx);
              CGContextAddPath(ctx, tile);
              CGContextClip(ctx);
              CGContextDrawLinearGradient(ctx, fill, r.origin, CGPointMake(r.origin.x, CGRectGetMaxY(r)), 0);
              CGContextRestoreGState(ctx);
              CGContextSetRGBStrokeColor(ctx, .08, .15, .25, .42);
              CGContextSetLineWidth(ctx, .5 / scale);
              CGContextAddPath(ctx, tile);
              CGContextStrokePath(ctx);
              CGGradientRelease(fill);
              CGPathRelease(tile);
          }
          CGColorSpaceRelease(space);
          CGContextRestoreGState(ctx);
          return YES;
        });
}

static inline id indicatorImageAtSize(double side) {
#ifdef ORBIT_LOCAL
    return orbitMarkImage(side, true);
#else
    return orbitMarkImage(side, false);
#endif
}

static inline id indicatorImage(void) { return indicatorImageAtSize(14.); }

static inline void uiInstallEditMenu(void) {
    id app = GET(CLS("NSApplication"), "sharedApplication");
    if (!app || GET(app, "mainMenu"))
        return;
    id mainMenu = GET(CLS("NSMenu"), "new");
    id editItem = GET(CLS("NSMenuItem"), "new");
    id editMenu = ONE(id, GET(CLS("NSMenu"), "alloc"), "initWithTitle:", id, STR("Edit"));
    const struct {
        const char *title, *action, *key;
        unsigned long mask;
    } items[] = {
        {"Undo", "undo:", "z", 1UL << 20},
        {"Redo", "redo:", "z", (1UL << 20) | (1UL << 17)},
        {NULL, NULL, NULL, 0},
        {"Cut", "cut:", "x", 1UL << 20},
        {"Copy", "copy:", "c", 1UL << 20},
        {"Paste", "paste:", "v", 1UL << 20},
        {"Select All", "selectAll:", "a", 1UL << 20},
    };
    for (size_t i = 0; i < sizeof items / sizeof *items; i++) {
        if (!items[i].title) {
            ONE(void, editMenu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
            continue;
        }
        id mi = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
            editMenu, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR(items[i].title),
            sel_registerName(items[i].action), STR(items[i].key));
        ONE(void, mi, "setKeyEquivalentModifierMask:", unsigned long, items[i].mask);
    }
    ONE(void, editItem, "setSubmenu:", id, editMenu);
    ONE(void, mainMenu, "addItem:", id, editItem);
    ONE(void, app, "setMainMenu:", id, mainMenu);
    MSG(void, editMenu, "release");
    MSG(void, editItem, "release");
    MSG(void, mainMenu, "release");
}

static inline id panelLabel(id view, id text, CGRect frame, id color, double size) {
    id label = ONE(id, CLS("NSTextField"), "labelWithString:", id, text);
    ONE(void, label, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, size));
    ONE(void, label, "setTextColor:", id, color);
    ONE(void, label, "setLineBreakMode:", long, 4); // Truncate tail
    ONE(void, label, "setFrame:", CGRect, frame);
    if (view)
        ONE(void, view, "addSubview:", id, label);
    return label;
}
