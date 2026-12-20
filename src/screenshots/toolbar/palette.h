#pragma once

static void drawPercent(CGContextRef ctx, CGRect track, int percent, bool showValue) {
    uiInk(ctx, .95);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (showValue) {
        CFStringRef value = CFStringCreateWithFormat(NULL, NULL, CFSTR("%d%%"), percent);
        label(ctx, value, CGRectMake(CGRectGetMaxX(track) + 6, track.origin.y, 48, 28), PopupFont, CenterLabel);
        CFRelease(value);
    }
    double y = CGRectGetMidY(track);
    double knob = track.origin.x + track.size.width * percent / 100.;
    CGContextSetLineWidth(ctx, 4);
    uiInk(ctx, .25);
    line(ctx, track.origin.x, y, CGRectGetMaxX(track), y);
    CGContextSetStrokeColorWithColor(ctx, MSG(CGColorRef, GET(CLS("NSColor"), "systemBlueColor"), "CGColor"));
    line(ctx, track.origin.x, y, knob, y);
    CGContextSetGrayFillColor(ctx, 1, 1);
    CGContextFillEllipseInRect(ctx, CGRectMake(knob - 6, y - 6, 12, 12));
}
static void drawPopupTile(CGContextRef ctx, CGRect box, bool active, bool hover) {
    if (!active && !hover)
        return;
    id color = popupTint(active ? ActiveTint : HoverTint);
    CGContextSetFillColorWithColor(ctx, MSG(CGColorRef, color, "CGColor"));
    rounded(ctx, box, PopupTileRadius);
}
static void popupDivider(CGContextRef ctx, CGRect frame, double y) {
    CGContextSetStrokeColorWithColor(ctx, MSG(CGColorRef, popupTint(DividerTint), "CGColor"));
    CGContextSetLineWidth(ctx, 1);
    line(ctx, frame.origin.x + 16, frame.origin.y + y, CGRectGetMaxX(frame) - 16, frame.origin.y + y);
}
static void drawPrivacy(CGContextRef ctx) {
    CGRect panel = privacyRect();
    Privacy effect = currentPrivacy();
    CGContextSaveGState(ctx);
    for (int i = Mosaic; i <= Redact; i++) {
        CGRect box = privacyControl(PrivacyIcon + i);
        double x = CGRectGetMidX(box), y = CGRectGetMidY(box);
        drawPopupTile(ctx, CGRectInset(box, 2, 1), i == (int)effect.mode, editor.hover == PrivacyIcon + i);
        if (i == Mosaic) {
            CGContextSetShouldAntialias(ctx, false);
            for (int k = 0; k < 16; k++) {
                uiInk(ctx, (k + k / 4) % 2 ? .9 : .3);
                CGContextFillRect(ctx, CGRectMake(x - 10 + k % 4 * 5, y - 10 + k / 4 * 5, 5, 5));
            }
            CGContextSetShouldAntialias(ctx, true);
        } else if (i == Blur) {
            CGContextSetLineWidth(ctx, 1.3);
            for (int r = 2; r <= 11; r += 3) {
                uiInk(ctx, 1 - r * .06);
                CGContextStrokeEllipseInRect(ctx, CGRectMake(x - r, y - r, r * 2, r * 2));
            }
        } else {
            uiInk(ctx, .5);
            rounded(ctx, CGRectMake(x - 11, y - 11, 22, 22), 4);
            ink(ctx, 7, 1);
            rounded(ctx, CGRectMake(x - 10, y - 10, 20, 20), 3);
        }
    }
    if (effect.mode != Redact) {
        popupDivider(ctx, panel, 44);
        uiInk(ctx, .95);
        label(ctx, CFSTR("Strength"), CGRectMake(panel.origin.x + 10, panel.origin.y + 8, 64, 28), PopupFont,
              CenterLabel);
        drawPercent(ctx, privacyControl(Strength), effect.strength, true);
    }
    CGContextRestoreGState(ctx);
}
static void drawPalette(CGContextRef ctx) {
    CGRect box = paletteRect();
    InkStyle style = currentStyle();
    bool hasFill = showFill();
    double extra = hasFill ? 44 : 0;
    CGContextSaveGState(ctx);
    double x = box.origin.x, y = box.origin.y;
    popupDivider(ctx, box, 132 + extra);
    popupDivider(ctx, box, 88 + extra);
    popupDivider(ctx, box, 44 + extra);
    if (hasFill)
        popupDivider(ctx, box, 44);
    for (int i = 0; i < ColorCount; i++) {
        CGRect circle = CGRectInset(controlRect(ButtonCount + i), 6, 6);
        ink(ctx, i, 1);
        CGContextFillEllipseInRect(ctx, circle);
        bool selected = i == style.color;
        uiInk(ctx, selected || editor.hover == ButtonCount + i ? 1 : .22);
        CGContextSetLineWidth(ctx, selected ? 2 : 1);
        CGContextStrokeEllipseInRect(ctx, selected ? CGRectInset(circle, -2, -2) : circle);
    }
    enum Tool tool = styleTool();
    bool stroke = tool <= Highlight;
    uiInk(ctx, stroke ? .95 : .4);
    label(ctx, CFSTR("Stroke"), CGRectMake(x + 11, y + 96 + extra, 58, 28), PopupFont, CenterLabel);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    for (int i = 0; i < 3; i++) {
        CGRect button = controlRect(StrokeButton + i);
        drawPopupTile(ctx, button, stroke && i == style.width, stroke && editor.hover == StrokeButton + i);
        uiInk(ctx, stroke ? 1 : .35);
        CGContextSetLineWidth(ctx, strokeWidth(Pencil, i));
        line(ctx, button.origin.x + 14, y + 110 + extra, button.origin.x + 48, y + 110 + extra);
    }
    uiInk(ctx, .95);
    label(ctx, CFSTR("Opacity"), CGRectMake(x + 10, y + 52 + extra, 64, 28), PopupFont, CenterLabel);
    drawPercent(ctx, controlRect(Slider), style.opacity, true);
    bool canSketch = !editor.drawing.selected || sketchableShape(editor.drawing.selected->shape);
    bool sketch = currentSketch();
    uiInk(ctx, canSketch ? .95 : .4);
    label(ctx, CFSTR("Style"), CGRectMake(x + 11, y + 8 + extra, 58, 28), PopupFont, CenterLabel);
    for (int i = 0; i < 2; i++) {
        int id = StyleStandard + i;
        CGRect button = controlRect(id);
        bool active = canSketch && (i == 1 ? sketch : !sketch);
        drawPopupTile(ctx, button, active, canSketch && editor.hover == id);
        uiInk(ctx, canSketch ? (active ? 1 : .82) : .35);
        double midY = CGRectGetMidY(button);
        CGContextSetLineWidth(ctx, 1.5);
        if (i == 0) {
            line(ctx, button.origin.x + 11, midY, button.origin.x + 24, midY);
            label(ctx, CFSTR("Standard"), CGRectMake(button.origin.x + 26, button.origin.y + 1, 68, 28), 12,
                  CenterLabel);
        } else {
            double sx = button.origin.x + 14;
            CGContextMoveToPoint(ctx, sx, midY);
            CGContextAddCurveToPoint(ctx, sx + 4, midY + 4, sx + 7, midY - 4, sx + 11, midY);
            CGContextAddCurveToPoint(ctx, sx + 14, midY + 3, sx + 16, midY - 2, sx + 18, midY);
            CGContextStrokePath(ctx);
            label(ctx, CFSTR("Sketch"), CGRectMake(button.origin.x + 34, button.origin.y + 1, 56, 28), 12, CenterLabel);
        }
    }
    if (hasFill) {
        enum FillStyle fill = currentFill();
        uiInk(ctx, .95);
        label(ctx, CFSTR("Fill"), CGRectMake(x + 11, y + 8, 58, 28), PopupFont, CenterLabel);
        for (int i = 0; i < FillCount; i++) {
            int id = FillButton + i;
            CGRect button = controlRect(id);
            bool active = (int)fill == i;
            drawPopupTile(ctx, button, active, editor.hover == id);
            CGRect icon = CGRectMake(CGRectGetMidX(button) - 8, CGRectGetMidY(button) - 8, 16, 16);
            CGPathRef r = CGPathCreateWithRoundedRect(icon, 3.5, 3.5, NULL);
            if (i == FillSolid) {
                uiInk(ctx, active ? 1 : .9);
                CGContextAddPath(ctx, r);
                CGContextFillPath(ctx);
            } else {
                if (i == FillTranslucent) {
                    uiInk(ctx, active ? .38 : .28);
                    CGContextAddPath(ctx, r);
                    CGContextFillPath(ctx);
                } else if (i == FillHatched) {
                    CGContextSaveGState(ctx);
                    CGContextAddPath(ctx, r);
                    CGContextClip(ctx);
                    uiInk(ctx, active ? .95 : .82);
                    CGContextSetLineWidth(ctx, 1.15);
                    for (double d = -16; d <= 32; d += 4.5)
                        line(ctx, icon.origin.x + d, icon.origin.y, icon.origin.x + d + 16, icon.origin.y + 16);
                    CGContextRestoreGState(ctx);
                }
                uiInk(ctx, active ? 1 : .85);
                CGContextSetLineWidth(ctx, 1.5);
                CGContextAddPath(ctx, r);
                CGContextStrokePath(ctx);
            }
            CGPathRelease(r);
        }
    }
    CGContextRestoreGState(ctx);
}
