#pragma once
#include "shared/native.h"
#include <CoreText/CoreText.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

// Font indices are persisted in the low four bits. Append new faces in order.
enum {
    HandFace = 4,
    PatrickFace = 13,
    ExcaliFace = 14,
    FaceMask = 15,
    BoldFace = 16,
    ItalicFace = 32,
    LooseSpacing = 64,
    TightSpacing = 128
};
static const struct {
    const char *family, *compact, *postScript;
} faces[] = {
    {"System", "System", NULL},
    {"Georgia", "Georgia", "Georgia"},
    {"Menlo", "Menlo", "Menlo-Regular"},
    {"Arial", "Arial", "ArialMT"},
    [HandFace] = {"Bradley Hand", "Bradley", "BradleyHandITCTT-Bold"},
    {"Helvetica Neue", "Helvetica", "HelveticaNeue"},
    {"Avenir Next", "Avenir", "AvenirNext-Regular"},
    {"Verdana", "Verdana", "Verdana"},
    {"Trebuchet MS", "Trebuchet", "TrebuchetMS"},
    {"Times New Roman", "Times", "TimesNewRomanPSMT"},
    {"Baskerville", "Baskerville", "Baskerville"},
    {"Palatino", "Palatino", "Palatino-Roman"},
    {"Courier New", "Courier", "CourierNewPSMT"},
    [PatrickFace] = {"Patrick Hand", "Patrick", "PatrickHand-Regular"},
    [ExcaliFace] = {"Excalifont", "Excalifont", "Excalifont-Regular"},
};
enum { FaceCount = sizeof faces / sizeof *faces };
_Static_assert(FaceCount <= FaceMask + 1, "Font index must fit in the capture style byte");

enum { DefaultTextSize = 24 };
enum { TightTag, NormalTag, LooseTag, ResetTag };
static int savedTextFormat(unsigned char format) { return (format & FaceMask) < FaceCount ? format : ExcaliFace; }
static int withSpacing(int format, int tag) {
    int spacing = tag == TightTag ? TightSpacing : tag == LooseTag ? LooseSpacing : 0;
    return (format & ~(LooseSpacing | TightSpacing)) | spacing;
}
static int spacingTag(int format) {
    return format & TightSpacing ? TightTag : format & LooseSpacing ? LooseTag : NormalTag;
}

enum LabelStyle { CenterLabel = -2, MarkerLabel = -1 };
static const int pointSizes[] = {12, 14, 16, 18, 20, 24, 28, 32, 36, 48, 64, 72, 96};

static CFDictionaryRef labelAttributes(CTFontRef font) {
    return CFDictionaryCreate(NULL, (const void *[]){kCTFontAttributeName, kCTForegroundColorFromContextAttributeName},
                              (const void *[]){font, kCFBooleanTrue}, 2, &kCFTypeDictionaryKeyCallBacks,
                              &kCFTypeDictionaryValueCallBacks);
}
// Keep the bundled outlines private to the editor. No system font registration.
static CGFontRef bundledHand(int index) {
    static CGFontRef fonts[FaceCount];
    static dispatch_once_t once[FaceCount];
    dispatch_once(&once[index], ^{
      CFStringRef name = (CFStringRef)STR(faces[index].postScript);
      CFBundleRef app = CFBundleGetMainBundle();
      CFURLRef url = CFBundleCopyResourceURL(app, name, CFSTR("ttf"), NULL);
      CGDataProviderRef data = url ? CGDataProviderCreateWithURL(url) : NULL;
      if (url)
          CFRelease(url);
      // Standalone test executables run from the repository root.
      if (!data && !CFBundleGetIdentifier(app))
          data = CGDataProviderCreateWithFilename(index == PatrickFace ? "resources/PatrickHand-Regular.ttf"
                                                                       : "resources/Excalifont-Regular.ttf");
      if (data) {
          fonts[index] = CGFontCreateWithDataProvider(data);
          CGDataProviderRelease(data);
      }
    });
    return fonts[index];
}
static CTLineRef labelLine(CFStringRef text, double size, int style) {
    CTFontRef font;
    int face = style & FaceMask;
    bool hand = style >= 0 && (face == HandFace || face == PatrickFace || face == ExcaliFace);
    if (hand) {
        CGAffineTransform slant = CGAffineTransformMake(1, 0, .2, 1, 0, 0);
        const CGAffineTransform *matrix = style & ItalicFace ? &slant : NULL;
        CGFontRef bundled = face == HandFace ? NULL : bundledHand(face);
        font = bundled ? CTFontCreateWithGraphicsFont(bundled, size, matrix, NULL)
                       : CTFontCreateWithName((CFStringRef)STR(faces[HandFace].postScript), size, matrix);
    } else if (style >= 0) {
        font = face ? CTFontCreateWithName((CFStringRef)STR(faces[face].postScript), size, NULL)
                    : CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL);
        CTFontSymbolicTraits traits =
            (style & BoldFace ? kCTFontBoldTrait : 0) | (style & ItalicFace ? kCTFontItalicTrait : 0);
        if (traits) {
            CTFontRef variant = CTFontCreateCopyWithSymbolicTraits(font, size, NULL, traits, traits);
            if (variant) {
                CFRelease(font);
                font = variant;
            }
        }
    } else if (style == MarkerLabel) {
        id semibold = ((id (*)(id, SEL, double, double))objc_msgSend)(
            (id)CLS("NSFont"), sel_registerName("systemFontOfSize:weight:"), size, .23);
        font = CFRetain(semibold);
    } else {
        font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL);
    }
    CFDictionaryRef attrs = labelAttributes(font);
    CFMutableAttributedStringRef string = CFAttributedStringCreateMutable(NULL, 0);
    CFAttributedStringReplaceString(string, CFRangeMake(0, 0), text);
    CFRange range = CFRangeMake(0, CFStringGetLength(text));
    CFAttributedStringSetAttributes(string, range, attrs, true);
    if (hand && (style & BoldFace)) {
        double stroke = -2;
        CFNumberRef weight = CFNumberCreate(NULL, kCFNumberDoubleType, &stroke);
        CFAttributedStringSetAttribute(string, range, kCTStrokeWidthAttributeName, weight);
        CFRelease(weight);
    }
    if (style >= 0 && (style & (LooseSpacing | TightSpacing))) {
        double spacing = size * (style & LooseSpacing ? .12 : -.04);
        CFNumberRef kern = CFNumberCreate(NULL, kCFNumberDoubleType, &spacing);
        CFAttributedStringSetAttribute(string, range, kCTKernAttributeName, kern);
        CFRelease(kern);
    }
    CTLineRef run = CTLineCreateWithAttributedString(string);
    CFRelease(string);
    CFRelease(attrs);
    CFRelease(font);
    return run;
}
typedef struct {
    CTLineRef *lines;
    CFRange *ranges;
    size_t count;
    double minX, width, height, lineHeight, ascent, descent;
} TextLayout;
static void freeTextLayout(TextLayout *l);
static TextLayout makeTextLayout(CFStringRef text, double size, int style) {
    CFIndex len = CFStringGetLength(text);
    size_t count = 1;
    for (CFIndex i = 0; i < len; i++)
        if (CFStringGetCharacterAtIndex(text, i) == '\n')
            count++;
    TextLayout l = {.lines = calloc(count, sizeof *l.lines), .ranges = calloc(count, sizeof *l.ranges), .count = count};
    if (!l.lines || !l.ranges) {
        free(l.lines);
        free(l.ranges);
        return (TextLayout){0};
    }
    CTLineRef metrics = labelLine(CFSTR("Ag"), size, style);
    if (!metrics) {
        freeTextLayout(&l);
        return l;
    }
    CGFloat ascent = 0, descent = 0, leading = 0;
    CTLineGetTypographicBounds(metrics, &ascent, &descent, &leading);
    CFRelease(metrics);
    l.ascent = ascent;
    l.descent = descent;
    l.lineHeight = fmax(ceil(ascent + descent + leading), ceil(size * 1.2));
    double minX = 0, maxX = 0;
    CFIndex start = 0;
    size_t line = 0;
    for (CFIndex i = 0; i <= len; i++) {
        if (i == len || CFStringGetCharacterAtIndex(text, i) == '\n') {
            CFRange r = CFRangeMake(start, i - start);
            l.ranges[line] = r;
            CFStringRef sub = CFStringCreateWithSubstring(NULL, text, r);
            if (!sub || !(l.lines[line] = labelLine(sub, size, style))) {
                if (sub)
                    CFRelease(sub);
                freeTextLayout(&l);
                return l;
            }
            CFRelease(sub);
            double w = CTLineGetTypographicBounds(l.lines[line], NULL, NULL, NULL);
            CGRect g = CTLineGetBoundsWithOptions(l.lines[line], kCTLineBoundsUseGlyphPathBounds);
            if (!CGRectIsEmpty(g)) {
                minX = fmin(minX, CGRectGetMinX(g));
                maxX = fmax(maxX, CGRectGetMaxX(g));
            }
            maxX = fmax(maxX, w);
            line++;
            start = i + 1;
        }
    }
    l.minX = minX;
    l.width = maxX - minX;
    l.height = (count - 1) * l.lineHeight + ascent + descent;
    return l;
}
static void freeTextLayout(TextLayout *l) {
    for (size_t i = 0; i < l->count; i++)
        if (l->lines[i])
            CFRelease(l->lines[i]);
    free(l->lines);
    free(l->ranges);
    *l = (TextLayout){0};
}
static size_t caretLine(const TextLayout *l, CFIndex caret) {
    for (size_t i = 0; i < l->count; i++)
        if (caret >= l->ranges[i].location && caret <= l->ranges[i].location + l->ranges[i].length)
            return i;
    return l->count - 1;
}
static bool label(CGContextRef ctx, CFStringRef text, CGRect box, double size, int style) {
    if (style >= 0 && CFStringFind(text, CFSTR("\n"), 0).location != kCFNotFound) {
        TextLayout l = makeTextLayout(text, size, style);
        if (!l.count)
            return false;
        double fit = fmin(box.size.width / fmax(1, l.width), box.size.height / fmax(1, l.height));
        CGContextSaveGState(ctx);
        CGContextClipToRect(ctx, box);
        CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(fit, fit));
        for (size_t i = 0; i < l.count; i++) {
            CGContextSetTextPosition(ctx, box.origin.x - fit * l.minX,
                                     CGRectGetMaxY(box) - fit * (l.ascent + i * l.lineHeight));
            CTLineDraw(l.lines[i], ctx);
        }
        CGContextRestoreGState(ctx);
        freeTextLayout(&l);
        return true;
    }
    CTLineRef run = labelLine(text, size, style);
    if (!run)
        return false;
    CGFloat ascent, descent;
    double width = CTLineGetTypographicBounds(run, &ascent, &descent, NULL);
    double fit = width > box.size.width ? box.size.width / width : 1;
    double x = CGRectGetMidX(box) - width * fit / 2;
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx, box);
    if (style != CenterLabel) {
        CGRect glyphs = CTLineGetBoundsWithOptions(run, kCTLineBoundsUseGlyphPathBounds);
        if (!CGRectIsEmpty(glyphs))
            fit = style == MarkerLabel ? fmin(1, box.size.width * .72 / glyphs.size.width)
                                       : fmin(box.size.width / glyphs.size.width, box.size.height / glyphs.size.height);
        else
            glyphs = CGRectZero;
        CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(fit, fit));
        CGContextSetTextPosition(ctx, CGRectGetMidX(box) - fit * CGRectGetMidX(glyphs),
                                 CGRectGetMidY(box) - fit * CGRectGetMidY(glyphs));
    } else {
        CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(fit, 1));
        CGContextSetTextPosition(ctx, x, CGRectGetMidY(box) - (ascent - descent) / 2);
    }
    CTLineDraw(run, ctx);
    CGContextRestoreGState(ctx);
    CFRelease(run);
    return true;
}
