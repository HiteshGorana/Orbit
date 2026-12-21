#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>
#define MSG(type, obj, sel) ((type (*)(id, SEL))objc_msgSend)((id)(obj), sel_registerName(sel))
#define ONE(type, obj, sel, T, x) ((type (*)(id, SEL, T))objc_msgSend)((id)(obj), sel_registerName(sel), x)
#define GET(obj, sel) MSG(id, obj, sel)
#define CLS(name) objc_getClass(name)
#define STR(s) ONE(id, CLS("NSString"), "stringWithUTF8String:", const char *, s)
static inline id uiInkColor(double alpha) {
    return ((id (*)(id, SEL, id, id (^)(id)))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithName:dynamicProvider:"), NULL, ^id(id appearance) {
          __block id color;
          ((void (*)(id, SEL, void (^)(void)))objc_msgSend)(
              appearance, sel_registerName("performAsCurrentDrawingAppearance:"), ^{
                color = ONE(id, GET(CLS("NSColor"), "labelColor"), "colorWithAlphaComponent:", double, alpha);
              });
          return color;
        });
}

static inline CGRect rect(id obj, const char *selector) {
#ifdef __x86_64__
    CGRect result;
    ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&result, obj, sel_registerName(selector));
    return result;
#else
    return MSG(CGRect, obj, selector);
#endif
}
