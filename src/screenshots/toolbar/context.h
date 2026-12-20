#pragma once

static Mark *selectedText(void) {
    Mark *mark = editor.drawing.selected;
    return mark && mark->shape.tool == Text && !mark->shape.locked ? mark : NULL;
}
static int currentFormat(void) {
    Mark *mark = selectedText();
    return editor.draft ? editor.draftFormat : mark ? mark->shape.textFormat : defaultFormat;
}
static double currentSize(void) {
    Mark *mark = selectedText();
    return editor.draft ? editor.draftSize : mark ? mark->shape.textSize : defaultSize;
}
static void updateTint(int button) {
    if (editor.panelEffect && button >= EffectFirst && button <= EffectDelete) {
        if (button == EffectSlider)
            return;
        int index = button == EffectDelete ? 2 : button - EffectFirst;
        bool circle = editor.drawing.selected ? editor.drawing.selected->shape.circular : editor.circular;
        tintButton(editor.effectButtons[index], editor.panelEffect == Spotlight && index == (int)circle,
                   button == editor.hover);
        return;
    }
    if (button >= CropRatio && button < RatioEnd) {
        if (button < RatioFirst ? editor.cropPanel : editor.ratioPanel)
            tintButton(editor.cropButtons[button - CropRatio],
                       button == RatioFirst + editor.ratio || (button == CropRatio && editor.choosingRatio),
                       editor.hover == button);
        return;
    }
    if (button >= FontChoice && button <= MoreChoice) {
        if (editor.formatPanel) {
            int flag = button == BoldChoice ? BoldFace : button == ItalicChoice ? ItalicFace : 0;
            tintButton(editor.formatButtons[button - FontChoice], currentFormat() & flag, editor.hover == button);
        }
        return;
    }
    if (editor.layerPanel && button >= LayerItem && button < LayerItem + LayerCount) {
        setTint(editor.rows[button - LayerItem], editor.hover == button ? HoverTint : NoTint);
        return;
    }
    if (editor.contextPanel && button >= EditStyle && button <= EditDelete) {
        bool active = (button == EditLayers && editor.layers) || (button == EditLock && lockedSelection());
        bool hover = editor.hover == button && (!lockedSelection() || button == EditLock);
        setTint(editor.actions[button - EditStyle], active ? ActiveTint : hover ? HoverTint : NoTint);
        return;
    }
    if (editor.strokePanel && button >= StrokeIcon && button < StrokeIcon + strokeCount()) {
        Mark *mark = editor.drawing.selected;
        int active = mark && mark->shape.tool == Arrow ? mark->shape.arrowStyle : arrowPref;
        if (editor.strokeMenu == Pencil)
            active = mark && mark->shape.tool == Pencil ? mark->shape.pencilMode : pencilPref;
        if (editor.strokeMenu == Eraser)
            active = eraserPrefs.stroke;
        int i = button - StrokeIcon;
        setTint(editor.strokeIcons[i], i == active ? ActiveTint : editor.hover == button ? HoverTint : NoTint);
        return;
    }
    if (editor.markerPanel && button >= MarkerIcon && button <= MarkerReset) {
        if (button == MarkerReset)
            tintButton(editor.resetButton, false, editor.hover == button);
        else if (button < MarkerSize) {
            int index = button - MarkerIcon;
            int style = editor.drawing.selected ? editor.drawing.selected->shape.markerStyle : markerPrefs.style;
            setTint(editor.markerIcons[index], index == style           ? ActiveTint
                                               : editor.hover == button ? HoverTint
                                                                        : NoTint);
        }
        return;
    }
    if (!editor.toolbar)
        return;
    if (button >= Box && button <= Star) {
        if (editor.shapePanel)
            tintButton(editor.choices[button - Box], (int)editor.tool == button, editor.hover == button);
    } else if (button == Shapes) {
        bool active = editor.shapes || (editor.tool >= Box && editor.tool <= Star);
        tintButton(editor.buttons[Box], active, editor.hover == Shapes);
    } else if (button >= Grip && button < ButtonCount && button != Color && !isDivider(button)) {
        tintButton(editor.buttons[button],
                   button == Crop         ? editor.cropping
                   : button == SelectTool ? editor.tool == Grip && !editor.cropping
                                          : button >= Pencil && button == (int)editor.tool,
                   editor.hover == button);
    }
}
static void updateSwatch(id view, int *cached) {
    int index = currentStyle().color;
    if (*cached == index)
        return;
    *cached = index;
    const double *rgb = colors[index];
    CGColorRef color = CGColorCreateGenericRGB(rgb[0], rgb[1], rgb[2], 1);
    ONE(void, GET(view, "layer"), "setBackgroundColor:", CGColorRef, color);
    CGColorRelease(color);
}
static void syncContext(void) {
    bool visible = showContext();
    if (!visible)
        editor.layers = false;
    if (!editor.layers && editor.layerPanel) {
        MSG(void, editor.layerPanel, "removeFromSuperview");
        editor.layerPanel = NULL;
    }
    if (!visible) {
        MSG(void, editor.contextPanel, "removeFromSuperview");
        editor.contextPanel = NULL;
        return;
    }
    CGRect frame = contextRect();
    if (!editor.contextPanel) {
        id panel = editor.contextPanel = popupPanel(editor.active->view, frame);
        const char *tips[] = {"Style", "Duplicate", "Rotate clockwise", "Layers", "Lock", "Delete"};
        const char *symbols[] = {NULL, "square.on.square", "arrow.clockwise", "square.3.layers.3d", "lock", "trash"};
        for (int i = 0; i < ActionCount; i++) {
            CGRect box = actionRect(EditStyle + i);
            if (i == 1 || i == 5)
                setTint(imageView(panel, CGRectMake(box.origin.x - 3, 8, 1, 16), NULL, 0), DividerTint);
            id view = imageView(panel, CGRectInset(box, 2, 3), tips[i], PopupTileRadius);
            editor.actions[i] = view;
            if (symbols[i])
                ONE(void, view, "setImage:", id, toolSymbol(view, symbols[i], tips[i], PopupIcon));
            ONE(void, view, "setContentTintColor:", id, GET(CLS("NSColor"), i == 5 ? "systemRedColor" : "labelColor"));
        }
        editor.swatch = imageView(editor.actions[0], CGRectMake(5.5, 5, 16, 16), "Style", PopupTileRadius);
        editor.contextColor = -1;
        editor.contextLocked = false;
    }
    if (!CGRectEqualToRect(rect(editor.contextPanel, "frame"), frame))
        ONE(void, editor.contextPanel, "setFrame:", CGRect, frame);
    updateSwatch(editor.swatch, &editor.contextColor);
    bool locked = lockedSelection();
    if (editor.contextLocked != locked) {
        editor.contextLocked = locked;
        id lock = editor.actions[EditLock - EditStyle];
        const char *tip = locked ? "Unlock" : "Lock";
        ONE(void, lock, "setToolTip:", id, STR(tip));
        ONE(void, lock, "setImage:", id, toolSymbol(lock, locked ? "lock.fill" : "lock", tip, PopupIcon));
        for (int i = 0; i < ActionCount; i++)
            ONE(void, editor.actions[i], "setAlphaValue:", double, locked &&EditStyle + i != EditLock ? .35 : 1);
    }
    for (int i = 0; i < ActionCount; i++)
        updateTint(EditStyle + i);
    if (!editor.layers)
        return;
    if (editor.layerPanel) {
        CGRect layerFrame = layerRect();
        if (!CGRectEqualToRect(rect(editor.layerPanel, "frame"), layerFrame))
            ONE(void, editor.layerPanel, "setFrame:", CGRect, layerFrame);
        return;
    }
    id panel = editor.layerPanel = popupPanel(editor.active->view, layerRect());
    const char *titles[] = {"Bring to Front", "Bring Forward", "Send Backward", "Send to Back"};
    const char *icons[] = {"arrow.up.to.line", "arrow.up", "arrow.down", "arrow.down.to.line"};
    for (int i = 0; i < LayerCount; i++) {
        CGRect row = layerRow(i);
        editor.rows[i] = imageView(panel, CGRectInset(row, 0, 1), titles[i], PopupTileRadius);
        id icon = imageView(panel, CGRectMake(10, row.origin.y + 4, 24, 24), titles[i], 0);
        ONE(void, icon, "setImage:", id, toolSymbol(icon, icons[i], titles[i], PopupIcon));
        ONE(void, icon, "setContentTintColor:", id, GET(CLS("NSColor"), "labelColor"));
        id label = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(titles[i]));
        ONE(void, label, "setFont:", id, ONE(id, CLS("NSFont"), "systemFontOfSize:", double, PopupFont));
        ONE(void, label, "setFrame:", CGRect, CGRectMake(40, row.origin.y + 7, 138, 18));
        ONE(void, panel, "addSubview:", id, label);
    }
}
static void syncFormat(void) {
    if ((!editor.draft && (editor.tool != Text || (editor.drawing.selected && !selectedText()))) ||
        editor.gesture == SelectArea || CGRectIsEmpty(editor.crop) || editor.palette || editor.shapes ||
        editor.privacy || editor.markers || editor.strokeMenu || editor.layers) {
        MSG(void, editor.formatPanel, "removeFromSuperview");
        editor.formatPanel = NULL;
        return;
    }
    CGRect frame = formatRect();
    if (!editor.formatPanel) {
        id panel = editor.formatPanel = popupPanel(editor.active->view, frame);
        const char *tips[] = {"Font", "Size", "Bold", "Italic", "More formatting"};
        const char *symbols[] = {"chevron.down", "chevron.down", "bold", "italic", "ellipsis"};
        for (int i = 0; i < 5; i++) {
            CGRect box = CGRectOffset(formatChoice(FontChoice + i), -frame.origin.x, -frame.origin.y);
            id tile = editor.formatButtons[i] = imageView(panel, CGRectInset(box, 2, 1), tips[i], PopupTileRadius);
            id icon = tile;
            if (i < 2) {
                id value = editor.formatValues[i] = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR(""));
                ONE(void, value, "setFont:", id,
                    ONE(id, CLS("NSFont"), "systemFontOfSize:", double, i == 0 ? PopupFont : 14));
                ONE(void, value, "setAlignment:", long, TARGET_ABI_USES_IOS_VALUES ? 2 : 1);
                ONE(void, value, "setFrame:", CGRect, CGRectMake(box.origin.x + 3, 13, box.size.width - 26, 19));
                ONE(void, panel, "addSubview:", id, value);
                double x = CGRectGetMaxX(box);
                icon = imageView(panel, CGRectMake(x - 23, 12, 16, 20), tips[i], 0);
                setTint(imageView(panel, CGRectMake(x, 11, 1, 22), NULL, 0), DividerTint);
            }
            ONE(void, icon, "setImage:", id, toolSymbol(icon, symbols[i], tips[i], i < 2 ? 10 : PopupIcon));
            ONE(void, icon, "setContentTintColor:", id, GET(CLS("NSColor"), "labelColor"));
        }
    } else if (!CGRectEqualToRect(rect(editor.formatPanel, "frame"), frame))
        ONE(void, editor.formatPanel, "setFrame:", CGRect, frame);
    char size[24];
    snprintf(size, sizeof size, "%.0f", currentSize());
    ONE(void, editor.formatValues[0], "setStringValue:", id, STR(faces[currentFormat() & FaceMask].compact));
    ONE(void, editor.formatValues[1], "setStringValue:", id, STR(size));
    for (int i = FontChoice; i <= MoreChoice; i++)
        updateTint(i);
}
