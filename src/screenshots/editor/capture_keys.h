#pragma once
#include "screenshots/toolbar/toolbar.h"

typedef struct {
    bool numberField, cropping, dragging, draft, active, hasCrop;
} CaptureKeyState;

enum CaptureKeyAction {
    KeyIgnore,
    KeyPass,
    KeyNumber,
    KeyCancelCrop,
    KeyApplyCrop,
    KeyEscape,
    KeyCopy,
    KeyDraft,
    KeyTool,
    KeyUndo,
    KeyRedo,
    KeyDelete
};

// Resolve shortcut ownership before invoking any AppKit or editor actions.
static enum CaptureKeyAction resolveCaptureKey(CaptureKeyState state, unsigned short key, unsigned long mods) {
    bool enter = key == kVK_Return || key == kVK_ANSI_KeypadEnter;
    bool command = mods & kCGEventFlagMaskCommand;
    if (state.numberField)
        return enter || key == kVK_Escape || key == kVK_Tab ? KeyNumber : KeyPass;
    if (state.cropping) {
        if (key == kVK_Escape)
            return KeyCancelCrop;
        if (state.dragging)
            return KeyIgnore;
        if (enter)
            return KeyApplyCrop;
        if (!command || (key != kVK_ANSI_C && key != kVK_ANSI_Z))
            return KeyIgnore;
    }
    if (key == kVK_Escape)
        return KeyEscape;
    if (state.dragging)
        return KeyIgnore;
    if (command && key == kVK_ANSI_C)
        return KeyCopy;
    if (state.draft)
        return KeyDraft;
    if (!state.active)
        return KeyIgnore;
    if (command && key == kVK_ANSI_Z)
        return mods & kCGEventFlagMaskShift ? KeyRedo : KeyUndo;
    if (key == kVK_Delete || key == kVK_ForwardDelete)
        return KeyDelete;
    if (state.hasCrop && !(mods & (kCGEventFlagMaskCommand | kCGEventFlagMaskControl | kCGEventFlagMaskAlternate |
                                   kCGEventFlagMaskShift)))
        return KeyTool;
    return KeyIgnore;
}

static int shortcutTool(unsigned short key, bool repeat) {
    if (!repeat)
        for (int i = SelectTool; i <= Eraser; i++)
            if (!isDivider(i) && key == tools[i].key)
                return i;
    return -1;
}
