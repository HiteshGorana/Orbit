#pragma once
#include "screenshots/annotations/text_caret.h"

enum { DraftPadX = 4, DraftPadY = 2 };
static CGRect draftInner(void) {
    return CGRectInset(editor.draftBox, fmin(DraftPadX, editor.draftBox.size.width / 4),
                       fmin(DraftPadY, editor.draftBox.size.height / 4));
}
static CGPoint draftHandle(void) { return CGPointMake(CGRectGetMaxX(editor.draftBox), CGRectGetMinY(editor.draftBox)); }
static void fitDraftBox(void) {
    TextLayout l = makeTextLayout(editor.draft, editor.draftSize, editor.draftFormat);
    if (!l.count)
        return;
    double minW = fmax(24, editor.draftSize * .8);
    double w = fmin(fmax(minW, l.width + CaretSpace) + 2 * DraftPadX, editor.crop.size.width);
    double h = fmin(fmax(l.lineHeight, l.height) + 2 * DraftPadY, editor.crop.size.height);
    CGRect box = CGRectMake(editor.draftBox.origin.x, CGRectGetMaxY(editor.draftBox) - h, w, h);
    editor.draftBox = moveBox(box, CGPointZero, editor.crop);
    freeTextLayout(&l);
}
static void drawDraft(CGContextRef ctx) {
    CGRect inner = draftInner();
    TextLayout l = makeTextLayout(editor.draft, editor.draftSize, editor.draftFormat);
    if (!l.count)
        return;
    size_t activeLine = caretLine(&l, editor.caret);
    CFIndex activeOffset = editor.caret - l.ranges[activeLine].location;
    CGPoint scroll = draftScroll(&l, activeLine, activeOffset, inner.size);
    InkStyle style = currentStyle();
    CGContextSaveGState(ctx);
    // Keep the contrast treatment local to the live editor, outside annotation export.
    const double *rgb = colors[style.color];
    bool darkInk = .2126 * rgb[0] + .7152 * rgb[1] + .0722 * rgb[2] < .45;
    CGColorRef shadow = CGColorCreateGenericGray(darkInk ? 1 : 0, .85);
    CGContextClipToRect(ctx, inner);
    for (size_t i = 0; i < l.count; i++) {
        double top = CGRectGetMaxY(inner) - i * l.lineHeight + scroll.y;
        double baseline = top - l.ascent;
        double lw = CTLineGetTypographicBounds(l.lines[i], NULL, NULL, NULL);
        if (editor.draftAll && lw > 0) {
            CGContextSetRGBFillColor(ctx, .24, .54, 1, .3);
            rounded(ctx, CGRectMake(inner.origin.x - scroll.x, top - l.lineHeight, lw, l.lineHeight), 2);
        }
        CGContextSaveGState(ctx);
        CGContextSetShadowWithColor(ctx, CGSizeZero, 2, shadow);
        ink(ctx, style.color, 1);
        CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
        CGContextSetTextPosition(ctx, inner.origin.x - scroll.x, baseline);
        CTLineDraw(l.lines[i], ctx);
        CGContextRestoreGState(ctx);
        if (!editor.draftAll && i == activeLine) {
            double cx = inner.origin.x + CTLineGetOffsetForStringIndex(l.lines[i], activeOffset, NULL) - scroll.x;
            CGContextSetShadowWithColor(ctx, CGSizeZero, 2, CGColorGetConstantColor(kCGColorBlack));
            CGContextSetGrayFillColor(ctx, 1, 1);
            CGContextFillRect(ctx, CGRectMake(cx, top - l.lineHeight + 1, 1.5, fmax(4, l.lineHeight - 2)));
        }
    }
    CGContextRestoreGState(ctx);
    CGColorRelease(shadow);
    freeTextLayout(&l);
    CGContextSaveGState(ctx);
    CGContextSetRGBStrokeColor(ctx, .24, .54, 1, .9);
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokeRect(ctx, CGRectInset(editor.draftBox, .5, .5));
    CGPoint h = draftHandle();
    CGRect knob = CGRectMake(h.x - 3.5, h.y - 3.5, 7, 7);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillEllipseInRect(ctx, knob);
    CGContextStrokeEllipseInRect(ctx, knob);
    CGContextRestoreGState(ctx);
}

static void startText(CGPoint point, Mark *mark) {
    double size = mark ? mark->shape.textSize : defaultSize;
    editor.drawing.selected = mark;
    if (editor.draft)
        CFRelease(editor.draft);
    editor.draft = mark ? CFStringCreateMutableCopy(NULL, 0, mark->shape.text) : CFStringCreateMutable(NULL, 0);
    editor.draftSize = size;
    editor.draftFormat = mark ? mark->shape.textFormat : defaultFormat;
    editor.caret = CFStringGetLength(editor.draft);
    editor.draftAll = mark != NULL && editor.caret > 0;
    editor.draftBox = mark ? CGRectInset(mark->shape.box, -DraftPadX, -DraftPadY)
                           : CGRectMake(point.x - DraftPadX, point.y - size * .6, 24, size * 1.2 + 2 * DraftPadY);
    fitDraftBox();
}
static void clearDraft(void) {
    CFStringDelete(editor.draft, CFRangeMake(0, CFStringGetLength(editor.draft)));
    editor.caret = 0;
    editor.draftAll = false;
}
static void insertDraft(CFStringRef text) {
    if (!editor.draft || !text)
        return;
    CFIndex n = CFStringGetLength(text);
    UniChar stack[64];
    UniChar *buf = n <= 64 ? stack : malloc((size_t)n * sizeof *buf);
    if (!buf)
        return;
    CFIndex out = 0;
    for (CFIndex i = 0; i < n; i++) {
        UniChar c = CFStringGetCharacterAtIndex(text, i);
        if (c == '\r') {
            if (i + 1 < n && CFStringGetCharacterAtIndex(text, i + 1) == '\n')
                continue;
            c = '\n';
        } else if ((c < 0x20 && c != '\n') || c == 0x7F || (c >= 0xF700 && c <= 0xF8FF))
            continue;
        buf[out++] = c;
    }
    if (out) {
        CGRect old = editor.draftBox;
        if (editor.draftAll)
            clearDraft();
        CFStringRef chunk = CFStringCreateWithCharacters(NULL, buf, out);
        CFStringInsert(editor.draft, editor.caret, chunk);
        CFRelease(chunk);
        editor.caret += out;
        fitDraftBox();
        invalidate(editor.active, CGRectUnion(old, editor.draftBox));
    }
    if (buf != stack)
        free(buf);
}

static bool finishText(void) {
    if (editor.editingStart || editor.editingNumber) {
        finishNumber(true);
        return true;
    }
    CFMutableStringRef value = editor.draft;
    if (!value)
        return true;
    Mark *mark = editor.drawing.selected;
    if (CFStringGetLength(value)) {
        double angle = mark ? mark->shape.angle : 0;
        double size = editor.draftSize;
        CGRect box = mark ? mark->shape.box : draftInner();
        if (!mark || mark->shape.textFormat != editor.draftFormat || size != mark->shape.textSize ||
            !CFEqual(mark->shape.text, value)) {
            if (CFStringFind(value, CFSTR("\n"), 0).location != kCFNotFound) {
                TextLayout l = makeTextLayout(value, size, editor.draftFormat);
                if (!l.count)
                    return false;
                CGSize sz = CGSizeMake(fmax(1, l.width), fmax(1, l.height));
                box.origin.y = mark ? CGRectGetMidY(box) - sz.height / 2 : CGRectGetMaxY(box) - sz.height;
                box.size = sz;
                freeTextLayout(&l);
            } else {
                CTLineRef run = labelLine(value, size, editor.draftFormat);
                if (!run)
                    return false;
                CGRect glyphs = CTLineGetBoundsWithOptions(run, kCTLineBoundsUseGlyphPathBounds);
                CFRelease(run);
                if (!CGRectIsEmpty(glyphs)) {
                    box.origin.y = CGRectGetMidY(box) - glyphs.size.height / 2;
                    box.size = glyphs.size;
                }
            }
        }
        box = moveBox(box, CGPointZero, editor.crop);
        InkStyle style = currentStyle();
        CGPathRef erased = mark ? CGPathRetain(mark->shape.erased) : NULL;
        if (mark) {
            revise(&editor.drawing, mark);
            releaseShape(mark->shape);
        } else
            mark = addMark(&editor.drawing, (Shape){0});
        mark->shape = (Shape){.tool = Text,
                              .style = style,
                              .box = box,
                              .angle = angle,
                              .textSize = size,
                              .erased = erased,
                              .textFormat = editor.draftFormat,
                              .text = CFStringCreateCopy(NULL, value)};
        CGRect bounds = textBounds(mark->shape);
        double fit = fmin(editor.crop.size.width / bounds.size.width, editor.crop.size.height / bounds.size.height);
        if (fit < 1) {
            mark->shape.textSize *= fit;
            mark->shape.box = CGRectInset(box, box.size.width * (1 - fit) / 2, box.size.height * (1 - fit) / 2);
        }
        mark->shape.box = positionText(mark->shape, CGPointZero, editor.crop);
        editor.drawing.selected = mark;
    } else if (mark) {
        revise(&editor.drawing, mark);
        releaseShape(mark->shape);
        mark->shape = (Shape){0};
        editor.drawing.selected = NULL;
    }
    editor.draft = NULL;
    editor.draftAll = false;
    editor.caret = 0;
    CFRelease(value);
    return true;
}

static void applyFormat(int format, double size) {
    if (format == currentFormat() && size == currentSize())
        return;
    Mark *mark = selectedText();
    bool committed = mark && !editor.draft;
    if (committed)
        startText(CGPointZero, mark);
    if (!mark) {
        defaultFormat = format;
        defaultSize = size;
    }
    if (editor.draft) {
        editor.draftFormat = format;
        editor.draftSize = size;
        fitDraftBox();
        if (committed)
            finishText();
    }
    redraw(editor.active);
}
static void chooseFormat(id self, SEL cmd, id item) {
    (void)cmd;
    int tag = MSG(long, item, "tag");
    int format = currentFormat();
    double size = currentSize();
    if (self == editor.formatButtons[0])
        format = (format & ~FaceMask) | tag;
    else if (self == editor.formatButtons[SizeChoice - FontChoice])
        size = tag;
    else if (tag == ResetTag) {
        format = ExcaliFace;
        size = DefaultTextSize;
    } else {
        format = withSpacing(format, tag);
    }
    applyFormat(format, size);
}

static bool pressDraft(CGPoint point) {
    CGPoint h = draftHandle();
    if (hypot(point.x - h.x, point.y - h.y) <= 8) {
        editor.gesture = ResizeDraft;
        editor.start = point;
        editor.initial = editor.draftBox;
        editor.draftStartSize = editor.draftSize;
        return true;
    }
    if (!CGRectContainsPoint(editor.draftBox, point))
        return false;
    TextLayout l = makeTextLayout(editor.draft, editor.draftSize, editor.draftFormat);
    editor.caret = caretAtPoint(&l, editor.caret, draftInner(), point);
    freeTextLayout(&l);
    editor.draftAll = false;
    invalidate(editor.active, editor.draftBox);
    return true;
}

static void resizeDraft(CGPoint point) {
    CGRect before = editor.draftBox;
    double anchorX = CGRectGetMinX(editor.initial), anchorY = CGRectGetMaxY(editor.initial);
    double scale = fmax((point.x - anchorX) / fmax(12, editor.initial.size.width),
                        (anchorY - point.y) / fmax(12, editor.initial.size.height));
    editor.draftSize = clamp(editor.draftStartSize * scale, 10, 144);
    editor.draftBox = editor.initial;
    fitDraftBox();
    invalidate(editor.active, CGRectUnion(before, editor.draftBox));
}

static void draftKey(id event, unsigned short key, unsigned long mods) {
    if (key == kVK_Return || key == kVK_ANSI_KeypadEnter) {
        if (mods & (kCGEventFlagMaskShift | kCGEventFlagMaskAlternate)) {
            insertDraft(CFSTR("\n"));
            return;
        }
        finishText();
        redraw(editor.active);
        return;
    }
    CFIndex len = CFStringGetLength(editor.draft);
    CGRect old = editor.draftBox;
    if (mods & kCGEventFlagMaskCommand) {
        if (key == kVK_ANSI_A) {
            editor.draftAll = len > 0;
            editor.caret = len;
            invalidate(editor.active, editor.draftBox);
        } else if (key == kVK_ANSI_V) {
            id pasted = ONE(id, editor.board, "stringForType:", id, STR("public.utf8-plain-text"));
            if (pasted)
                insertDraft((CFStringRef)pasted);
        } else if (key == kVK_ANSI_X && editor.draftAll && len) {
            MSG(long, editor.board, "clearContents");
            ((BOOL (*)(id, SEL, id, id))objc_msgSend)(editor.board, sel_registerName("setString:forType:"),
                                                      (id)editor.draft, STR("public.utf8-plain-text"));
            clearDraft();
            fitDraftBox();
            invalidate(editor.active, CGRectUnion(old, editor.draftBox));
        } else if (key == kVK_LeftArrow || key == kVK_RightArrow) {
            CFIndex start, end;
            lineBounds(editor.draft, editor.caret, &start, &end);
            editor.caret = key == kVK_LeftArrow ? start : end;
            editor.draftAll = false;
            invalidate(editor.active, editor.draftBox);
        } else if (key == kVK_Delete && (editor.draftAll || editor.caret > 0)) {
            if (editor.draftAll) {
                clearDraft();
            } else {
                CFIndex start, end;
                lineBounds(editor.draft, editor.caret, &start, &end);
                if (editor.caret > start) {
                    CFStringDelete(editor.draft, CFRangeMake(start, editor.caret - start));
                    editor.caret = start;
                }
            }
            fitDraftBox();
            invalidate(editor.active, CGRectUnion(old, editor.draftBox));
        }
        return;
    }
    if (key == kVK_Delete) {
        if (editor.draftAll)
            clearDraft();
        else if (editor.caret > 0) {
            CFRange r = CFStringGetRangeOfComposedCharactersAtIndex(editor.draft, editor.caret - 1);
            CFStringDelete(editor.draft, r);
            editor.caret = r.location;
        }
        fitDraftBox();
        invalidate(editor.active, CGRectUnion(old, editor.draftBox));
        return;
    }
    if (key == kVK_ForwardDelete) {
        if (editor.draftAll)
            clearDraft();
        else if (editor.caret < len)
            CFStringDelete(editor.draft, CFStringGetRangeOfComposedCharactersAtIndex(editor.draft, editor.caret));
        fitDraftBox();
        invalidate(editor.active, CGRectUnion(old, editor.draftBox));
        return;
    }
    if (key == kVK_LeftArrow || key == kVK_RightArrow || key == kVK_Home || key == kVK_End || key == kVK_UpArrow ||
        key == kVK_DownArrow) {
        if (key == kVK_Home || key == kVK_End) {
            CFIndex start, end;
            lineBounds(editor.draft, editor.caret, &start, &end);
            editor.caret = key == kVK_Home ? start : end;
        } else if (key == kVK_UpArrow || key == kVK_DownArrow) {
            TextLayout l = makeTextLayout(editor.draft, editor.draftSize, editor.draftFormat);
            editor.caret = verticalCaret(&l, editor.caret, key == kVK_UpArrow);
            freeTextLayout(&l);
        } else if (key == kVK_LeftArrow)
            editor.caret = editor.draftAll ? 0
                           : editor.caret > 0
                               ? CFStringGetRangeOfComposedCharactersAtIndex(editor.draft, editor.caret - 1).location
                               : 0;
        else if (editor.draftAll)
            editor.caret = len;
        else if (editor.caret < len) {
            CFRange r = CFStringGetRangeOfComposedCharactersAtIndex(editor.draft, editor.caret);
            editor.caret = r.location + r.length;
        }
        editor.draftAll = false;
        invalidate(editor.active, editor.draftBox);
        return;
    }
    if (!(mods & kCGEventFlagMaskControl))
        insertDraft((CFStringRef)GET(event, "characters"));
}
