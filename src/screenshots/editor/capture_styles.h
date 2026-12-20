#pragma once

// Tool defaults survive capture dismissal.
static InkStyle styles[Eraser + 1];
enum { EraserMin = 8, EraserMax = 64 };
static struct {
    int stroke, size;
} eraserPrefs = {0, 24};
static struct {
    enum MarkerStyle style;
    int size;
} markerPrefs = {SolidCircle, 1};
static struct {
    enum PrivacyMode mode;
    int strength[2];
} privacyPrefs = {Mosaic, {50, 50}};
static enum ArrowStyle arrowPref;
static enum PencilMode pencilPref;
static unsigned char defaultFormat = ExcaliFace, defaultSize = DefaultTextSize, sketchPref, fillPref;
enum {
    ArrowOffset = sizeof styles + sizeof markerPrefs + sizeof privacyPrefs,
    PencilOffset = ArrowOffset + sizeof arrowPref,
    EraserOffset = PencilOffset + sizeof pencilPref,
    FormatOffset = EraserOffset + sizeof eraserPrefs,
    StyleBytes = FormatOffset + 4
};
_Static_assert(StyleBytes <= 256, "Capture worker style buffer too small");
size_t captureStyles(void *out, size_t capacity) {
    if (capacity < StyleBytes)
        return 0;
    memcpy(out, styles, sizeof styles);
    memcpy((unsigned char *)out + sizeof styles, &markerPrefs, sizeof markerPrefs);
    memcpy((unsigned char *)out + sizeof styles + sizeof markerPrefs, &privacyPrefs, sizeof privacyPrefs);
    memcpy((unsigned char *)out + ArrowOffset, &arrowPref, sizeof arrowPref);
    memcpy((unsigned char *)out + PencilOffset, &pencilPref, sizeof pencilPref);
    memcpy((unsigned char *)out + EraserOffset, &eraserPrefs, sizeof eraserPrefs);
    ((unsigned char *)out)[FormatOffset] = defaultFormat;
    ((unsigned char *)out)[FormatOffset + 1] = defaultSize;
    ((unsigned char *)out)[FormatOffset + 2] = sketchPref;
    ((unsigned char *)out)[FormatOffset + 3] = fillPref;
    return StyleBytes;
}
void restoreCaptureStyles(const void *data, size_t size) {
    if (size != StyleBytes)
        return;
    memcpy(styles, data, sizeof styles);
    memcpy(&markerPrefs, (const unsigned char *)data + sizeof styles, sizeof markerPrefs);
    for (int i = 0; i <= Eraser; i++) {
        InkStyle *s = &styles[i];
        // Zero opacity means the tool still uses its built-in default.
        if ((unsigned)s->color >= ColorCount || (unsigned)s->width >= 3 || (unsigned)s->opacity > 100)
            *s = (InkStyle){0};
    }
    if ((unsigned)markerPrefs.style > PlainNumber)
        markerPrefs.style = SolidCircle;
    if ((unsigned)markerPrefs.size >= 3)
        markerPrefs.size = 1;
    memcpy(&privacyPrefs, (const unsigned char *)data + sizeof styles + sizeof markerPrefs, sizeof privacyPrefs);
    memcpy(&arrowPref, (const unsigned char *)data + ArrowOffset, sizeof arrowPref);
    if ((unsigned)arrowPref >= ArrowCount)
        arrowPref = FilledArrow;
    memcpy(&pencilPref, (const unsigned char *)data + PencilOffset, sizeof pencilPref);
    if ((unsigned)pencilPref >= PencilCount)
        pencilPref = Freehand;
    memcpy(&eraserPrefs, (const unsigned char *)data + EraserOffset, sizeof eraserPrefs);
    const unsigned char *prefs = data;
    defaultFormat = savedTextFormat(prefs[FormatOffset]);
    defaultSize = (unsigned char)clamp(prefs[FormatOffset + 1], 12, 96);
    sketchPref = !!prefs[FormatOffset + 2];
    fillPref = prefs[FormatOffset + 3] < FillCount ? prefs[FormatOffset + 3] : FillNone;
    eraserPrefs.stroke = !!eraserPrefs.stroke;
    eraserPrefs.size = (int)clamp(eraserPrefs.size, EraserMin, EraserMax);
    if ((unsigned)privacyPrefs.mode > Redact)
        privacyPrefs.mode = Mosaic;
    for (int i = Mosaic; i <= Blur; i++)
        privacyPrefs.strength[i] = (int)clamp(privacyPrefs.strength[i], 1, 100);
}
static enum Tool styleTool(void) { return editor.drawing.selected ? editor.drawing.selected->shape.tool : editor.tool; }
static bool fillable(enum Tool tool) { return tool >= Box && tool <= Star && tool != Line; }
static enum FillStyle currentFill(void) {
    Mark *m = editor.drawing.selected;
    if (m && fillable(m->shape.tool))
        return m->shape.fill;
    return (enum FillStyle)fillPref;
}
static bool currentSketch(void) {
    Mark *m = editor.drawing.selected;
    if (m && sketchableShape(m->shape))
        return m->shape.sketch;
    return sketchPref != 0;
}
static InkStyle currentStyle(void) {
    if (editor.drawing.selected)
        return editor.drawing.selected->shape.style;
    enum Tool tool = editor.tool;
    if (effectTool(tool))
        tool = Grip;
    if (styles[tool].opacity)
        return styles[tool];
    if (tool == Highlight)
        return (InkStyle){2, 1, 35};
    return (InkStyle){0, 1, 100};
}
