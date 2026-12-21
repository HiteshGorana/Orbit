#pragma once

static bool clipHandleKey(unsigned short code, unsigned long mods, bool isRepeat) {
    bool cmd = (mods & (1UL << 20)) != 0;
    bool ctrl = (mods & (1UL << 18)) != 0;
    bool shift = (mods & (1UL << 17)) != 0;
    bool emptyQuery = clip.query[0] == '\0';

    if (code == kVK_Escape) {
        if (clip.preview) {
            clip.preview = false;
            clipResetHint();
            clipLayoutPanel();
            if (clip.listView)
                ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
        } else if (clip.marked) {
            clipGroupAction(NULL, NULL, NULL);
        } else {
            clipClosePanel(true);
        }
        return true;
    }
    if (code == kVK_Return || code == kVK_ANSI_KeypadEnter) {
        if (!isRepeat) {
            if (cmd || shift)
                clipToggleMark();
            else
                clipCommitSelection(true);
        }
        return true;
    }
    if (shift && (code == kVK_UpArrow || code == kVK_DownArrow)) {
        clipSelectRow(clip.selected + (code == kVK_UpArrow ? -1 : 1), true);
        return true;
    }
    if (code == kVK_UpArrow || (ctrl && code == kVK_ANSI_P)) {
        clipMoveSelection(-1);
        return true;
    }
    if (code == kVK_DownArrow || (ctrl && code == kVK_ANSI_N)) {
        clipMoveSelection(1);
        return true;
    }
    if (code == kVK_Tab) {
        if (!isRepeat && clip.filteredCount > 0) {
            clip.userMoved = true;
            clip.preview = !clip.preview;
            clipResetHint();
            clipLayoutPanel();
            if (clip.listView)
                ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
        }
        return true;
    }
    if (cmd && code == kVK_ANSI_C) {
        if (!isRepeat)
            clipCommitSelection(false);
        return true;
    }
    if (cmd && code == kVK_ANSI_P) {
        if (!isRepeat)
            clipTogglePin();
        return true;
    }
    if (cmd && code == kVK_ANSI_S) {
        if (!isRepeat && clip.selected >= 0 && clip.selected < clip.filteredCount) {
            const ClipItem *it = &clip.items[clip.filtered[clip.selected]];
            if (it->text && it->text[0] && it->kind != ClipKindImage && it->kind != ClipKindFile &&
                it->kind != ClipKindDir && it->kind != ClipKindMulti) {
                char *copy = strdup(it->text);
                if (copy) {
                    clipClosePanel(false);
                    if (shift)
                        snippetOpen(copy);
                    else
                        promptOpenNewWithContent("", copy);
                    free(copy);
                }
            } else {
                clipShowError(shift ? "Select text to save as a snippet" : "Select a text item to save as prompt");
            }
        }
        return true;
    }
    if ((code == kVK_Delete || code == kVK_ForwardDelete) && (cmd || emptyQuery)) {
        // Ignore held-key repeat so clearing a search never deletes history.
        if (!isRepeat)
            clipDeleteSelected();
        return true;
    }
    bool plain = !(mods & ((1UL << 17) | (1UL << 18) | (1UL << 19) | (1UL << 20)));
    bool cmdOnly = cmd && !ctrl && !(mods & ((1UL << 17) | (1UL << 19)));
    if (!clip.preview && (cmdOnly || (emptyQuery && plain))) {
        static const unsigned short numKeys[ClipVisibleRows] = {kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4,
                                                                kVK_ANSI_5, kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8};
        for (int i = 0; i < ClipVisibleRows; i++) {
            if (code == numKeys[i]) {
                int fi = clip.scrollOffset + i;
                if (fi < clip.filteredCount) {
                    if (isRepeat)
                        return true;
                    clip.userMoved = true;
                    clip.selected = fi;
                    if (clip.marked)
                        clipToggleMark();
                    else
                        clipCommitSelection(true);
                    return true;
                }
                break;
            }
        }
    }
    return false;
}

static id clipMonitorKey(id ev, uint64_t gen, id keyWindow) {
    if (!clip.visible || clip.openGen != gen || keyWindow != clip.panel || GET(ev, "window") != clip.panel)
        return ev;
    id custom = GET(clip.customField, "currentEditor");
    id editor = custom ? custom : GET(clip.searchField, "currentEditor");
    if (editor && MSG(BOOL, editor, "hasMarkedText"))
        return ev;
    unsigned short code = MSG(unsigned short, ev, "keyCode");
    unsigned long mods = MSG(unsigned long, ev, "modifierFlags");
    if (custom && code != kVK_Return && code != kVK_ANSI_KeypadEnter && code != kVK_Escape &&
        !(code == kVK_ANSI_C && (mods & (1UL << 20))))
        return ev;
    bool isRepeat = MSG(BOOL, ev, "isARepeat");
    return clipHandleKey(code, mods, isRepeat) ? NULL : ev;
}
