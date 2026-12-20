#include "screenshots/annotations/text_caret.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void checkCaret(void) {
    CFIndex start, end;
    lineBounds(CFSTR("Hi\n\nA"), 3, &start, &end);
    assert(start == 3 && end == 3);
    lineBounds(CFSTR("Hi\n\nA"), 2, &start, &end);
    assert(start == 0 && end == 2);

    TextLayout l = makeTextLayout(CFSTR("abcdef\nabcdef"), 24, 0);
    assert(l.count == 2);
    assert(verticalCaret(&l, 4, false) == 11);
    assert(verticalCaret(&l, 11, true) == 4);
    assert(verticalCaret(&l, 4, true) == 0);
    assert(verticalCaret(&l, 11, false) == 13);

    // Only the second row fits. The active caret sits three points from the right.
    CGRect inner = CGRectMake(12, 20, 24, l.lineHeight);
    CGPoint point = CGPointMake(CGRectGetMaxX(inner) - 3, CGRectGetMidY(inner));
    assert(caretAtPoint(&l, 11, inner, point) == 11);
    point.y += l.lineHeight;
    assert(caretAtPoint(&l, 11, inner, point) == 4);
    freeTextLayout(&l);
}

int main(void) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    checkCaret();
    assert(HandFace == 4 && !strcmp(faces[HandFace].family, "Bradley Hand"));
    for (int value = 0; value <= 255; value++)
        assert(savedTextFormat(value) == ((value & FaceMask) < FaceCount ? value : ExcaliFace));

    int hand = HandFace | BoldFace | ItalicFace;
    int tight = withSpacing(hand, TightTag);
    int loose = withSpacing(tight, LooseTag);
    assert(spacingTag(tight) == TightTag && spacingTag(loose) == LooseTag);
    assert(withSpacing(loose, NormalTag) == hand);
    assert(DefaultTextSize == 24 && pointSizes[0] == 12);

    TextLayout text = makeTextLayout(CFSTR("Hi\n\nA"), DefaultTextSize, hand);
    assert(text.count == 3 && text.width > 0 && text.height > 2 * text.lineHeight);
    assert(caretLine(&text, 2) == 0 && caretLine(&text, 3) == 1 && caretLine(&text, 4) == 2);
    freeTextLayout(&text);
    assert(!text.lines && !text.ranges && !text.count);

    CGContextRef ctx = CGBitmapContextCreate(NULL, 256, 128, 8, 0, NULL, kCGImageAlphaOnly);
    assert(ctx);
    CGRect box = CGRectMake(0, 0, 256, 128);
    for (int face = 0; face < FaceCount; face++) {
        TextLayout a = makeTextLayout(CFSTR("Spacing test"), 24, face | TightSpacing);
        TextLayout b = makeTextLayout(CFSTR("Spacing test"), 24, face | LooseSpacing);
        assert(a.width > 0 && b.width > a.width);
        freeTextLayout(&a);
        freeTextLayout(&b);
    }
    label(ctx, CFSTR("Hello\nOrbit"), box, DefaultTextSize, hand);
    const unsigned char *pixels = CGBitmapContextGetData(ctx);
    size_t bytes = CGBitmapContextGetBytesPerRow(ctx) * CGBitmapContextGetHeight(ctx);
    size_t i = 0;
    while (i < bytes && !pixels[i])
        i++;
    assert(i < bytes);
    CGContextRelease(ctx);
    MSG(void, pool, "drain");
    puts("Text formatting and layout passed");
    return 0;
}
