#pragma once

static bool clipIsDirPath(const char *path) {
    if (!path || !path[0])
        return false;
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static id clipNativeIcon(id path) {
    if (!path)
        return NULL;
    id ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    id icon = ONE(id, ws, "iconForFile:", id, path);
    return icon ? MSG(id, icon, "retain") : NULL;
}

// Bound ImageIO thumbnail dimensions to limit memory use when decoding large images.
static id clipDecodeThumbnail(id data, CGSize *outSize) {
    if (!data)
        return NULL;
    CGImageSourceRef src = CGImageSourceCreateWithData((CFDataRef)data, NULL);
    if (!src)
        return NULL;
    double w = 0, h = 0;
    CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, 0, NULL);
    if (props) {
        CFNumberRef wn = CFDictionaryGetValue(props, kCGImagePropertyPixelWidth);
        CFNumberRef hn = CFDictionaryGetValue(props, kCGImagePropertyPixelHeight);
        if (wn && hn) {
            CFNumberGetValue(wn, kCFNumberDoubleType, &w);
            CFNumberGetValue(hn, kCFNumberDoubleType, &h);
        }
        CFRelease(props);
    }
    if (!isfinite(w) || !isfinite(h) || w < 1 || h < 1 || w > ClipMaxImageDim || h > ClipMaxImageDim) {
        CFRelease(src);
        return NULL;
    }
    int limit = ClipThumbMax;
    CFNumberRef maxPx = CFNumberCreate(NULL, kCFNumberIntType, &limit);
    const void *keys[] = {kCGImageSourceCreateThumbnailFromImageAlways, kCGImageSourceThumbnailMaxPixelSize,
                          kCGImageSourceShouldCacheImmediately};
    const void *vals[] = {kCFBooleanTrue, maxPx, kCFBooleanTrue};
    CFDictionaryRef opts = CFDictionaryCreate(NULL, keys, vals, 3, NULL, NULL);
    CGImageRef cg = CGImageSourceCreateThumbnailAtIndex(src, 0, opts);
    CFRelease(opts);
    CFRelease(maxPx);
    CFRelease(src);
    if (!cg)
        return NULL;
    double scale = fmin(1., ClipThumbMax / fmax(w, h));
    CGSize tsz = CGSizeMake(fmax(1., round(w * scale)), fmax(1., round(h * scale)));
    id nsImg = ((id (*)(id, SEL, CGImageRef, CGSize))objc_msgSend)(GET(CLS("NSImage"), "alloc"),
                                                                   sel_registerName("initWithCGImage:size:"), cg, tsz);
    CGImageRelease(cg);
    if (nsImg && outSize)
        *outSize = CGSizeMake(w, h);
    return nsImg;
}

// Decode only a retained representation. A broken first flavor must not hide a usable alternative.
static bool clipImagePreview(ClipItem *item) {
    const ClipItemSnap *first = &item->snaps[0];
    for (int i = 0; i < first->formatCount; i++) {
        const ClipFormat *format = &first->formats[i];
        if (clipPriority(format->type) != ClipImageData)
            continue;
        item->thumb = clipDecodeThumbnail(format->data, &item->imageSize);
        if (item->thumb)
            return true;
    }
    return false;
}
