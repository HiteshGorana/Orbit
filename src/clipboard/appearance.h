#pragma once

static id clipAttrsRetained(double size, double weight, id color, bool monoDigits) {
    id font = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSFont"),
        sel_registerName(monoDigits ? "monospacedDigitSystemFontOfSize:weight:" : "systemFontOfSize:weight:"), size,
        weight);
    id keys[] = {NSFontAttributeName, NSForegroundColorAttributeName};
    id vals[] = {font, color};
    id dict = ((id (*)(id, SEL, const id *, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 2);
    return MSG(id, dict, "retain");
}

static id clipSymbol(const char *name, const char *desc, double size, double weight) {
    id img = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSImage"), sel_registerName("imageWithSystemSymbolName:accessibilityDescription:"), STR(name),
        STR(desc));
    if (!img)
        return NULL;
    id cfg = ((id (*)(id, SEL, double, double))objc_msgSend)(
        (id)CLS("NSImageSymbolConfiguration"), sel_registerName("configurationWithPointSize:weight:"), size, weight);
    return ONE(id, img, "imageWithSymbolConfiguration:", id, cfg);
}

static id clipTagBg(int kind) {
    switch (kind) {
    case ClipKindImage:
    case ClipKindDir:
        return ONE(id, GET(CLS("NSColor"), "systemBlueColor"), "colorWithAlphaComponent:", double, 0.18);
    case ClipKindURL:
        return ONE(id, GET(CLS("NSColor"), "systemTealColor"), "colorWithAlphaComponent:", double, 0.18);
    case ClipKindFile:
        return ONE(id, GET(CLS("NSColor"), "systemOrangeColor"), "colorWithAlphaComponent:", double, 0.18);
    case ClipKindMulti:
        return ONE(id, GET(CLS("NSColor"), "systemPurpleColor"), "colorWithAlphaComponent:", double, 0.18);
    default:
        return uiInkColor(0.10);
    }
}

static id clipTagTextColor(int kind) {
    id label = GET(CLS("NSColor"), "labelColor");
    id base = NULL;
    switch (kind) {
    case ClipKindImage:
    case ClipKindDir:
        base = GET(CLS("NSColor"), "systemBlueColor");
        break;
    case ClipKindURL:
        base = GET(CLS("NSColor"), "systemTealColor");
        break;
    case ClipKindFile:
        base = GET(CLS("NSColor"), "systemOrangeColor");
        break;
    case ClipKindMulti:
        base = GET(CLS("NSColor"), "systemPurpleColor");
        break;
    default:
        return uiInkColor(0.72);
    }
    return ((id (*)(id, SEL, double, id))objc_msgSend)(base, sel_registerName("blendedColorWithFraction:ofColor:"),
                                                       0.50, label);
}

static void clipEnsureAttrs(void) {
    if (clip.titleAttrs)
        return;
    id labelCol = uiInkColor(0.90);
    id secCol = uiInkColor(0.45);
    id accent = GET(CLS("NSColor"), "systemBlueColor");
    clip.titleAttrs = clipAttrsRetained(12.5, -0.10, labelCol, false);
    clip.metaAttrs = clipAttrsRetained(10.5, 0., secCol, true);
    clip.badgeAttrs = clipAttrsRetained(8.5, 0.4, uiInkColor(.96), true);
    clip.pinAttrs = clipAttrsRetained(9.5, 0.25, accent, false);
    clip.previewAttrs = clipAttrsRetained(12., -0.05, labelCol, false);
    clip.emptyAttrs = clipAttrsRetained(12.5, -0.05, secCol, false);
    for (int k = 0; k < ClipKindCount; k++)
        clip.tagAttrs[k] = clipAttrsRetained(9., 0.25, clipTagTextColor(k), false);

    static const char *const symNames[ClipKindCount] = {
        [ClipKindText] = "text.alignleft", [ClipKindRTF] = "doc.richtext",  [ClipKindURL] = "link",
        [ClipKindImage] = "photo",         [ClipKindFile] = "doc",          [ClipKindDir] = "folder",
        [ClipKindMulti] = "doc.on.doc",    [ClipKindOther] = "shippingbox",
    };
    for (int k = 0; k < ClipKindCount; k++) {
        id s = clipSymbol(symNames[k], clipKindTag(k), 12.5, 0.08);
        clip.kindIcons[k] = s ? MSG(id, s, "retain") : NULL;
    }
}

static CGRect clipVisibleFrameFor(CGPoint pt) {
    id screens = GET(CLS("NSScreen"), "screens");
    unsigned long n = MSG(unsigned long, screens, "count");
    for (unsigned long i = 0; i < n; i++) {
        id s = ONE(id, screens, "objectAtIndex:", unsigned long, i);
        if (CGRectContainsPoint(rect(s, "frame"), pt))
            return rect(s, "visibleFrame");
    }
    return n > 0 ? rect(GET(CLS("NSScreen"), "mainScreen"), "visibleFrame") : CGRectZero;
}

static void clipRefreshLayerColors(void) {
    if (!clip.panel || !clip.fxView)
        return;
    id appearance = GET(clip.panel, "effectiveAppearance");
    void (^apply)(void) = ^{
      id border = uiInkColor(0.10);
      ONE(void, GET(clip.fxView, "layer"), "setBorderColor:", CGColorRef, MSG(CGColorRef, border, "CGColor"));
      CGColorRef sepCG = MSG(CGColorRef, uiInkColor(0.07), "CGColor");
      if (clip.headerSep)
          ONE(void, GET(clip.headerSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      if (clip.footSep)
          ONE(void, GET(clip.footSep, "layer"), "setBackgroundColor:", CGColorRef, sepCG);
      if (clip.headerPipe)
          ONE(void, GET(clip.headerPipe, "layer"), "setBackgroundColor:", CGColorRef,
              MSG(CGColorRef, uiInkColor(0.14), "CGColor"));
      if (clip.closeBtn)
          ONE(void, clip.closeBtn, "setContentTintColor:", id, uiInkColor(0.55));
      clipSelectSeparator(clip.separatorIndex);
      clipStyleCustomField();
      // blendedColorWithFraction: is static; rebuild tag text attrs under active appearance.
      if (clip.titleAttrs) {
          for (int k = 0; k < ClipKindCount; k++) {
              if (clip.tagAttrs[k])
                  MSG(void, clip.tagAttrs[k], "release");
              clip.tagAttrs[k] = clipAttrsRetained(9., 0.25, clipTagTextColor(k), false);
          }
      }
    };
    if (appearance)
        ONE(void, appearance, "performAsCurrentDrawingAppearance:", void (^)(void), apply);
    else
        apply();
}

static void clipDrawText(const char *s, CGRect r, id attrs, bool wrap) {
    if (!s || !s[0])
        return;
    id ns = STR(s);
    if (!ns)
        return;
    unsigned long opts = wrap ? 1UL : (1UL | 1UL << 5);
    ((void (*)(id, SEL, CGRect, unsigned long, id, id))objc_msgSend)(
        ns, sel_registerName("drawWithRect:options:attributes:context:"), r, opts, attrs, NULL);
}
