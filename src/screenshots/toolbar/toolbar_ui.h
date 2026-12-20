#pragma once

#include "screenshots/toolbar/markers_strokes.h"
#include "screenshots/toolbar/context.h"
static id centeredLabel(id parent, CGRect box, const char *text) {
    id label = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(text));
    ONE(void, label, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, PopupFont));
    ONE(void, label, "setAlignment:", long, TARGET_ABI_USES_IOS_VALUES ? 1 : 2);
    ONE(void, label, "setFrame:", CGRect, CGRectMake(box.origin.x, CGRectGetMidY(box) - 9, box.size.width, 18));
    ONE(void, parent, "addSubview:", id, label);
    return label;
}
static void syncCrop(void) {
    if (!editor.choosingRatio && editor.ratioPanel) {
        MSG(void, editor.ratioPanel, "removeFromSuperview");
        editor.ratioPanel = NULL;
    }
    if (!editor.cropping) {
        if (editor.cropPanel)
            MSG(void, editor.cropPanel, "removeFromSuperview");
        editor.cropPanel = NULL;
        return;
    }
    CGRect frame = choicePanel(Crop, 5);
    if (!editor.cropPanel) {
        id panel = editor.cropPanel = popupPanel(editor.active->view, frame);
        const char *tips[] = {"Aspect ratio", "Reset crop", "Apply crop (Return)", "Cancel crop (Esc)"};
        const char *icons[] = {"chevron.down", "arrow.counterclockwise", "checkmark", "xmark"};
        for (int i = 0; i < 4; i++) {
            CGRect box = cropControl(CropRatio + i);
            id tile = editor.cropButtons[i] = imageView(panel, CGRectInset(box, 2, 1), tips[i], PopupTileRadius);
            if (i)
                setTint(imageView(panel, CGRectMake(box.origin.x, 12, 1, 20), NULL, 0), DividerTint);
            else {
                box.size.width -= 18;
                editor.ratioLabel = centeredLabel(panel, box, cropPresets[editor.ratio].label);
                tile = imageView(panel, CGRectMake(64, 12, 16, 20), tips[i], 0);
            }
            ONE(void, tile, "setImage:", id, toolSymbol(tile, icons[i], tips[i], i ? PopupIcon : 10));
            ONE(void, tile, "setContentTintColor:", id,
                GET(CLS("NSColor"), i == 2 ? "controlAccentColor" : "labelColor"));
        }
    } else if (!CGRectEqualToRect(rect(editor.cropPanel, "frame"), frame))
        ONE(void, editor.cropPanel, "setFrame:", CGRect, frame);
    if (editor.choosingRatio) {
        CGRect row = floatingRect(frame, 336, 36, PopupGap);
        if (!editor.ratioPanel) {
            id panel = editor.ratioPanel = popupPanel(editor.active->view, row);
            for (int i = 0; i < RatioCount; i++) {
                CGRect box = cropControl(RatioFirst + i);
                editor.cropButtons[4 + i] =
                    imageView(panel, CGRectInset(box, 1, 1), cropPresets[i].label, PopupTileRadius);
                centeredLabel(panel, box, cropPresets[i].label);
                updateTint(RatioFirst + i);
            }
        } else
            ONE(void, editor.ratioPanel, "setFrame:", CGRect, row);
    }
    updateTint(CropRatio);
}
static void syncStylePanel(void);
static void syncToolbar(void) {
    Surface *screen = editor.active;
    if (!screen || !screen->image)
        return;
    syncStylePanel();
    syncContext();
    syncMarkers();
    syncStrokeMenu();
    syncFormat();
    syncCrop();
    if (editor.gesture == SelectArea || CGRectIsEmpty(editor.crop)) {
        if (!editor.toolbar)
            return;
        MSG(void, editor.shapePanel, "removeFromSuperview");
        MSG(void, editor.toolbar, "removeFromSuperview");
        editor.shapePanel = editor.toolbar = NULL;
        return;
    }
    if (!editor.toolbar) {
        editor.toolbar = makeGlass(screen->view, editor.bar, PopupHeight / 2, true);
        for (int slot = 0; slot < BarCount; slot++) {
            int i = barOrder[slot];
            CGRect frame = CGRectOffset(buttonRect(i), -editor.bar.origin.x, -editor.bar.origin.y);
            if (i == Color)
                frame = CGRectMake(CGRectGetMidX(frame) - 10, 12, 20, 20);
            else if (isDivider(i))
                frame = CGRectMake(floor(CGRectGetMidX(frame)), 13, 1, 18);
            else
                frame = CGRectInset(frame, 2, 2);
            editor.buttons[i] = toolView(editor.toolbar, frame, i, i == Box);
            if (isDivider(i))
                setTint(editor.buttons[i], DividerTint);
        }
        editor.toolbarColor = -1;
    }
    if (!CGRectEqualToRect(rect(editor.toolbar, "frame"), editor.bar))
        ONE(void, editor.toolbar, "setFrame:", CGRect, editor.bar);
    for (int slot = 0; slot < BarCount; slot++) {
        int i = barOrder[slot];
        if (isDivider(i))
            continue;
        if (i == Color) {
            updateSwatch(editor.buttons[i], &editor.toolbarColor);
            continue;
        }
        updateTint(i == Box ? Shapes : i);
    }
    ONE(void, editor.buttons[Grip], "setAlphaValue:", double, .48);
    ONE(void, editor.buttons[Undo], "setAlphaValue:", double, editor.drawing.undo ? 1 : .38);
    ONE(void, editor.buttons[Redo], "setAlphaValue:", double, editor.drawing.redo ? 1 : .38);
    if (editor.shapes) {
        if (!editor.shapePanel) {
            CGRect panel = shapeRect();
            editor.shapePanel = popupPanel(screen->view, panel);
            for (int i = Box; i <= Star; i++) {
                CGRect frame = CGRectOffset(shapeChoice(i), -panel.origin.x, -panel.origin.y);
                editor.choices[i - Box] = toolView(editor.shapePanel, CGRectInset(frame, 2, 1), i, false);
            }
        }
        for (int i = Box; i <= Star; i++)
            updateTint(i);
    } else if (editor.shapePanel) {
        MSG(void, editor.shapePanel, "removeFromSuperview");
        editor.shapePanel = NULL;
    }
}
#include "screenshots/toolbar/palette.h"
#include "screenshots/toolbar/effects.h"
static id formatMenu(int button) {
    id menu = GET(GET(CLS("NSMenu"), "alloc"), "init");
    const char *advanced[] = {"Tight Spacing", "Normal Spacing", "Loose Spacing", "Reset Formatting"};
    int count = button == SizeChoice   ? (int)(sizeof pointSizes / sizeof *pointSizes)
                : button == FontChoice ? FaceCount
                                       : ResetTag + 1;
    for (int i = 0; i < count; i++) {
        char number[12];
        int tag = i;
        const char *title;
        int format = currentFormat();
        bool active;
        if (button == SizeChoice) {
            tag = pointSizes[i];
            snprintf(number, sizeof number, "%d", tag);
            title = number;
            active = round(currentSize()) == tag;
        } else if (button == FontChoice) {
            title = faces[i].family;
            active = (format & FaceMask) == i;
        } else {
            title = advanced[i];
            active = i == spacingTag(format);
        }
        id item = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
            menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"), STR(title),
            sel_registerName("chooseFormat:"), STR(""));
        ONE(void, item, "setTarget:", id, editor.formatButtons[button - FontChoice]);
        ONE(void, item, "setTag:", long, tag);
        ONE(void, item, "setState:", long, active);
    }
    return menu;
}
