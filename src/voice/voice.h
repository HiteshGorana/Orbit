#pragma once
#include "voice/waveform.h"
#include <os/lock.h>
#include <stdatomic.h>

extern id const AVMediaTypeAudio;
extern int orbitVoiceAnalyzerAvailable(void);
extern void orbitVoicePrepareModel(bool hindi, bool install, void (^completion)(int32_t status));
extern bool orbitVoiceAnalyzerStart(uint64_t gen, const void *formatPtr, bool hindi,
                                    void (*onResult)(uint64_t gen, const char *utf8, bool isFinal));
extern void orbitVoiceAnalyzerAppend(uint64_t gen, const void *bufferPtr);
extern void orbitVoiceAnalyzerFinish(uint64_t gen);
extern void orbitVoiceAnalyzerCancel(uint64_t gen);

enum {
    VoiceKeyFn = 63,
    VoiceKeyEsc = 53,
    VoiceKeyReturn = 36,
    VoiceKeyEnter = 76,
    VoiceTaskHintDictation = 1,
    VoiceMaxEmptyRollovers = 5,
};

#define VOICE_TAIL_DRAIN_MS 200
#define VOICE_TRANSCRIBE_TIMEOUT_SEC 3.5

typedef struct {
    id panel;
    id fxView;
    id waveView;
    id cancelBtn;
    id confirmBtn;
    id audioEngine;
    id recognizer;
    id request;
    id tapRequest; // guarded by reqLock for zero-drop rollover
    id task;
    id committedText;  // retained NSMutableString, accumulates sentences across pauses
    id currentSegment; // retained NSString, latest non-empty partial for active task
    os_unfair_lock reqLock;
    CFMachPortRef tap;
    CFRunLoopSourceRef tapSource;
    CFMachPortRef keyTap;
    CFRunLoopSourceRef keyTapSource;
    dispatch_queue_t audioQueue;
    dispatch_queue_t insertQueue;
    dispatch_source_t timer;
    dispatch_source_t transcribeTimeout;
    VoiceMachine machine;
    VoiceWaveform waveform;
    _Atomic float sharedRms;
    _Atomic uint64_t atomicGen;
    _Atomic uint64_t atomicTaskGen;
    _Atomic int speechAuthorized; // 0 = unknown, 1 = yes, -1 = no
    _Atomic int micAuthorized;
    uint64_t sessionGen;
    uint64_t taskGen;
    int emptyRollovers;
    bool usingAnalyzer;
    bool engineRunning;
    double lastTickTime;
    double currentW;
    double startW;
    double targetW;
    double currentH;
    double startH;
    double targetH;
    double expandStart;
    double currentAlpha;
    double startAlpha;
    double targetAlpha;
    double appliedAlpha;
    double fadeStart;
    double btnAlpha;
    double btnStartAlpha;
    double btnTargetAlpha;
    double appliedBtnAlpha;
    double dotsBlend; // 0 = waveform bars, 1 = three transcribing dots
    double dotsPhase;
    double screenCenterX;
    double screenBottomY;
    float lastDrawnDisplay[VoiceBarCount];
    double lastDrawnDotsBlend;
    bool appliedBtnsShown;
    bool motionEnabled;
    bool visible;
    bool dismissing;
    bool recording;
    bool animRunning;
    bool cancelHover;
    bool cancelPressed;
    bool confirmHover;
    bool confirmPressed;
    bool fnIsDown;
    bool consumedFnDown;
    bool hasColorCache;
    CGColorRef barColor;
    CGColorRef borderColor;
    CGColorRef btnFillRest;
    CGColorRef btnFillHover;
    CGColorRef btnFillPress;
    CGColorRef glyphColor;
} VoiceController;

static VoiceController voice;
static bool voiceDisabled;
typedef enum { VoiceEnglish, VoiceHindi, VoiceHinglish, VoiceLanguageCount } VoiceLanguage;
static const char *const voiceLanguages[] = {"English", "Hindi", "Hinglish"};
static VoiceLanguage voiceLanguage;
static void managerError(const char *title, const char *reason);

static id newVoiceRecognizer(VoiceLanguage language) {
    // Use the exact locale advertised by Speech, including the transliteration variant.
    id locales = GET(GET(CLS("SFSpeechRecognizer"), "supportedLocales"), "allObjects");
    id current = GET(CLS("NSLocale"), "currentLocale");
    id best = NULL;
    int score = 0;
    for (long i = 0; i < MSG(long, locales, "count"); i++) {
        id locale = ONE(id, locales, "objectAtIndex:", long, i);
        id identifier = GET(locale, "localeIdentifier");
        id code = GET(locale, "languageCode");
        int rank = 0;
        if (language == VoiceEnglish && ONE(BOOL, code, "isEqualToString:", id, STR("en"))) {
            rank = ONE(BOOL, GET(locale, "countryCode"), "isEqual:", id, GET(current, "countryCode")) ? 3
                   : ONE(BOOL, GET(locale, "countryCode"), "isEqualToString:", id, STR("IN"))         ? 2
                                                                                                      : 1;
        } else if (language == VoiceHindi) {
            rank = ONE(BOOL, identifier, "isEqualToString:", id, STR("hi-IN")) ||
                   ONE(BOOL, identifier, "isEqualToString:", id, STR("hi_IN"));
        } else if (language == VoiceHinglish) {
            rank = ONE(BOOL, identifier, "isEqualToString:", id, STR("hi-IN-translit")) ? 2
                   : ONE(BOOL, identifier, "isEqualToString:", id, STR("hi-Latn"))      ? 1
                                                                                        : 0;
        }
        if (rank > score) {
            best = locale;
            score = rank;
        }
    }
    if (!best)
        return NULL;
    id recognizer = ONE(id, GET(CLS("SFSpeechRecognizer"), "alloc"), "initWithLocale:", id, best);
    if (!ONE(BOOL, GET(recognizer, "locale"), "isEqual:", id, best) ||
        (language != VoiceHinglish && !MSG(BOOL, recognizer, "supportsOnDeviceRecognition"))) {
        MSG(void, recognizer, "release");
        return NULL;
    }
    return recognizer;
}

static bool voiceTypingEnabled(void) { return !voiceDisabled; }

static void loadVoicePreference(id defaults) {
    id saved = ONE(id, defaults, "stringForKey:", id, STR("VoiceLanguage"));
    voiceLanguage = VoiceEnglish;
    for (int i = 0; i < VoiceLanguageCount; i++)
        if (ONE(BOOL, saved, "isEqualToString:", id, STR(voiceLanguages[i])))
            voiceLanguage = (VoiceLanguage)i;
    voiceDisabled = defaults && ONE(BOOL, defaults, "boolForKey:", id, STR("DisableVoiceTyping"));
}

static double voiceNow(void) { return (double)clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e9; }

static BOOL voicePanelCannotBecomeKey(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return NO;
}

static BOOL voiceAcceptsFirstMouse(id self, SEL cmd, id event) {
    (void)self;
    (void)cmd;
    (void)event;
    return YES;
}

static void voiceReleaseColorCache(void) {
    if (voice.barColor)
        CGColorRelease(voice.barColor);
    if (voice.borderColor)
        CGColorRelease(voice.borderColor);
    if (voice.btnFillRest)
        CGColorRelease(voice.btnFillRest);
    if (voice.btnFillHover)
        CGColorRelease(voice.btnFillHover);
    if (voice.btnFillPress)
        CGColorRelease(voice.btnFillPress);
    if (voice.glyphColor)
        CGColorRelease(voice.glyphColor);
    voice.barColor = voice.borderColor = voice.btnFillRest = NULL;
    voice.btnFillHover = voice.btnFillPress = voice.glyphColor = NULL;
    voice.hasColorCache = false;
}

static CGColorRef voiceRetainSrgb(double r, double g, double b, double a) {
    id c = ((id (*)(id, SEL, double, double, double, double))objc_msgSend)(
        (id)CLS("NSColor"), sel_registerName("colorWithSRGBRed:green:blue:alpha:"), r, g, b, a);
    CGColorRef cg = MSG(CGColorRef, c, "CGColor");
    return cg ? CGColorRetain(cg) : NULL;
}

static void voiceRefreshColors(void) {
    if (!voice.fxView)
        return;
    voiceReleaseColorCache();
    // Matte-black capsule with crisp off-white outline (appearance-independent).
    CGColorRef bg = voiceRetainSrgb(0.04, 0.04, 0.04, 1.0);
    voice.barColor = voiceRetainSrgb(0.96, 0.94, 0.89, 1.0);
    voice.borderColor = voiceRetainSrgb(0.96, 0.94, 0.89, 1.0);
    voice.btnFillRest = voiceRetainSrgb(0.28, 0.28, 0.28, 0.88);
    voice.btnFillHover = voiceRetainSrgb(0.38, 0.38, 0.38, 0.92);
    voice.btnFillPress = voiceRetainSrgb(0.48, 0.48, 0.48, 0.96);
    voice.glyphColor = voiceRetainSrgb(0.96, 0.94, 0.89, 1.0);
    voice.hasColorCache = true;
    id layer = GET(voice.fxView, "layer");
    if (bg) {
        ONE(void, layer, "setBackgroundColor:", CGColorRef, bg);
        CGColorRelease(bg);
    }
    ONE(void, layer, "setBorderColor:", CGColorRef, voice.borderColor);
    if (voice.waveView)
        ONE(void, voice.waveView, "setNeedsDisplay:", BOOL, YES);
    if (voice.cancelBtn)
        ONE(void, voice.cancelBtn, "setNeedsDisplay:", BOOL, YES);
    if (voice.confirmBtn)
        ONE(void, voice.confirmBtn, "setNeedsDisplay:", BOOL, YES);
}

static void voiceAppearanceChanged(id view, SEL cmd) {
    struct objc_super parent = {view, CLS("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&parent, cmd);
    voiceRefreshColors();
}

static void voiceWaveDraw(id view, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    if (!voice.hasColorCache || !voice.barColor)
        return;
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
    if (!ctx)
        return;
    CGRect bounds = rect(view, "bounds");
    CGFloat midY = bounds.size.height * 0.5;
    CGFloat midX = bounds.size.width * 0.5;

    double waveAlpha = 1.0 - voice.dotsBlend;
    if (waveAlpha > 0.01) {
        bool needState = waveAlpha < 0.999;
        if (needState) {
            CGContextSaveGState(ctx);
            CGContextSetAlpha(ctx, waveAlpha);
        }
        CGContextSetStrokeColorWithColor(ctx, voice.barColor);
        CGContextSetLineWidth(ctx, VOICE_BAR_W);
        CGContextSetLineCap(ctx, kCGLineCapRound);
        CGContextBeginPath(ctx);
        CGFloat startX = midX - VOICE_WAVEFORM_W * 0.5 + VOICE_BAR_W * 0.5;
        for (int i = 0; i < VoiceBarCount; i++) {
            CGFloat h = voiceBarHeight(&voice.waveform, i);
            CGFloat halfSeg = (h - VOICE_BAR_W) * 0.5;
            if (halfSeg < 0.0)
                halfSeg = 0.0;
            CGFloat x = startX + i * VOICE_BAR_PITCH;
            CGContextMoveToPoint(ctx, x, midY - halfSeg);
            CGContextAddLineToPoint(ctx, x, midY + halfSeg);
        }
        CGContextStrokePath(ctx);
        if (needState)
            CGContextRestoreGState(ctx);
    }

    if (voice.dotsBlend > 0.01) {
        CGContextSaveGState(ctx);
        CGContextSetFillColorWithColor(ctx, voice.barColor);
        static const CGFloat spacing = 10.0;
        for (int i = 0; i < 3; i++) {
            double phase = voice.dotsPhase - i * 0.7;
            double wave = 0.5 + 0.5 * sin(phase);
            double a = voice.dotsBlend * (0.40 + 0.60 * wave);
            CGFloat d = 3.8 + 0.8 * (CGFloat)wave;
            CGFloat cx = midX + (i - 1) * spacing;
            CGFloat cy = midY;
            CGContextSetAlpha(ctx, a);
            CGContextFillEllipseInRect(ctx, CGRectMake(cx - d * 0.5, cy - d * 0.5, d, d));
        }
        CGContextRestoreGState(ctx);
    }
}

static void voiceButtonDraw(id view, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    if (!voice.hasColorCache)
        return;
    CGContextRef ctx = MSG(CGContextRef, GET(CLS("NSGraphicsContext"), "currentContext"), "CGContext");
    if (!ctx)
        return;
    bool isCancel = view == voice.cancelBtn;
    bool hover = isCancel ? voice.cancelHover : voice.confirmHover;
    bool pressed = isCancel ? voice.cancelPressed : voice.confirmPressed;
    CGColorRef fill = pressed ? voice.btnFillPress : (hover ? voice.btnFillHover : voice.btnFillRest);
    CGRect bounds = rect(view, "bounds");

    if (fill) {
        CGContextSetFillColorWithColor(ctx, fill);
        CGContextFillEllipseInRect(ctx, bounds);
    }
    if (!voice.glyphColor)
        return;
    CGFloat cx = CGRectGetMidX(bounds);
    CGFloat cy = CGRectGetMidY(bounds);
    CGContextSetStrokeColorWithColor(ctx, voice.glyphColor);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    if (isCancel) {
        CGFloat r = 3.5;
        CGContextSetLineWidth(ctx, 1.5);
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx, cx - r, cy - r);
        CGContextAddLineToPoint(ctx, cx + r, cy + r);
        CGContextMoveToPoint(ctx, cx - r, cy + r);
        CGContextAddLineToPoint(ctx, cx + r, cy - r);
        CGContextStrokePath(ctx);
    } else {
        CGContextSetLineWidth(ctx, 1.55);
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx, cx - 4.0, cy - 0.1);
        CGContextAddLineToPoint(ctx, cx - 1.2, cy - 3.0);
        CGContextAddLineToPoint(ctx, cx + 4.2, cy + 3.0);
        CGContextStrokePath(ctx);
    }
}

static void voiceDispatchAction(VoiceAction action);
static void voiceCancelNow(void);
static void voiceFinishNow(void);

static void voiceButtonMouseEntered(id view, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    if (view == voice.cancelBtn)
        voice.cancelHover = true;
    else
        voice.confirmHover = true;
    ONE(void, view, "setNeedsDisplay:", BOOL, YES);
}

static void voiceButtonMouseExited(id view, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    if (view == voice.cancelBtn) {
        voice.cancelHover = false;
        voice.cancelPressed = false;
    } else {
        voice.confirmHover = false;
        voice.confirmPressed = false;
    }
    ONE(void, view, "setNeedsDisplay:", BOOL, YES);
}

static void voiceButtonMouseDown(id view, SEL cmd, id ev) {
    (void)cmd;
    (void)ev;
    if (view == voice.cancelBtn)
        voice.cancelPressed = true;
    else
        voice.confirmPressed = true;
    ONE(void, view, "setNeedsDisplay:", BOOL, YES);
}

static void voiceButtonMouseUp(id view, SEL cmd, id ev) {
    (void)cmd;
    bool isCancel = view == voice.cancelBtn;
    bool wasPressed = isCancel ? voice.cancelPressed : voice.confirmPressed;
    if (isCancel)
        voice.cancelPressed = false;
    else
        voice.confirmPressed = false;
    ONE(void, view, "setNeedsDisplay:", BOOL, YES);
    if (!wasPressed)
        return;
    CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(view, sel_registerName("convertPoint:fromView:"),
                                                                   MSG(CGPoint, ev, "locationInWindow"), (id)NULL);
    if (!CGRectContainsPoint(rect(view, "bounds"), pt))
        return;
    if (isCancel)
        voiceCancelNow();
    else
        voiceFinishNow();
}

static void voiceButtonUpdateTracking(id view, SEL cmd) {
    struct objc_super parent = {view, CLS("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&parent, cmd);
    id areas = GET(view, "trackingAreas");
    unsigned long n = MSG(unsigned long, areas, "count");
    for (unsigned long i = 0; i < n; i++)
        ONE(void, view, "removeTrackingArea:", id, ONE(id, areas, "objectAtIndex:", unsigned long, i));
    unsigned long opts = 0x01 | 0x80 | 0x200; // mouseEnteredAndExited | activeAlways | inVisibleRect
    id area = ((id (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        GET(CLS("NSTrackingArea"), "alloc"), sel_registerName("initWithRect:options:owner:userInfo:"),
        rect(view, "bounds"), opts, view, (id)NULL);
    ONE(void, view, "addTrackingArea:", id, area);
    MSG(void, area, "release");
}

static BOOL voiceButtonIsAccessibilityElement(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return YES;
}

static void voiceApplyGeometry(double width, double height) {
    voice.currentW = width;
    voice.currentH = height;
    double x = round(voice.screenCenterX - width * 0.5);
    double y = round(voice.screenBottomY);
    CGRect frame = CGRectMake(x, y, width, height);
    ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(voice.panel, sel_registerName("setFrame:display:"), frame, YES);
    ONE(void, voice.fxView, "setFrame:", CGRect, CGRectMake(0, 0, width, height));
    ONE(void, GET(voice.fxView, "layer"), "setCornerRadius:", double, height * 0.5);
    double waveX = (width - VOICE_WAVEFORM_W) * 0.5;
    ONE(void, voice.waveView, "setFrame:", CGRect, CGRectMake(waveX, 0, VOICE_WAVEFORM_W, height));
    double btnY = (height - VOICE_BTN_SIZE) * 0.5;
    ONE(void, voice.cancelBtn, "setFrame:", CGRect, CGRectMake(VOICE_BTN_INSET, btnY, VOICE_BTN_SIZE, VOICE_BTN_SIZE));
    ONE(void, voice.confirmBtn, "setFrame:", CGRect,
        CGRectMake(width - VOICE_BTN_INSET - VOICE_BTN_SIZE, btnY, VOICE_BTN_SIZE, VOICE_BTN_SIZE));
}

static void voiceApplyAlpha(double alpha, double btnAlpha) {
    voice.currentAlpha = alpha;
    voice.btnAlpha = btnAlpha;
    if (alpha != voice.appliedAlpha) {
        voice.appliedAlpha = alpha;
        ONE(void, voice.panel, "setAlphaValue:", double, alpha);
    }
    bool showBtns = btnAlpha > 0.01;
    if (showBtns != voice.appliedBtnsShown) {
        voice.appliedBtnsShown = showBtns;
        ONE(void, voice.cancelBtn, "setHidden:", BOOL, !showBtns);
        ONE(void, voice.confirmBtn, "setHidden:", BOOL, !showBtns);
    }
    if (showBtns && btnAlpha != voice.appliedBtnAlpha) {
        voice.appliedBtnAlpha = btnAlpha;
        ONE(void, voice.cancelBtn, "setAlphaValue:", double, btnAlpha);
        ONE(void, voice.confirmBtn, "setAlphaValue:", double, btnAlpha);
    } else if (!showBtns) {
        voice.appliedBtnAlpha = 0.0;
    }
}

static id voiceActiveScreen(void) {
    CGPoint mouse = MSG(CGPoint, CLS("NSEvent"), "mouseLocation");
    id screens = GET(CLS("NSScreen"), "screens");
    unsigned long n = MSG(unsigned long, screens, "count");
    for (unsigned long i = 0; i < n; i++) {
        id s = ONE(id, screens, "objectAtIndex:", unsigned long, i);
        if (CGRectContainsPoint(rect(s, "frame"), mouse))
            return s;
    }
    id main = GET(CLS("NSScreen"), "mainScreen");
    return main ? main : (n ? ONE(id, screens, "objectAtIndex:", unsigned long, 0) : NULL);
}

static void voicePositionOnActiveDisplay(void) {
    id screen = voiceActiveScreen();
    if (!screen)
        return;
    CGRect vf = rect(screen, "visibleFrame");
    voice.screenCenterX = CGRectGetMidX(vf);
    voice.screenBottomY = vf.origin.y + VOICE_BOTTOM_MARGIN;
}

static void voiceEnsurePanel(void) {
    if (voice.panel)
        return;
    CGRect frame = CGRectMake(0, 0, VOICE_COMPACT_W, VOICE_CAPSULE_H);
    Class panelCls = CLS("OrbitVoicePanel");
    if (!panelCls) {
        panelCls = objc_allocateClassPair(CLS("NSPanel"), "OrbitVoicePanel", 0);
        class_addMethod(panelCls, sel_registerName("canBecomeKeyWindow"), (IMP)voicePanelCannotBecomeKey, "c@:");
        class_addMethod(panelCls, sel_registerName("canBecomeMainWindow"), (IMP)voicePanelCannotBecomeKey, "c@:");
        objc_registerClassPair(panelCls);
    }
    id panel = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET((id)panelCls, "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"), frame, 1UL << 7,
        2, NO);
    ONE(void, panel, "setAnimationBehavior:", long, 2);
    ONE(void, panel, "setHidesOnDeactivate:", BOOL, NO);
    ONE(void, panel, "setHasShadow:", BOOL, YES);
    ONE(void, panel, "setOpaque:", BOOL, NO);
    ONE(void, panel, "setBackgroundColor:", id, GET(CLS("NSColor"), "clearColor"));
    ONE(void, panel, "setLevel:", long, CGWindowLevelForKey(kCGPopUpMenuWindowLevelKey));
    ONE(void, panel, "setCollectionBehavior:", unsigned long, 1 | (1 << 8));
    ONE(void, panel, "setAcceptsMouseMovedEvents:", BOOL, YES);
    ONE(void, panel, "setIgnoresMouseEvents:", BOOL, NO);
    ONE(void, panel, "setAlphaValue:", double, 0.0);

    id fx = ONE(id, GET(CLS("NSView"), "alloc"), "initWithFrame:", CGRect, frame);
    ONE(void, fx, "setWantsLayer:", BOOL, YES);
    ONE(void, GET(fx, "layer"), "setCornerRadius:", double, VOICE_COMPACT_H * 0.5);
    ONE(void, GET(fx, "layer"), "setMasksToBounds:", BOOL, YES);
    ONE(void, GET(fx, "layer"), "setBorderWidth:", double, 1.5);
    ONE(void, panel, "setContentView:", id, fx);

    Class waveCls = CLS("OrbitVoiceWaveView");
    if (!waveCls) {
        waveCls = objc_allocateClassPair(CLS("NSView"), "OrbitVoiceWaveView", 0);
        class_addMethod(waveCls, sel_registerName("drawRect:"), (IMP)voiceWaveDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(waveCls, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)voiceAppearanceChanged,
                        "v@:");
        objc_registerClassPair(waveCls);
    }
    id waveView = ONE(id, GET(waveCls, "alloc"), "initWithFrame:", CGRect,
                      CGRectMake((VOICE_COMPACT_W - VOICE_WAVEFORM_W) * 0.5, 0, VOICE_WAVEFORM_W, VOICE_CAPSULE_H));
    ONE(void, waveView, "setWantsLayer:", BOOL, YES);
    ONE(void, fx, "addSubview:", id, waveView);

    Class btnCls = CLS("OrbitVoiceButton");
    if (!btnCls) {
        btnCls = objc_allocateClassPair(CLS("NSView"), "OrbitVoiceButton", 0);
        class_addMethod(btnCls, sel_registerName("drawRect:"), (IMP)voiceButtonDraw,
                        "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(btnCls, sel_registerName("mouseEntered:"), (IMP)voiceButtonMouseEntered, "v@:@");
        class_addMethod(btnCls, sel_registerName("mouseExited:"), (IMP)voiceButtonMouseExited, "v@:@");
        class_addMethod(btnCls, sel_registerName("mouseDown:"), (IMP)voiceButtonMouseDown, "v@:@");
        class_addMethod(btnCls, sel_registerName("mouseUp:"), (IMP)voiceButtonMouseUp, "v@:@");
        class_addMethod(btnCls, sel_registerName("updateTrackingAreas"), (IMP)voiceButtonUpdateTracking, "v@:");
        class_addMethod(btnCls, sel_registerName("acceptsFirstMouse:"), (IMP)voiceAcceptsFirstMouse, "c@:@");
        class_addMethod(btnCls, sel_registerName("isAccessibilityElement"), (IMP)voiceButtonIsAccessibilityElement,
                        "c@:");
        objc_registerClassPair(btnCls);
    }

    double btnY = (VOICE_CAPSULE_H - VOICE_BTN_SIZE) * 0.5;
    id cancelBtn = ONE(id, GET(btnCls, "alloc"), "initWithFrame:", CGRect,
                       CGRectMake(VOICE_BTN_INSET, btnY, VOICE_BTN_SIZE, VOICE_BTN_SIZE));
    ONE(void, cancelBtn, "setWantsLayer:", BOOL, YES);
    ONE(void, cancelBtn, "setHidden:", BOOL, YES);
    ONE(void, cancelBtn, "setAlphaValue:", double, 0.0);
    ONE(void, cancelBtn, "setToolTip:", id, STR("Cancel (Esc)"));
    ONE(void, cancelBtn, "setAccessibilityLabel:", id, STR("Cancel recording"));
    ONE(void, cancelBtn, "setAccessibilityRole:", id, STR("AXButton"));
    ONE(void, fx, "addSubview:", id, cancelBtn);

    id confirmBtn =
        ONE(id, GET(btnCls, "alloc"), "initWithFrame:", CGRect,
            CGRectMake(VOICE_EXPANDED_W - VOICE_BTN_INSET - VOICE_BTN_SIZE, btnY, VOICE_BTN_SIZE, VOICE_BTN_SIZE));
    ONE(void, confirmBtn, "setWantsLayer:", BOOL, YES);
    ONE(void, confirmBtn, "setHidden:", BOOL, YES);
    ONE(void, confirmBtn, "setAlphaValue:", double, 0.0);
    ONE(void, confirmBtn, "setToolTip:", id, STR("Finish and insert (Return or Fn)"));
    ONE(void, confirmBtn, "setAccessibilityLabel:", id, STR("Finish and insert text"));
    ONE(void, confirmBtn, "setAccessibilityRole:", id, STR("AXButton"));
    ONE(void, fx, "addSubview:", id, confirmBtn);

    MSG(void, cancelBtn, "release");
    MSG(void, confirmBtn, "release");
    MSG(void, waveView, "release");
    MSG(void, fx, "release");

    voice.panel = panel;
    voice.fxView = fx;
    voice.waveView = waveView;
    voice.cancelBtn = cancelBtn;
    voice.confirmBtn = confirmBtn;
    voice.currentW = VOICE_COMPACT_W;
    voice.currentH = VOICE_COMPACT_H;
    voiceRefreshColors();
}

static void voiceStopTimer(void) {
    if (voice.timer) {
        dispatch_source_cancel(voice.timer);
        dispatch_release(voice.timer);
        voice.timer = NULL;
    }
    voice.animRunning = false;
}

static void voiceStopTranscribeTimeout(void) {
    if (voice.transcribeTimeout) {
        dispatch_source_cancel(voice.transcribeTimeout);
        dispatch_release(voice.transcribeTimeout);
        voice.transcribeTimeout = NULL;
    }
}

static void voiceTimerTick(void) {
    double now = voiceNow();
    double dt = voice.lastTickTime > 0.0 ? (now - voice.lastTickTime) : (1.0 / 60.0);
    voice.lastTickTime = now;
    if (dt < 0.0)
        dt = 0.0;
    if (dt > 0.05)
        dt = 0.05;

    VoiceAction tickAct = voiceMachineEvent(&voice.machine, VoiceEvTick, now);
    if (tickAct != VoiceActNone)
        voiceDispatchAction(tickAct);

    bool motion = voice.motionEnabled;

    // Opacity fade (120 ms)
    if (voice.currentAlpha != voice.targetAlpha) {
        if (!motion) {
            voice.currentAlpha = voice.targetAlpha;
        } else {
            double t = (now - voice.fadeStart) / VOICE_FADE_SEC;
            double e = voice.targetAlpha > voice.startAlpha ? voiceEaseOutCubic(t) : voiceEaseInCubic(t);
            voice.currentAlpha = voice.startAlpha + (voice.targetAlpha - voice.startAlpha) * e;
            if (t >= 1.0)
                voice.currentAlpha = voice.targetAlpha;
        }
    }

    // Width & height transition from center (180 ms), fading controls out before contracting.
    if (voice.currentW != voice.targetW || voice.currentH != voice.targetH || voice.btnAlpha != voice.btnTargetAlpha) {
        if (!motion) {
            voiceApplyGeometry(voice.targetW, voice.targetH);
            voice.btnAlpha = voice.btnTargetAlpha;
        } else {
            double t = (now - voice.expandStart) / VOICE_EXPAND_SEC;
            if (t > 1.0)
                t = 1.0;
            bool shrinking = voice.targetW < voice.startW && voice.btnStartAlpha > 0.0;
            if (shrinking) {
                // Phase 1: fade buttons completely out before shrinking capsule width.
                double bt = t / 0.32;
                if (bt > 1.0)
                    bt = 1.0;
                voice.btnAlpha = voice.btnStartAlpha * (1.0 - bt);
                double st = fmax(0.0, (t - 0.32) / 0.68);
                double e = voiceEaseOutCubic(st);
                double w = voice.startW + (voice.targetW - voice.startW) * e;
                double h = voice.startH + (voice.targetH - voice.startH) * e;
                if (t >= 1.0) {
                    w = voice.targetW;
                    h = voice.targetH;
                    voice.btnAlpha = voice.btnTargetAlpha;
                }
                voiceApplyGeometry(w, h);
            } else {
                double e = voiceEaseOutCubic(t);
                double w = voice.startW + (voice.targetW - voice.startW) * e;
                double h = voice.startH + (voice.targetH - voice.startH) * e;
                if (t >= 1.0) {
                    w = voice.targetW;
                    h = voice.targetH;
                }
                voiceApplyGeometry(w, h);
                double bt = voice.btnTargetAlpha > voice.btnStartAlpha ? fmax(0.0, (t - 0.28) / 0.72) : t * 1.4;
                if (bt > 1.0)
                    bt = 1.0;
                voice.btnAlpha = voice.btnStartAlpha + (voice.btnTargetAlpha - voice.btnStartAlpha) * bt;
            }
        }
    }
    voiceApplyAlpha(voice.currentAlpha, voice.btnAlpha);

    // Waveform / transcribing dots
    double targetDots = voice.machine.state == VoiceTranscribing ? 1.0 : 0.0;
    if (voice.dotsBlend != targetDots) {
        if (!motion) {
            voice.dotsBlend = targetDots;
        } else {
            double step = dt / 0.120;
            if (targetDots > voice.dotsBlend)
                voice.dotsBlend = fmin(1.0, voice.dotsBlend + step);
            else
                voice.dotsBlend = fmax(0.0, voice.dotsBlend - step);
        }
    }

    bool waveDirty = voice.dotsBlend != voice.lastDrawnDotsBlend;
    if (voice.recording) {
        float rms = atomic_exchange_explicit(&voice.sharedRms, 0.0f, memory_order_relaxed);
        voiceWaveformPushRms(&voice.waveform, rms);
        voiceWaveformStep(&voice.waveform, dt);
        for (int i = 0; i < VoiceBarCount; i++) {
            if (fabsf(voice.waveform.display[i] - voice.lastDrawnDisplay[i]) > 0.0005f) {
                waveDirty = true;
                voice.lastDrawnDisplay[i] = voice.waveform.display[i];
            }
        }
    } else if (voice.dotsBlend > 0.01) {
        voice.dotsPhase += dt * 5.2;
        waveDirty = true;
    }

    if (waveDirty && voice.waveView) {
        voice.lastDrawnDotsBlend = voice.dotsBlend;
        ONE(void, voice.waveView, "setNeedsDisplay:", BOOL, YES);
    }

    if (voice.dismissing && voice.currentAlpha <= 0.001) {
        voice.dismissing = false;
        voice.visible = false;
        if (voice.panel)
            ONE(void, voice.panel, "orderOut:", id, NULL);
        voiceWaveformReset(&voice.waveform);
        voice.dotsBlend = 0.0;
        voice.dotsPhase = 0.0;
        voice.cancelHover = voice.cancelPressed = false;
        voice.confirmHover = voice.confirmPressed = false;
        voiceStopTimer();
    }
}

static void voiceStartTimer(void) {
    if (voice.timer)
        return;
    voice.lastTickTime = voiceNow();
    voice.timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
    dispatch_source_set_timer(voice.timer, dispatch_time(DISPATCH_TIME_NOW, 0), 16ULL * NSEC_PER_MSEC,
                              2ULL * NSEC_PER_MSEC);
    dispatch_source_set_event_handler(voice.timer, ^{
      voiceTimerTick();
    });
    dispatch_resume(voice.timer);
    voice.animRunning = true;
}

static void voiceAnimateFade(double targetAlpha) {
    double now = voiceNow();
    voice.motionEnabled = uiMotionEnabled();
    voice.startAlpha = voice.currentAlpha;
    voice.targetAlpha = targetAlpha;
    voice.fadeStart = now;
    if (!voice.motionEnabled)
        voiceApplyAlpha(targetAlpha, voice.btnAlpha);
}

static void voiceAnimateSize(double targetW, double targetH, double targetBtnAlpha) {
    double now = voiceNow();
    voice.motionEnabled = uiMotionEnabled();
    voice.startW = voice.currentW;
    voice.targetW = targetW;
    voice.startH = voice.currentH;
    voice.targetH = targetH;
    voice.btnStartAlpha = voice.btnAlpha;
    voice.btnTargetAlpha = targetBtnAlpha;
    voice.expandStart = now;
    if (!voice.motionEnabled) {
        voiceApplyGeometry(targetW, targetH);
        voiceApplyAlpha(voice.currentAlpha, targetBtnAlpha);
    }
}

static void voiceShowCapsule(bool expanded) {
    voiceEnsurePanel();
    voicePositionOnActiveDisplay();
    voice.motionEnabled = uiMotionEnabled();
    voice.dismissing = false;
    voice.visible = true;
    voice.dotsBlend = 0.0;
    voice.lastDrawnDotsBlend = -1.0;
    voice.dotsPhase = 0.0;
    voice.cancelHover = voice.cancelPressed = false;
    voice.confirmHover = voice.confirmPressed = false;
    voiceWaveformReset(&voice.waveform);
    memset(voice.lastDrawnDisplay, 0, sizeof voice.lastDrawnDisplay);
    atomic_store_explicit(&voice.sharedRms, 0.0f, memory_order_relaxed);
    voice.appliedAlpha = -1.0;
    voice.appliedBtnAlpha = -1.0;
    voice.appliedBtnsShown = expanded;
    double w = expanded ? VOICE_EXPANDED_W : VOICE_COMPACT_W;
    double h = expanded ? VOICE_EXPANDED_H : VOICE_COMPACT_H;
    double ba = expanded ? 1.0 : 0.0;
    voice.startW = voice.targetW = w;
    voice.startH = voice.targetH = h;
    voice.btnStartAlpha = voice.btnTargetAlpha = ba;
    voiceApplyGeometry(w, h);
    ONE(void, voice.cancelBtn, "setHidden:", BOOL, !expanded);
    ONE(void, voice.confirmBtn, "setHidden:", BOOL, !expanded);
    voiceApplyAlpha(0.0, ba);
    voiceRefreshColors();
    MSG(void, voice.panel, "orderFrontRegardless");
    voiceAnimateFade(1.0);
    voiceStartTimer();
}

static void voiceDismissCapsule(void) {
    if (!voice.visible || voice.dismissing)
        return;
    voice.dismissing = true;
    voiceAnimateFade(0.0);
    voiceStartTimer();
}

static id voiceTrimString(id text) {
    if (!text)
        return NULL;
    id ws = GET(CLS("NSCharacterSet"), "whitespaceAndNewlineCharacterSet");
    return ONE(id, text, "stringByTrimmingCharactersInSet:", id, ws);
}

static void voiceAppendSegment(id target, id seg) {
    id trimmed = voiceTrimString(seg);
    if (!trimmed || MSG(unsigned long, trimmed, "length") == 0)
        return;
    unsigned long existingLen = MSG(unsigned long, target, "length");
    if (existingLen == 0) {
        ONE(void, target, "appendString:", id, trimmed);
        return;
    }
    if (ONE(BOOL, target, "hasSuffix:", id, trimmed))
        return;
    unsigned short lastCh = ONE(unsigned short, target, "characterAtIndex:", unsigned long, existingLen - 1);
    if (lastCh != ' ' && lastCh != '\n' && lastCh != '\t')
        ONE(void, target, "appendString:", id, STR(" "));
    ONE(void, target, "appendString:", id, trimmed);
}

static void voiceCommitCurrentSegment(void) {
    if (!voice.currentSegment)
        return;
    if (!voice.committedText)
        voice.committedText = GET(CLS("NSMutableString"), "new");
    voiceAppendSegment(voice.committedText, voice.currentSegment);
    MSG(void, voice.currentSegment, "release");
    voice.currentSegment = NULL;
}

static id voiceBuildFinalTextRetained(void) {
    id out = GET(CLS("NSMutableString"), "new");
    if (voice.committedText)
        voiceAppendSegment(out, voice.committedText);
    if (voice.currentSegment)
        voiceAppendSegment(out, voice.currentSegment);
    return out;
}

static void voiceClearTranscripts(void) {
    if (voice.committedText) {
        MSG(void, voice.committedText, "release");
        voice.committedText = NULL;
    }
    if (voice.currentSegment) {
        MSG(void, voice.currentSegment, "release");
        voice.currentSegment = NULL;
    }
    voice.emptyRollovers = 0;
}

static void voiceSetTapRequest(id nextReq) {
    id retained = nextReq ? MSG(id, nextReq, "retain") : NULL;
    os_unfair_lock_lock(&voice.reqLock);
    id old = voice.tapRequest;
    voice.tapRequest = retained;
    os_unfair_lock_unlock(&voice.reqLock);
    if (old)
        MSG(void, old, "release");
}

static void voicePostReturn(CGEventSourceRef src) {
    CGEventRef down = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_Return, true);
    CGEventRef up = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_Return, false);
    if (down && up) {
        CGEventSetFlags(down, 0);
        CGEventSetFlags(up, 0);
        CGEventPost(kCGHIDEventTap, down);
        CGEventPost(kCGHIDEventTap, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
}

static void voicePostUnicodeEvents(id nsString, bool pace) {
    unsigned long len = MSG(unsigned long, nsString, "length");
    if (len == 0)
        return;
    CGEventSourceRef src = CGEventSourceCreate(kCGEventSourceStatePrivate);
    if (!src)
        return;
    unsigned short chunk[20];
    unsigned long pos = 0;
    bool first = true;
    while (pos < len) {
        if (pace && !first)
            usleep(2500); // Small pacing prevents Chromium/Electron apps from dropping chunks.
        first = false;
        unsigned short ch = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos);
        if (ch == '\r' || ch == '\n') {
            voicePostReturn(src);
            if (ch == '\r' && pos + 1 < len &&
                ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos + 1) == '\n')
                pos++;
            pos++;
            continue;
        }
        unsigned long n = 0;
        while (pos < len && n < 20) {
            unsigned short u = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos);
            if (u == '\n' || u == '\r')
                break;
            // Never split a UTF-16 surrogate pair across events.
            if (u >= 0xD800 && u <= 0xDBFF) {
                if (n + 2 > 20 || pos + 1 >= len)
                    break;
                chunk[n++] = u;
                chunk[n++] = ONE(unsigned short, nsString, "characterAtIndex:", unsigned long, pos + 1);
                pos += 2;
                continue;
            }
            chunk[n++] = u;
            pos++;
        }
        if (n == 0) {
            pos++;
            continue;
        }
        CGEventRef down = CGEventCreateKeyboardEvent(src, 0, true);
        CGEventRef up = CGEventCreateKeyboardEvent(src, 0, false);
        if (down && up) {
            CGEventSetFlags(down, 0);
            CGEventSetFlags(up, 0);
            CGEventKeyboardSetUnicodeString(down, (UniCharCount)n, chunk);
            CGEventKeyboardSetUnicodeString(up, (UniCharCount)n, chunk);
            CGEventPost(kCGHIDEventTap, down);
            CGEventPost(kCGHIDEventTap, up);
        }
        if (down)
            CFRelease(down);
        if (up)
            CFRelease(up);
    }
    CFRelease(src);
}

// Insert UTF-8 text at the focused app's cursor without touching the clipboard or focus.
static bool voiceInsertText(id nsString) {
    if (!nsString)
        return false;
    unsigned long len = MSG(unsigned long, nsString, "length");
    if (len == 0)
        return false;
    if (len <= 20) {
        voicePostUnicodeEvents(nsString, false);
        return true;
    }
    if (!voice.insertQueue)
        voice.insertQueue = dispatch_queue_create("local.orbit.voice.insert", DISPATCH_QUEUE_SERIAL);
    id copy = MSG(id, nsString, "copy");
    dispatch_async(voice.insertQueue, ^{
      voicePostUnicodeEvents(copy, true);
      MSG(void, copy, "release");
    });
    return true;
}

static void voiceStopAudioOnly(void) {
    voice.recording = false;
    voiceSetTapRequest(NULL);
    if (voice.audioQueue) {
        dispatch_async(voice.audioQueue, ^{
          if (voice.audioEngine) {
              id input = GET(voice.audioEngine, "inputNode");
              if (input)
                  ONE(void, input, "removeTapOnBus:", unsigned long, 0);
              MSG(void, voice.audioEngine, "stop");
          }
          voice.engineRunning = false;
        });
    } else if (voice.audioEngine) {
        id input = GET(voice.audioEngine, "inputNode");
        if (input)
            ONE(void, input, "removeTapOnBus:", unsigned long, 0);
        MSG(void, voice.audioEngine, "stop");
        voice.engineRunning = false;
    }
}

static void voiceReleaseTaskOnly(bool cancelTask) {
    voiceSetTapRequest(NULL);
    if (voice.request) {
        MSG(void, voice.request, "endAudio");
        MSG(void, voice.request, "release");
        voice.request = NULL;
    }
    if (voice.task) {
        if (cancelTask)
            MSG(void, voice.task, "cancel");
        MSG(void, voice.task, "release");
        voice.task = NULL;
    }
}

static void voiceReleaseRecognition(bool cancelTask) {
    voiceStopTranscribeTimeout();
    voiceReleaseTaskOnly(cancelTask);
    voiceClearTranscripts();
}

static void voiceStartKeyTap(void);
static void voiceStopKeyTap(void);

static void voiceCompleteTranscription(uint64_t gen) {
    if (gen != voice.sessionGen)
        return;
    voiceStopKeyTap();
    voiceStopTranscribeTimeout();
    id finalText = voiceBuildFinalTextRetained();
    voiceReleaseRecognition(false);
    voiceMachineEvent(&voice.machine, VoiceEvTranscribeDone, voiceNow());
    voiceDismissCapsule();
    if (finalText && MSG(unsigned long, finalText, "length") > 0 && !taskVoiceInsert(finalText))
        voiceInsertText(finalText);
    if (finalText)
        MSG(void, finalText, "release");
}

static void voiceStartRecognitionTaskOnAudioQueue(uint64_t gen, uint64_t tgen);

static void voiceRolloverTask(uint64_t gen) {
    if (gen != voice.sessionGen || !voiceMachineIsActive(&voice.machine) || voice.machine.state == VoiceTranscribing ||
        quitting || sessionLocked)
        return;
    if (!voice.currentSegment && ++voice.emptyRollovers > VoiceMaxEmptyRollovers)
        return;
    if (voice.currentSegment)
        voice.emptyRollovers = 0;
    voiceCommitCurrentSegment();
    uint64_t nextTask = ++voice.taskGen;
    atomic_store_explicit(&voice.atomicTaskGen, nextTask, memory_order_relaxed);
    voiceReleaseTaskOnly(true);
    if (!voice.audioQueue)
        return;
    dispatch_async(voice.audioQueue, ^{
      voiceStartRecognitionTaskOnAudioQueue(gen, nextTask);
    });
}

// Runs strictly on voice.audioQueue.
static void voiceStartRecognitionTaskOnAudioQueue(uint64_t gen, uint64_t tgen) {
    if (gen != atomic_load_explicit(&voice.atomicGen, memory_order_relaxed) ||
        tgen != atomic_load_explicit(&voice.atomicTaskGen, memory_order_relaxed))
        return;
    if (!voice.recognizer || !MSG(BOOL, voice.recognizer, "isAvailable"))
        return;

    id req = GET(CLS("SFSpeechAudioBufferRecognitionRequest"), "new");
    ONE(void, req, "setRequiresOnDeviceRecognition:", BOOL, MSG(BOOL, voice.recognizer, "supportsOnDeviceRecognition"));
    ONE(void, req, "setShouldReportPartialResults:", BOOL, YES);
    ONE(void, req, "setTaskHint:", long, VoiceTaskHintDictation);
    if (ONE(BOOL, req, "respondsToSelector:", SEL, sel_registerName("setAddsPunctuation:")))
        ONE(void, req, "setAddsPunctuation:", BOOL, YES);

    id task = ((id (*)(id, SEL, id, void (^)(id, id)))objc_msgSend)(
        voice.recognizer, sel_registerName("recognitionTaskWithRequest:resultHandler:"), req, ^(id result, id error) {
          id textCopy = NULL;
          bool isFinal = false;
          if (result) {
              id best = GET(result, "bestTranscription");
              id formatted = best ? GET(best, "formattedString") : NULL;
              if (formatted)
                  textCopy = MSG(id, formatted, "copy");
              isFinal = MSG(BOOL, result, "isFinal");
          }
          bool hasErr = error != NULL;
          dispatch_async(dispatch_get_main_queue(), ^{
            if (gen != voice.sessionGen || tgen != voice.taskGen) {
                if (textCopy)
                    MSG(void, textCopy, "release");
                return;
            }
            if (textCopy) {
                id trimmed = voiceTrimString(textCopy);
                if (trimmed && MSG(unsigned long, trimmed, "length") > 0) {
                    if (voice.currentSegment)
                        MSG(void, voice.currentSegment, "release");
                    voice.currentSegment = textCopy;
                    voice.emptyRollovers = 0;
                } else {
                    MSG(void, textCopy, "release");
                }
            }
            if (voice.machine.state == VoiceTranscribing) {
                if (isFinal || hasErr)
                    voiceCompleteTranscription(gen);
            } else if (voiceMachineIsActive(&voice.machine) && (isFinal || hasErr)) {
                // Keep dictating seamlessly across pauses / recognizer segment endpoints.
                voiceRolloverTask(gen);
            }
          });
        });
    if (task)
        MSG(id, task, "retain");
    voiceSetTapRequest(req);

    dispatch_async(dispatch_get_main_queue(), ^{
      if (gen != voice.sessionGen || tgen != voice.taskGen) {
          MSG(void, req, "endAudio");
          MSG(void, req, "release");
          if (task) {
              MSG(void, task, "cancel");
              MSG(void, task, "release");
          }
          return;
      }
      voice.request = req;
      voice.task = task;
    });
}

static void voiceAnalyzerResult(uint64_t gen, const char *utf8, bool isFinal) {
    id copy = (isFinal && utf8 && utf8[0]) ? MSG(id, STR(utf8), "copy") : NULL;
    dispatch_async(dispatch_get_main_queue(), ^{
      if (gen != voice.sessionGen) {
          if (copy)
              MSG(void, copy, "release");
          return;
      }
      if (!isFinal) {
          voiceCancelNow();
          managerError("Speech model unavailable", "Choose a language in Voice Typing to set up its speech model.");
          return;
      }
      if (copy) {
          if (!voice.committedText)
              voice.committedText = GET(CLS("NSMutableString"), "new");
          voiceAppendSegment(voice.committedText, copy);
          MSG(void, copy, "release");
      }
      voiceCompleteTranscription(gen);
    });
}

static void voiceStartCapturePipeline(uint64_t gen) {
    if (gen != voice.sessionGen || !voiceMachineIsActive(&voice.machine) || voice.machine.state == VoiceTranscribing ||
        quitting || sessionLocked)
        return;
    if (!voice.audioQueue)
        voice.audioQueue = dispatch_queue_create("local.orbit.voice.audio", DISPATCH_QUEUE_SERIAL);
    voiceReleaseRecognition(true);
    VoiceLanguage language = voiceLanguage;
    bool useAnalyzer = language != VoiceHinglish && orbitVoiceAnalyzerAvailable() != 0;
    voice.usingAnalyzer = useAnalyzer;
    uint64_t tgen = ++voice.taskGen;
    atomic_store_explicit(&voice.atomicTaskGen, tgen, memory_order_relaxed);

    // Start AVAudioEngine off the main queue so cold-start never stalls double-tap Fn.
    dispatch_async(voice.audioQueue, ^{
      if (gen != atomic_load_explicit(&voice.atomicGen, memory_order_relaxed))
          return;
      if (!voice.audioEngine)
          voice.audioEngine = GET(CLS("AVAudioEngine"), "new");
      if (!useAnalyzer && !voice.recognizer)
          voice.recognizer = newVoiceRecognizer(language);
      if (!voice.audioEngine || (!useAnalyzer && (!voice.recognizer || !MSG(BOOL, voice.recognizer, "isAvailable")))) {
          dispatch_async(dispatch_get_main_queue(), ^{
            if (gen == voice.sessionGen) {
                voiceCancelNow();
                managerError("Voice Typing unavailable",
                             language == VoiceHinglish
                                 ? "Check your internet connection and Apple speech recognition availability."
                                 : "Check that the selected speech language is available on this Mac.");
            }
          });
          return;
      }

      id input = GET(voice.audioEngine, "inputNode");
      id format = input ? ONE(id, input, "outputFormatForBus:", unsigned long, 0) : NULL;
      if (!input || !format || MSG(double, format, "sampleRate") <= 0.0 ||
          MSG(unsigned int, format, "channelCount") == 0) {
          dispatch_async(dispatch_get_main_queue(), ^{
            if (gen == voice.sessionGen)
                voiceCancelNow();
          });
          return;
      }

      bool analyzerStarted = false;
      if (useAnalyzer)
          analyzerStarted =
              orbitVoiceAnalyzerStart(gen, (const void *)format, language == VoiceHindi, voiceAnalyzerResult);

      ONE(void, input, "removeTapOnBus:", unsigned long, 0);
      ((void (*)(id, SEL, unsigned long, unsigned int, id, void (^)(id, id)))objc_msgSend)(
          input, sel_registerName("installTapOnBus:bufferSize:format:block:"), 0, 1024, format, ^(id buffer, id when) {
            (void)when;
            if (!buffer)
                return;
            float *const *channels = MSG(float *const *, buffer, "floatChannelData");
            unsigned int frames = MSG(unsigned int, buffer, "frameLength");
            if (channels && channels[0] && frames > 0) {
                float rms = voiceRms(channels[0], frames);
                float prev = atomic_load_explicit(&voice.sharedRms, memory_order_relaxed);
                if (rms > prev)
                    atomic_store_explicit(&voice.sharedRms, rms, memory_order_relaxed);
            }
            if (analyzerStarted) {
                orbitVoiceAnalyzerAppend(gen, (const void *)buffer);
                return;
            }
            os_unfair_lock_lock(&voice.reqLock);
            id activeReq = voice.tapRequest ? MSG(id, voice.tapRequest, "retain") : NULL;
            os_unfair_lock_unlock(&voice.reqLock);
            if (activeReq) {
                ONE(void, activeReq, "appendAudioPCMBuffer:", id, buffer);
                MSG(void, activeReq, "release");
            }
          });

      if (!analyzerStarted) {
          if (useAnalyzer) {
              dispatch_async(dispatch_get_main_queue(), ^{
                if (gen == voice.sessionGen)
                    voice.usingAnalyzer = false;
              });
              if (!voice.recognizer)
                  voice.recognizer = newVoiceRecognizer(language);
          }
          voiceStartRecognitionTaskOnAudioQueue(gen, tgen);
      }

      MSG(void, voice.audioEngine, "prepare");
      id startErr = NULL;
      BOOL started = ONE(BOOL, voice.audioEngine, "startAndReturnError:", id *, &startErr);
      if (!started || gen != atomic_load_explicit(&voice.atomicGen, memory_order_relaxed)) {
          if (analyzerStarted)
              orbitVoiceAnalyzerCancel(gen);
          voiceSetTapRequest(NULL);
          ONE(void, input, "removeTapOnBus:", unsigned long, 0);
          MSG(void, voice.audioEngine, "stop");
          voice.engineRunning = false;
          dispatch_async(dispatch_get_main_queue(), ^{
            if (gen == voice.sessionGen)
                voiceCancelNow();
          });
          return;
      }
      voice.engineRunning = true;

      dispatch_async(dispatch_get_main_queue(), ^{
        if (gen != voice.sessionGen) {
            if (analyzerStarted)
                orbitVoiceAnalyzerCancel(gen);
            voiceStopAudioOnly();
            return;
        }
        voice.recording = true;
      });
    });
}

static void voiceRequestPermissionsAndStart(uint64_t gen) {
    int mic = atomic_load_explicit(&voice.micAuthorized, memory_order_relaxed);
    int speech = atomic_load_explicit(&voice.speechAuthorized, memory_order_relaxed);
    if (mic == 0) {
        long status = ONE(long, CLS("AVCaptureDevice"), "authorizationStatusForMediaType:", id, AVMediaTypeAudio);
        if (status == 3) {
            mic = 1;
            atomic_store_explicit(&voice.micAuthorized, 1, memory_order_relaxed);
        } else if (status == 0) {
            ((void (*)(id, SEL, id, void (^)(BOOL)))objc_msgSend)(
                (id)CLS("AVCaptureDevice"), sel_registerName("requestAccessForMediaType:completionHandler:"),
                AVMediaTypeAudio, ^(BOOL granted) {
                  atomic_store_explicit(&voice.micAuthorized, granted ? 1 : -1, memory_order_relaxed);
                  dispatch_async(dispatch_get_main_queue(), ^{
                    if (gen != voice.sessionGen)
                        return;
                    if (granted)
                        voiceRequestPermissionsAndStart(gen);
                    else
                        voiceCancelNow();
                  });
                });
            return;
        } else {
            mic = -1;
            atomic_store_explicit(&voice.micAuthorized, -1, memory_order_relaxed);
        }
    }
    if (mic < 0) {
        voiceCancelNow();
        return;
    }

    if (speech == 0) {
        long status = MSG(long, CLS("SFSpeechRecognizer"), "authorizationStatus");
        if (status == 3) {
            speech = 1;
            atomic_store_explicit(&voice.speechAuthorized, 1, memory_order_relaxed);
        } else if (status == 0) {
            ONE(void, CLS("SFSpeechRecognizer"), "requestAuthorization:", void (^)(long), ^(long s) {
              bool ok = (s == 3);
              atomic_store_explicit(&voice.speechAuthorized, ok ? 1 : -1, memory_order_relaxed);
              dispatch_async(dispatch_get_main_queue(), ^{
                if (gen != voice.sessionGen)
                    return;
                if (ok)
                    voiceStartCapturePipeline(gen);
                else
                    voiceCancelNow();
              });
            });
            return;
        } else {
            speech = -1;
            atomic_store_explicit(&voice.speechAuthorized, -1, memory_order_relaxed);
        }
    }
    if (speech < 0) {
        voiceCancelNow();
        return;
    }

    voiceStartCapturePipeline(gen);
}

static void voiceCancelNow(void) {
    voiceStopKeyTap();
    uint64_t prevGen = voice.sessionGen;
    uint64_t nextGen = ++voice.sessionGen;
    atomic_store_explicit(&voice.atomicGen, nextGen, memory_order_relaxed);
    if (voice.usingAnalyzer) {
        voice.usingAnalyzer = false;
        orbitVoiceAnalyzerCancel(prevGen);
    }
    voiceStopAudioOnly();
    voiceReleaseRecognition(true);
    voiceMachineReset(&voice.machine);
    voiceDismissCapsule();
}

static void voiceFinishNow(void) {
    VoiceAction act = voiceMachineEvent(&voice.machine, VoiceEvConfirm, voiceNow());
    if (act != VoiceActNone)
        voiceDispatchAction(act);
}

static void voiceBeginTranscribe(void) {
    uint64_t gen = voice.sessionGen;
    bool useAnalyzer = voice.usingAnalyzer;
    voice.recording = false;
    voiceAnimateSize(VOICE_PROCESS_W, VOICE_PROCESS_H, 0.0);
    voiceStartTimer();

    // Drain the tail audio buffer (~200 ms) before stopping mic and ending the request
    // so the final words of a sentence are not clipped on release.
    dispatch_after(
        dispatch_time(DISPATCH_TIME_NOW, (int64_t)VOICE_TAIL_DRAIN_MS * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
          if (gen != voice.sessionGen)
              return;
          voiceStopAudioOnly();
          if (useAnalyzer) {
              orbitVoiceAnalyzerFinish(gen);
          } else {
              if (voice.request)
                  MSG(void, voice.request, "endAudio");
              if (!voice.task) {
                  voiceCompleteTranscription(gen);
                  return;
              }
          }
          voiceStopTranscribeTimeout();
          voice.transcribeTimeout = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
          dispatch_source_set_timer(
              voice.transcribeTimeout,
              dispatch_time(DISPATCH_TIME_NOW, (int64_t)(VOICE_TRANSCRIBE_TIMEOUT_SEC * NSEC_PER_SEC)),
              DISPATCH_TIME_FOREVER, 50ULL * NSEC_PER_MSEC);
          dispatch_source_set_event_handler(voice.transcribeTimeout, ^{
            voiceCompleteTranscription(gen);
          });
          dispatch_resume(voice.transcribeTimeout);
        });
}

static void voiceDispatchAction(VoiceAction action) {
    switch (action) {
    case VoiceActStartCompact: {
        uint64_t gen = ++voice.sessionGen;
        atomic_store_explicit(&voice.atomicGen, gen, memory_order_relaxed);
        voiceStartKeyTap();
        voiceShowCapsule(false);
        voiceRequestPermissionsAndStart(gen);
        break;
    }
    case VoiceActExpandHandsFree:
        voiceStartKeyTap();
        voiceAnimateSize(VOICE_EXPANDED_W, VOICE_EXPANDED_H, 1.0);
        voiceStartTimer();
        break;
    case VoiceActTranscribe:
        voiceAnimateSize(VOICE_PROCESS_W, VOICE_PROCESS_H, 0.0);
        voiceStartTimer();
        voiceBeginTranscribe();
        break;
    case VoiceActCancel: {
        voiceStopKeyTap();
        uint64_t prevGen = voice.sessionGen;
        uint64_t nextGen = ++voice.sessionGen;
        atomic_store_explicit(&voice.atomicGen, nextGen, memory_order_relaxed);
        if (voice.usingAnalyzer) {
            voice.usingAnalyzer = false;
            orbitVoiceAnalyzerCancel(prevGen);
        }
        voiceStopAudioOnly();
        voiceReleaseRecognition(true);
        voiceDismissCapsule();
        break;
    }
    case VoiceActNone:
        break;
    }
}

static CGEventRef voiceEventCallback(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *refcon) {
    (void)proxy;
    (void)refcon;
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        if (voice.tap)
            CGEventTapEnable(voice.tap, true);
        if (voice.keyTap)
            CGEventTapEnable(voice.keyTap, true);
        return event;
    }
    if (quitting || sessionLocked || captureRunning())
        return event;

    int64_t keyCode = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode);
    if (type == kCGEventKeyDown && keyCode == VoiceKeyEsc) {
        if (!voiceMachineIsActive(&voice.machine))
            return event;
        dispatch_async(dispatch_get_main_queue(), ^{
          voiceCancelNow();
        });
        return NULL;
    }
    if (type == kCGEventKeyDown && (keyCode == VoiceKeyReturn || keyCode == VoiceKeyEnter)) {
        if (voice.machine.state != VoiceHandsFree)
            return event;
        dispatch_async(dispatch_get_main_queue(), ^{
          voiceFinishNow();
        });
        return NULL;
    }

    if (type == kCGEventFlagsChanged && keyCode == VoiceKeyFn) {
        CGEventFlags flags = CGEventGetFlags(event);
        bool fnDown = (flags & kCGEventFlagMaskSecondaryFn) != 0;
        CGEventFlags otherMods = flags & (kCGEventFlagMaskCommand | kCGEventFlagMaskControl |
                                          kCGEventFlagMaskAlternate | kCGEventFlagMaskShift);
        if (fnDown && otherMods && !voiceMachineIsActive(&voice.machine))
            return event;
        // Deduplicate repeated hardware flagsChanged events with the same Fn state.
        if (fnDown == voice.fnIsDown)
            return voice.consumedFnDown ? NULL : event;
        voice.fnIsDown = fnDown;
        bool consume = false;
        if (fnDown) {
            voice.consumedFnDown = true;
            consume = true;
        } else if (voice.consumedFnDown) {
            voice.consumedFnDown = false;
            consume = true;
        }
        // Sample monotonic timestamp immediately and advance state before any async UI/audio work.
        double evTime = voiceNow();
        VoiceEvent ev = fnDown ? VoiceEvFnDown : VoiceEvFnUp;
        VoiceAction act = voiceMachineEvent(&voice.machine, ev, evTime);
        if (act != VoiceActNone) {
            dispatch_async(dispatch_get_main_queue(), ^{
              if (!quitting && !sessionLocked && !captureRunning())
                  voiceDispatchAction(act);
            });
        }
        if (consume)
            return NULL;
    }
    return event;
}

static void voiceStartKeyTap(void) {
    if (voice.keyTap || voiceDisabled)
        return;
    CGEventMask mask = CGEventMaskBit(kCGEventKeyDown);
    voice.keyTap = CGEventTapCreate(kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask,
                                    voiceEventCallback, NULL);
    if (!voice.keyTap)
        voice.keyTap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask,
                                        voiceEventCallback, NULL);
    if (voice.keyTap) {
        voice.keyTapSource = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, voice.keyTap, 0);
        CFRunLoopAddSource(CFRunLoopGetMain(), voice.keyTapSource, kCFRunLoopCommonModes);
        CGEventTapEnable(voice.keyTap, true);
    }
}

static void voiceStopKeyTap(void) {
    if (voice.keyTapSource) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), voice.keyTapSource, kCFRunLoopCommonModes);
        CFRelease(voice.keyTapSource);
        voice.keyTapSource = NULL;
    }
    if (voice.keyTap) {
        CFMachPortInvalidate(voice.keyTap);
        CFRelease(voice.keyTap);
        voice.keyTap = NULL;
    }
}

static void startVoice(void) {
    if (voiceDisabled || voice.tap)
        return;
    voice.fnIsDown = false;
    voice.consumedFnDown = false;
    voiceMachineReset(&voice.machine);
    voiceWaveformReset(&voice.waveform);
    // Only monitor FlagsChanged while idle so normal typing never wakes the HID tap.
    CGEventMask mask = CGEventMaskBit(kCGEventFlagsChanged);
    // Intercept at the HID tap first so bare Fn presses never trigger the Emoji picker.
    voice.tap = CGEventTapCreate(kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask,
                                 voiceEventCallback, NULL);
    if (!voice.tap)
        voice.tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask,
                                     voiceEventCallback, NULL);
    if (voice.tap) {
        voice.tapSource = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, voice.tap, 0);
        CFRunLoopAddSource(CFRunLoopGetMain(), voice.tapSource, kCFRunLoopCommonModes);
        CGEventTapEnable(voice.tap, true);
    }
}

static void stopVoiceTap(void) {
    voiceStopKeyTap();
    if (voice.tapSource) {
        CFRunLoopRemoveSource(CFRunLoopGetMain(), voice.tapSource, kCFRunLoopCommonModes);
        CFRelease(voice.tapSource);
        voice.tapSource = NULL;
    }
    if (voice.tap) {
        CFMachPortInvalidate(voice.tap);
        CFRelease(voice.tap);
        voice.tap = NULL;
    }
}

static void setVoiceTypingEnabled(bool enabled) {
    voiceDisabled = !enabled;
    if (voiceDisabled) {
        stopVoiceTap();
        voiceCancelNow();
    } else if (!quitting) {
        startVoice();
    }
}

static void stopVoice(void) {
    stopVoiceTap();
    voiceCancelNow();
    voiceStopTimer();
    voiceReleaseColorCache();
    if (voice.insertQueue) {
        dispatch_sync(voice.insertQueue, ^{
                      });
        dispatch_release(voice.insertQueue);
        voice.insertQueue = NULL;
    }
    if (voice.panel) {
        ONE(void, voice.panel, "orderOut:", id, NULL);
        MSG(void, voice.panel, "release");
        voice.panel = voice.fxView = voice.waveView = voice.cancelBtn = voice.confirmBtn = NULL;
    }
    if (voice.audioQueue) {
        dispatch_sync(voice.audioQueue, ^{
          if (voice.audioEngine) {
              MSG(void, voice.audioEngine, "release");
              voice.audioEngine = NULL;
          }
          if (voice.recognizer) {
              MSG(void, voice.recognizer, "release");
              voice.recognizer = NULL;
          }
        });
        dispatch_release(voice.audioQueue);
        voice.audioQueue = NULL;
    } else {
        if (voice.audioEngine) {
            MSG(void, voice.audioEngine, "release");
            voice.audioEngine = NULL;
        }
        if (voice.recognizer) {
            MSG(void, voice.recognizer, "release");
            voice.recognizer = NULL;
        }
    }
}
