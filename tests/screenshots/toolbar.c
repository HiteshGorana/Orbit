#include "screenshots/editor/capture_keys.h"
#include <assert.h>
#include <stdio.h>

static void checkBar(CGRect display, CGRect crop) {
    CGRect bar = toolbarFrame(display, crop);
    assert(CGRectContainsRect(CGRectInset(display, 6, 6), bar));
    assert(toolbarHit(bar, bar.origin) == Grip);
    assert(toolbarHit(bar, CGPointZero) == -1);
    double right = CGRectGetMinX(bar);
    for (int i = 0; i < BarCount; i++) {
        int tool = barOrder[i];
        CGRect box = toolbarButton(bar, tool);
        assert(CGRectContainsRect(bar, box) && CGRectGetMinX(box) >= right - 1e-9);
        assert(toolbarHit(bar, CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box))) == tool);
        assert(isDivider(tool) || tools[tool].tip);
        right = CGRectGetMaxX(box);
    }
    assert(CGRectGetMaxX(toolbarButton(bar, Crop)) <= CGRectGetMinX(toolbarButton(bar, ScrollCapture)));
}

static void checkKeys(void) {
    const unsigned long cmd = kCGEventFlagMaskCommand, shift = kCGEventFlagMaskShift;
    CaptureKeyState state = {0};
    assert(resolveCaptureKey(state, kVK_ANSI_A, 0) == KeyIgnore);
    state.active = true;
    assert(resolveCaptureKey(state, kVK_ANSI_A, 0) == KeyIgnore);
    state.hasCrop = true;
    for (int i = SelectTool; i <= Eraser; i++) {
        if (isDivider(i))
            continue;
        assert(resolveCaptureKey(state, tools[i].key, 0) == KeyTool);
        assert(shortcutTool(tools[i].key, false) == i);
        assert(shortcutTool(tools[i].key, true) == -1);
    }
    assert(shortcutTool(kVK_Tab, false) == -1);
    assert(resolveCaptureKey(state, kVK_ANSI_A, shift) == KeyIgnore);
    assert(resolveCaptureKey(state, kVK_ANSI_A, kCGEventFlagMaskAlternate) == KeyIgnore);
    assert(resolveCaptureKey(state, kVK_ANSI_A, kCGEventFlagMaskControl) == KeyIgnore);
    assert(resolveCaptureKey(state, kVK_Delete, 0) == KeyDelete);
    assert(resolveCaptureKey(state, kVK_ForwardDelete, 0) == KeyDelete);
    state.draft = true;
    assert(resolveCaptureKey(state, kVK_ANSI_C, 0) == KeyDraft);
    assert(resolveCaptureKey(state, kVK_ANSI_C, cmd) == KeyCopy);
    assert(resolveCaptureKey(state, kVK_ANSI_Z, cmd) == KeyDraft);
    assert(resolveCaptureKey(state, kVK_Delete, 0) == KeyDraft);
    assert(resolveCaptureKey(state, kVK_Escape, 0) == KeyEscape);
    state.draft = false;
    state.numberField = true;
    assert(resolveCaptureKey(state, kVK_ANSI_C, cmd) == KeyPass);
    assert(resolveCaptureKey(state, kVK_ANSI_1, 0) == KeyPass);
    assert(resolveCaptureKey(state, kVK_Tab, 0) == KeyNumber);
    assert(resolveCaptureKey(state, kVK_Escape, 0) == KeyNumber);
    state.numberField = false;
    state.cropping = true;
    assert(resolveCaptureKey(state, kVK_Return, 0) == KeyApplyCrop);
    assert(resolveCaptureKey(state, kVK_ANSI_KeypadEnter, 0) == KeyApplyCrop);
    assert(resolveCaptureKey(state, kVK_ANSI_C, cmd) == KeyCopy);
    assert(resolveCaptureKey(state, kVK_ANSI_Z, cmd) == KeyUndo);
    assert(resolveCaptureKey(state, kVK_ANSI_Z, cmd | shift) == KeyRedo);
    assert(resolveCaptureKey(state, kVK_ANSI_P, 0) == KeyIgnore);
    state.dragging = true;
    assert(resolveCaptureKey(state, kVK_Escape, 0) == KeyCancelCrop);
    assert(resolveCaptureKey(state, kVK_Return, 0) == KeyIgnore);
    assert(resolveCaptureKey(state, kVK_ANSI_Z, cmd) == KeyIgnore);
    state.cropping = false;
    assert(resolveCaptureKey(state, kVK_Escape, 0) == KeyEscape);
    assert(resolveCaptureKey(state, kVK_ANSI_C, cmd) == KeyIgnore);
}

int main(void) {
    checkKeys();
    CGRect display = CGRectMake(0, 0, 1200, 800);
    CGRect crop = CGRectMake(200, 300, 800, 400);
    checkBar(display, crop);
    checkBar(CGRectMake(0, 0, 480, 600), CGRectMake(0, 0, 480, 600));
    checkBar(display, CGRectMake(0, 0, 500, 300));
    CGRect bar = toolbarFrame(display, crop);
    CGRect panel = toolbarPanel(display, bar, crop, Text, 288, 44, 8);
    assert(CGRectGetMaxY(panel) == CGRectGetMinY(bar) - 8);
    assert(CGRectGetMidX(panel) == CGRectGetMidX(toolbarButton(bar, Text)));
    bar = CGRectMake(6, 12, barWidth(), 44);
    panel = toolbarPanel(display, bar, crop, Color, 300, 146, 14);
    assert(panel.origin.x == 6 && panel.origin.y == CGRectGetMaxY(bar) + 14);
    CGRect anchor = CGRectMake(200, 740, 100, 50);
    panel = floatingPanel(display, bar, anchor, 204, 32, 14);
    assert(CGRectGetMaxY(panel) == anchor.origin.y - 14);
    // Match the shortcut dispatch range. Zero is the A key, used by Arrow.
    assert(tools[Arrow].key == kVK_ANSI_A);
    for (int i = SelectTool; i <= Eraser; i++)
        for (int j = SelectTool; j < i; j++)
            if (!isDivider(i) && !isDivider(j))
                assert(tools[i].key != tools[j].key);
    puts("Toolbar geometry, shortcuts and popovers passed");
    return 0;
}
