#pragma once
#include "screenshots/editor/capture_keys.h"

static id editorKey(id event) {
    unsigned short key = MSG(unsigned short, event, "keyCode");
    unsigned long mods = MSG(unsigned long, event, "modifierFlags");
    CaptureKeyState state = {.numberField = editor.editingNumber || editor.editingStart,
                             .cropping = editor.cropping,
                             .dragging = editor.gesture != Idle,
                             .draft = editor.draft != NULL,
                             .active = editor.active != NULL,
                             .hasCrop = !CGRectIsEmpty(editor.crop)};
    enum CaptureKeyAction action = resolveCaptureKey(state, key, mods);
    if (editor.awaitingFrames && action != KeyEscape) {
        if (action == KeyCopy && state.hasCrop)
            editor.copyWhenReady = true;
        return NULL;
    }
    switch (action) {
    case KeyPass:
        return event;
    case KeyIgnore:
        break;
    case KeyNumber:
        finishNumber(key != kVK_Escape);
        redraw(editor.active);
        break;
    case KeyCancelCrop:
        editor.gesture = Idle;
        cropAction(editor.choosingRatio ? CropRatio : CropCancel);
        break;
    case KeyApplyCrop:
        cropAction(CropApply);
        break;
    case KeyEscape:
        if (editor.layers) {
            editor.layers = false;
            redraw(editor.active);
        } else
            cancelCapture();
        break;
    case KeyCopy:
        if (finishText() && editor.active)
            perform(Copy);
        break;
    case KeyDraft:
        draftKey(event, key, mods);
        break;
    case KeyTool: {
        int i = shortcutTool(key, MSG(BOOL, event, "isARepeat"));
        if (i < 0)
            break;
        if (editor.erasePreview)
            hoverEraser(CGPointZero, false);
        editor.layers = false;
        // Toolbar clicks reopen settings. Shortcuts toggle tools.
        if (i == Arrow || i == Pencil || i == Eraser)
            showStrokeMenu(i, (int)editor.tool != i);
        else if (i == Number)
            showMarkers(editor.tool != Number);
        else if (i == Pixelate)
            showPrivacy(editor.tool != Pixelate);
        else
            perform(i);
        break;
    }
    case KeyUndo:
        perform(Undo);
        break;
    case KeyRedo:
        perform(Redo);
        break;
    case KeyDelete:
        selectionAction(EditDelete);
        break;
    }
    return NULL;
}
static id route(id event) {
    if (editor.trackingMenu)
        return event;
    if (scrolling.window)
        return scrollEvent(event);
    if (gallery.open)
        return historyEvent(event);
    long type = MSG(long, event, "type");
    if (type == KeyDown)
        return editorKey(event);
    CGPoint point = MSG(CGPoint, event, "locationInWindow");
    Surface *screen = surfaceFor(GET(event, "window"));
    if (!screen) {
        if (type == Moved || type == LeftDown) {
            screen = surfaceAtPoint(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"), &point);
        } else if ((type == Dragged || type == LeftUp) && editor.gesture != Idle && editor.active) {
            CGPoint ml = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
            screen = editor.active;
            point = CGPointMake(ml.x - screen->frame.origin.x, ml.y - screen->frame.origin.y);
        }
        if (!screen)
            return event;
    }
    if (editor.awaitingFrames && editor.gesture == Idle && !CGRectIsEmpty(editor.crop))
        return NULL;
    if (editor.field) {
        if (type != LeftDown)
            return event;
        CGRect field = rect(editor.field, "frame");
        if (editor.editingStart)
            field = CGRectOffset(field, markerRect().origin.x, markerRect().origin.y);
        if (screen == editor.active && CGRectContainsPoint(field, point))
            return event;
    }
    if (type == LeftDown && screen == editor.active && editor.formatPanel && CGRectContainsPoint(formatRect(), point)) {
        pressAt(screen, point, false);
        return NULL;
    }
    if (editor.draft && type == LeftDown && screen == editor.active && pressDraft(point))
        return NULL;
    if (type == LeftDown) {
        bool editing = (editor.field != NULL && !editor.editingStart) || editor.draft != NULL;
        if (!finishText())
            return NULL;
        // A click away commits the field. Never transfer focus straight back
        // to a new field on the same mouse-down.
        if (editing && screen == editor.active && buttonAt(point) < 0 && CGRectContainsPoint(editor.crop, point) &&
            handleAt(editor.crop, point) < 0 && !hitMark(&editor.drawing, point)) {
            editor.drawing.selected = NULL;
            redraw(screen);
            return NULL;
        }
        pressAt(screen, point, MSG(long, event, "clickCount") == 2);
        if (MSG(unsigned long, event, "modifierFlags") & kCGEventFlagMaskAlternate)
            beginRotation();
    } else if (type == Dragged)
        drag(point, (MSG(unsigned long, event, "modifierFlags") & kCGEventFlagMaskShift) != 0);
    else if (type == LeftUp)
        releaseAt(screen, point, (MSG(unsigned long, event, "modifierFlags") & kCGEventFlagMaskCommand) != 0);
    else if (type == Moved) {
        if (CGRectIsEmpty(editor.crop) && editor.gesture == Idle) {
            if (editor.tapAimed) {
                editor.tapAimed = false;
                return NULL;
            }
            if (CGRectContainsPoint(screen->bounds, point))
                aimAt(screen, point);
            else
                aimAtGlobalPoint(CGPointMake(screen->frame.origin.x + point.x, screen->frame.origin.y + point.y));
            return NULL;
        }
        int hover = screen == editor.active ? buttonAt(point) : -1;
        if (editor.tool == Eraser && editor.gesture == Idle)
            hoverEraser(point, screen == editor.active && hover < 0 && CGRectContainsPoint(editor.crop, point) &&
                                   handleAt(editor.crop, point) < 0);
        if (hover != editor.hover) {
            int previous = editor.hover;
            editor.hover = hover;
            updateTint(previous);
            updateTint(hover);
            if (editor.styleContent)
                ONE(void, editor.styleContent, "setNeedsDisplay:", BOOL, YES);
        }
    }
    return NULL;
}
