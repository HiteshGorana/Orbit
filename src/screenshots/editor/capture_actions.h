#pragma once

#include "screenshots/editor/style_actions.h"
#include "screenshots/editor/selection_actions.h"
static void perform(int button) {
    if (editor.cropping && button != Grip && button != Panel && !isDivider(button)) {
        if (button == Crop || (button >= CropRatio && button < RatioEnd)) {
            cropAction(button);
            return;
        }
        if (button == Undo || button == Redo) {
            cropAction(CropCancel);
            return;
        }
        cropAction(CropApply);
    }
    if (button >= FontChoice && button <= MoreChoice) {
        if (button == BoldChoice || button == ItalicChoice)
            applyFormat(currentFormat() ^ (button == BoldChoice ? BoldFace : ItalicFace), currentSize());
        else {
            id menu = formatMenu(button);
            CGRect box = formatChoice(button);
            editor.trackingMenu = true;
            ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
                menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL,
                CGPointMake(box.origin.x, box.origin.y - 6), editor.active->view);
            editor.trackingMenu = false;
            MSG(void, menu, "release");
        }
        return;
    }
    if (editor.erasePreview)
        hoverEraser(CGPointZero, false);
    if (button >= EffectFirst && button <= EffectDelete) {
        effectAction(button, editor.start.x);
        return;
    }
    if (button == EraserSize) {
        editor.gesture = AdjustEraser;
        adjustEraser(editor.start.x);
        return;
    }
    if (button >= EditStyle && button < LayerItem + LayerCount) {
        selectionAction(button);
        return;
    }
    if (button == Panel || ((lockedSelection() || editor.tool == Eraser || effectTool(styleTool())) && button == Color))
        return;
    editor.layers = false;
    if (button == Arrow || button == Pencil || button == Eraser) {
        showStrokeMenu(button, editor.strokeMenu != (enum Tool)button);
        return;
    }
    enum Tool menu = editor.strokeMenu;
    int count = strokeCount();
    editor.strokeMenu = Grip;
    if (menu && button >= StrokeIcon && button < StrokeIcon + count) {
        if (menu == Eraser) {
            eraserPrefs.stroke = button - StrokeIcon;
            redraw(editor.active);
            return;
        }
        if (menu == Pencil) {
            pencilPref = button - StrokeIcon;
            Mark *mark = editor.drawing.selected;
            if (mark && mark->shape.tool == Pencil) {
                if (measuring(mark->shape) != (pencilPref == MeasurePixels))
                    editor.drawing.selected = NULL;
                else if (mark->shape.pencilMode != pencilPref) {
                    revise(&editor.drawing, mark);
                    mark->shape.pencilMode = pencilPref;
                }
            }
            redraw(editor.active);
            return;
        }
        arrowPref = button - StrokeIcon;
        Mark *mark = editor.drawing.selected;
        if (mark && mark->shape.tool == Arrow && mark->shape.arrowStyle != arrowPref) {
            revise(&editor.drawing, mark);
            mark->shape.arrowStyle = arrowPref;
            fitBend(&mark->shape, editor.crop);
        }
        redraw(editor.active);
        return;
    }
    if (button == Pixelate) {
        showPrivacy(!editor.privacy);
        return;
    }
    if (button >= PrivacyIcon && button <= Strength) {
        privacyAction(button, editor.start.x);
        return;
    }
    editor.privacy = false;
    if (button >= MarkerIcon && button <= MarkerReset) {
        markerAction(button);
        return;
    }
    if (button == Number) {
        showMarkers(!editor.markers);
        return;
    }
    editor.markers = false;
    if (button == Shapes) {
        editor.shapes = !editor.shapes;
        editor.palette = false;
        redraw(editor.active);
        return;
    }
    if (button >= ButtonCount) {
        if (button == Slider && styleTool() != Pixelate)
            editor.gesture = AdjustOpacity;
        applyStyle(button, editor.start.x);
        return;
    }
    Drawing *drawing = &editor.drawing;
    editor.shapes = false;
    bool palette = editor.palette;
    editor.palette = false;
    if (button == Crop) {
        drawing->selected = NULL;
        editor.tool = Grip;
        editor.cropping = true;
        editor.ratioBase = editor.cropStart = editor.crop;
        editor.ratio = 0;
        redraw(editor.active);
        return;
    }
    if (button == ScrollCapture) {
        drawing->selected = NULL;
        syncContext();
        syncMarkers();
        syncStylePanel();
        beginScroll();
        return;
    }
    if (button == Close) {
        cancelCapture();
        return;
    }
    if (button == Copy) {
        if (!CGRectIsEmpty(editor.crop) && copyImage(editor.board))
            copied();
        else {
            editor.scrollError = CFSTR("Copy failed");
            redraw(editor.active);
        }
        return;
    }
    if (button == Text && selectedText() && editor.tool != Text) {
        editor.tool = Text;
    } else if (button == SelectTool) {
        editor.tool = Grip;
    } else if (button == Grip) {
        editor.initial = editor.bar;
        editor.gesture = MoveBar;
        editor.placed = true;
    } else if (button == Color) {
        editor.palette = !palette && styleTool() != Pixelate;
    } else if (button == Undo || button == Redo) {
        releaseEffects(editor.active);
        drawingHistory(drawing, button == Redo, &editor.crop);
        if (!editor.placed)
            placeBar();
        nextMarker();
    } else if (effectTool(button)) {
        drawing->selected = NULL;
        editor.tool = (int)editor.tool == button ? Grip : (enum Tool)button;
    } else if (button >= Pencil && button <= Number) {
        drawing->selected = NULL;
        editor.tool = (int)editor.tool == button ? Grip : (enum Tool)button;
        if (editor.tool != Grip && !styles[editor.tool].opacity && editor.tool != Highlight && editor.tool != Number &&
            editor.tool != Pixelate && styles[Grip].opacity)
            styles[editor.tool] = styles[Grip];
    }
    redraw(editor.active);
}
