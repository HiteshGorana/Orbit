#pragma once

#include "screenshots/editor/press.h"
#include "screenshots/editor/drag.h"
static void finishDrag(bool recognize) {
    if (!editor.active || editor.gesture == Idle)
        return;
    if (editor.gesture == Erase)
        editor.eraseGroup = NULL;
    if (editor.gesture == ResizeDraft) {
        editor.gesture = Idle;
        if (!editor.drawing.selected)
            defaultSize = (unsigned char)clamp(round(editor.draftSize), 12, 96);
        redraw(editor.active);
        return;
    }
    if (editor.gesture == AdjustEffect || editor.gesture == AdjustOpacity || editor.gesture == AdjustStrength ||
        editor.gesture == AdjustEraser) {
        editor.gesture = Idle;
        return;
    }
    if (editor.gesture == ResizeArea || editor.gesture == MoveArea) {
        if (!editor.cropping)
            recordCrop(&editor.drawing, editor.initial, editor.crop);
        else if (!CGRectEqualToRect(editor.initial, editor.crop))
            editor.ratioBase = editor.crop;
    }
    if (editor.gesture == SelectArea) {
        if (editor.crop.size.width < 2 || editor.crop.size.height < 2)
            editor.crop = CGRectZero;
        else {
            aimAt(NULL, CGPointZero);
            placeBar();
        }
    }
    if (editor.gesture == Draw) {
        Shape s = editor.drawing.selected->shape;
        if (s.path) {
            Shape *stroke = &editor.drawing.selected->shape;
            if (editor.straight)
                resetStroke(stroke, editor.start);
            CGPathAddLineToPoint(stroke->path, NULL, editor.lastSample.x, editor.lastSample.y);
            stroke->box = CGPathGetPathBoundingBox(stroke->path);
            if (recognize && stroke->tool == Pencil && stroke->pencilMode == Freehand) {
                stroke->tool = recognizeStroke(*stroke);
                if (stroke->tool != Pencil) {
                    CGPathRelease(stroke->path);
                    stroke->path = NULL;
                }
            }
        }
        if (!s.path && CGRectIsEmpty(s.box) &&
            ((s.tool != Arrow && !measuring(s) && s.tool != Line) || (!s.box.size.width && !s.box.size.height))) {
            drawingHistory(&editor.drawing, false, &editor.crop);
            discardChanges(&editor.drawing.redo);
        } else if (!effectTool(s.tool) && s.tool != Arrow && !measuring(s))
            editor.drawing.selected = NULL;
    }
    editor.gesture = Idle;
    redraw(editor.active);
}

static void releaseAt(Surface *screen, CGPoint point, bool recognize) {
    // A quick selection can reach mouse-up before the first drag event.
    if (editor.gesture == SelectArea && screen == editor.active)
        editor.crop = between(editor.start, bounded(point, screen->bounds));
    if (editor.gesture == Erase && screen == editor.active)
        eraseTo(bounded(point, editor.crop), false);
    finishDrag(recognize);
}
