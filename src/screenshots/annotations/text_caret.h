#pragma once
#include "screenshots/annotations/text_format.h"

static void lineBounds(CFStringRef text, CFIndex caret, CFIndex *start, CFIndex *end) {
    CFIndex len = CFStringGetLength(text), s = caret, e = caret;
    while (s > 0 && CFStringGetCharacterAtIndex(text, s - 1) != '\n')
        s--;
    while (e < len && CFStringGetCharacterAtIndex(text, e) != '\n')
        e++;
    *start = s;
    *end = e;
}

enum { CaretSpace = 3 };

// Drawing and pointer hit testing use the same offset into the visible draft.
static CGPoint draftScroll(const TextLayout *l, size_t line, CFIndex offset, CGSize visible) {
    double x = CTLineGetOffsetForStringIndex(l->lines[line], offset, NULL);
    return CGPointMake(fmax(l->minX, x - (visible.width - CaretSpace)),
                       fmax(0, (line + 1) * l->lineHeight - visible.height));
}

static CFIndex caretAtPoint(const TextLayout *l, CFIndex caret, CGRect inner, CGPoint point) {
    if (!l->count)
        return caret;
    size_t active = caretLine(l, caret);
    CGPoint scroll = draftScroll(l, active, caret - l->ranges[active].location, inner.size);
    double row = floor((CGRectGetMaxY(inner) - point.y + scroll.y) / l->lineHeight);
    size_t line = (size_t)fmax(0, fmin(row, l->count - 1));
    CGPoint local = CGPointMake(point.x - inner.origin.x + scroll.x, 0);
    CFIndex idx = CTLineGetStringIndexForPosition(l->lines[line], local);
    return l->ranges[line].location + (idx == kCFNotFound ? l->ranges[line].length : idx);
}

static CFIndex verticalCaret(const TextLayout *l, CFIndex caret, bool up) {
    if (!l->count)
        return caret;
    size_t line = caretLine(l, caret);
    if (up && !line)
        return 0;
    if (!up && line + 1 == l->count)
        return l->ranges[line].location + l->ranges[line].length;
    size_t target = up ? line - 1 : line + 1;
    double x = CTLineGetOffsetForStringIndex(l->lines[line], caret - l->ranges[line].location, NULL);
    CFIndex idx = CTLineGetStringIndexForPosition(l->lines[target], CGPointMake(x, 0));
    if (idx == kCFNotFound)
        idx = up ? 0 : l->ranges[target].length;
    return l->ranges[target].location + idx;
}
