#pragma once
#include "screenshots/capture_tools.h"
#include "screenshots/selection_geometry.h"
#include <Carbon/Carbon.h>
#include <stdbool.h>

static const struct {
    const char *symbol, *tip;
    unsigned short key;
} tools[ButtonCount] = {
    [Grip] = {NULL, "Drag toolbar", 0},
    [SelectTool] = {NULL, "Selection  V", kVK_ANSI_V},
    [Color] = {NULL, "Color and stroke  C", kVK_ANSI_C},
    [Pencil] = {"pencil", "Pencil  P", kVK_ANSI_P},
    [Arrow] = {"arrow.up.right", "Arrow  A", kVK_ANSI_A},
    [Box] = {"rectangle", "Rectangle  R", kVK_ANSI_R},
    [Oval] = {"oval", "Ellipse  O", kVK_ANSI_O},
    [Triangle] = {"triangle", "Triangle  G", kVK_ANSI_G},
    [Diamond] = {"diamond", "Diamond  D", kVK_ANSI_D},
    [Line] = {"line.diagonal", "Line  L", kVK_ANSI_L},
    [SpeechBubble] = {"bubble.left", "Speech Bubble  B", kVK_ANSI_B},
    [Star] = {"star", "Star  S", kVK_ANSI_S},
    [Highlight] = {"highlighter", "Highlighter  H", kVK_ANSI_H},
    [Text] = {"textformat", "Text  T", kVK_ANSI_T},
    [Pixelate] = {"checkerboard.rectangle", "Privacy  X", kVK_ANSI_X},
    [Eraser] = {"eraser", "Eraser  E", kVK_ANSI_E},
    [Number] = {"1.circle", "Number  N", kVK_ANSI_N},
    [Spotlight] = {"sun.max", "Spotlight", 0},
    [Magnifier] = {"plus.magnifyingglass", "Magnifier", 0},
    [Crop] = {"crop", "Crop", 0},
    [ScrollCapture] = {"arrow.up.and.down", "Scrolling capture", 0},
    [Undo] = {"arrow.uturn.backward", "Undo  ⌘Z", 0},
    [Redo] = {"arrow.uturn.forward", "Redo  ⇧⌘Z", 0},
    [Copy] = {"doc.on.doc", "Copy  ⌘C", 0},
    [Close] = {"xmark", "Cancel  Esc", 0},
};

// Toolbar geometry is shared by drawing and hit testing.
static const enum Tool barOrder[] = {Grip,      SelectTool, SelectDivider, Color,  Pencil,        Highlight,
                                     Arrow,     Box,        Text,          Number, Pixelate,      Eraser,
                                     Spotlight, Magnifier,  Separator,     Crop,   ScrollCapture, ScrollDivider,
                                     Undo,      Redo,       Separator2,    Copy,   Close};
static bool isDivider(int button) {
    return button == SelectDivider || button == Separator || button == ScrollDivider || button == Separator2;
}
enum { BarCount = sizeof barOrder / sizeof *barOrder };
static double slotWidth(int tool) { return isDivider(tool) ? 10 : tool == Grip ? 26 : 38; }
static double barWidth(void) {
    double width = 12;
    for (size_t i = 0; i < BarCount; i++)
        width += slotWidth(barOrder[i]);
    return width;
}

static CGRect toolbarSlot(CGRect bar, double offset, int tool, double scale) {
    return CGRectMake(bar.origin.x + offset * scale, bar.origin.y + 3, slotWidth(tool) * scale, 38);
}
static CGRect toolbarButton(CGRect bar, int tool) {
    double x = 6;
    for (int i = 0; i < BarCount; i++) {
        if ((int)barOrder[i] == tool)
            return toolbarSlot(bar, x, tool, bar.size.width / barWidth());
        x += slotWidth(barOrder[i]);
    }
    return CGRectZero;
}
static int toolbarHit(CGRect bar, CGPoint point) {
    if (!CGRectContainsPoint(bar, point))
        return -1;
    double scale = bar.size.width / barWidth();
    double x = 6;
    for (int i = 0; i < BarCount; i++) {
        int tool = barOrder[i];
        if (CGRectContainsPoint(toolbarSlot(bar, x, tool, scale), point))
            return tool;
        x += slotWidth(tool);
    }
    return Grip;
}

static CGRect toolbarFrame(CGRect display, CGRect crop) {
    CGRect bounds = CGRectInset(display, 6, 6);
    double width = fmin(barWidth(), bounds.size.width);
    double y = crop.origin.y - 62;
    if (y < 6)
        y = CGRectGetMaxY(crop) + 62 < CGRectGetMaxY(bounds) ? CGRectGetMaxY(crop) + 18 : 12;
    return moveBox(CGRectMake(CGRectGetMidX(crop) - width / 2, y, width, 44), CGPointZero, bounds);
}

static CGRect toolbarPanel(CGRect display, CGRect bar, CGRect crop, int tool, double width, double height, double gap) {
    CGRect bounds = CGRectInset(display, 6, 6);
    double x = CGRectGetMidX(toolbarButton(bar, tool)) - width / 2;
    CGRect above = CGRectMake(x, CGRectGetMaxY(bar) + gap, width, height);
    CGRect below = CGRectMake(x, bar.origin.y - gap - height, width, height);
    above = moveBox(above, CGPointZero, bounds);
    below = moveBox(below, CGPointZero, bounds);
    if (CGRectGetMaxY(below) <= bar.origin.y - gap &&
        (CGRectGetMinY(above) < CGRectGetMaxY(bar) + gap ||
         (CGRectIntersectsRect(above, crop) && !CGRectIntersectsRect(below, crop))))
        return below;
    return above;
}

static CGRect floatingPanel(CGRect display, CGRect bar, CGRect anchor, double width, double height, double gap) {
    CGRect bounds = CGRectInset(display, 6, 6);
    double x = CGRectGetMidX(anchor) - width / 2;
    CGRect above = CGRectMake(x, CGRectGetMaxY(anchor) + gap, width, height);
    CGRect below = CGRectMake(x, CGRectGetMinY(anchor) - height - gap, width, height);
    CGRect avoid = CGRectInset(bar, -4, -4);
    above = moveBox(above, CGPointZero, bounds);
    below = moveBox(below, CGPointZero, bounds);
    if (!CGRectIntersectsRect(above, avoid) && CGRectGetMinY(above) >= CGRectGetMaxY(anchor) + 4)
        return above;
    if (!CGRectIntersectsRect(below, avoid) && CGRectGetMaxY(below) <= CGRectGetMinY(anchor) - 4)
        return below;
    // When the main toolbar blocks one side, try the far edge before
    // allowing a floating panel to overlap its anchor.
    if (CGRectGetMaxY(avoid) + height <= CGRectGetMaxY(bounds) && CGRectGetMaxY(avoid) > CGRectGetMaxY(anchor)) {
        above.origin.y = CGRectGetMaxY(avoid);
        return above;
    }
    if (CGRectGetMinY(avoid) - height >= CGRectGetMinY(bounds) && CGRectGetMinY(avoid) < CGRectGetMinY(anchor)) {
        below.origin.y = CGRectGetMinY(avoid) - height;
        return below;
    }
    CGRect fallback = CGRectIntersectsRect(above, avoid) ? below : above;
    if (CGRectIntersectsRect(fallback, avoid))
        fallback.origin.y =
            CGRectGetMidY(avoid) < CGRectGetMidY(bounds) ? CGRectGetMaxY(avoid) : CGRectGetMinY(avoid) - height;
    return moveBox(fallback, CGPointZero, bounds);
}
