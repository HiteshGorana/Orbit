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

static CGImageRef clipScaledImage(CGImageSourceRef src, int limit) {
    CFNumberRef maxPx = CFNumberCreate(NULL, kCFNumberIntType, &limit);
    const void *keys[] = {kCGImageSourceCreateThumbnailFromImageAlways, kCGImageSourceThumbnailMaxPixelSize,
                          kCGImageSourceShouldCacheImmediately, kCGImageSourceCreateThumbnailWithTransform};
    const void *vals[] = {kCFBooleanTrue, maxPx, kCFBooleanTrue, kCFBooleanTrue};
    CFDictionaryRef opts = CFDictionaryCreate(NULL, keys, vals, 4, NULL, NULL);
    CGImageRef cg = CGImageSourceCreateThumbnailAtIndex(src, 0, opts);
    CFRelease(opts);
    CFRelease(maxPx);
    return cg;
}

// Bound ImageIO thumbnail dimensions to limit memory use when decoding large images.
static id clipDecodeThumbnail(id data, CGSize *outSize) {
    if (!data)
        return NULL;
    CGImageSourceRef src = CGImageSourceCreateWithData((CFDataRef)data, NULL);
    if (!src)
        return NULL;
    double w = 0, h = 0;
    int orientation = 1;
    CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, 0, NULL);
    if (props) {
        CFNumberRef wn = CFDictionaryGetValue(props, kCGImagePropertyPixelWidth);
        CFNumberRef hn = CFDictionaryGetValue(props, kCGImagePropertyPixelHeight);
        CFNumberRef rotation = CFDictionaryGetValue(props, kCGImagePropertyOrientation);
        if (rotation && CFGetTypeID(rotation) == CFNumberGetTypeID())
            CFNumberGetValue(rotation, kCFNumberIntType, &orientation);
        if (wn && hn && CFGetTypeID(wn) == CFNumberGetTypeID() && CFGetTypeID(hn) == CFNumberGetTypeID()) {
            CFNumberGetValue(wn, kCFNumberDoubleType, &w);
            CFNumberGetValue(hn, kCFNumberDoubleType, &h);
        }
        CFRelease(props);
    }
    if (!isfinite(w) || !isfinite(h) || w < 1 || h < 1 || w > ClipMaxImageDim || h > ClipMaxImageDim) {
        CFRelease(src);
        return NULL;
    }
    CGImageRef cg = clipScaledImage(src, ClipThumbMax);
    CFRelease(src);
    if (!cg)
        return NULL;
    CGSize tsz = CGSizeMake(CGImageGetWidth(cg), CGImageGetHeight(cg));
    id nsImg = ((id (*)(id, SEL, CGImageRef, CGSize))objc_msgSend)(GET(CLS("NSImage"), "alloc"),
                                                                   sel_registerName("initWithCGImage:size:"), cg, tsz);
    CGImageRelease(cg);
    if (nsImg && outSize)
        *outSize = orientation >= 5 && orientation <= 8 ? CGSizeMake(h, w) : CGSizeMake(w, h);
    return nsImg;
}

// Offer a static PNG to apps that cannot import the original. Keep the source
// representations separate so rollback never adds a format to the user's copy.
static void clipPreparePNG(ClipItem *item, id data) {
    CGSize size = item->imageSize;
    if (item->snapCount != 1 || size.width * size.height > 8 * 1024 * 1024 || item->imageBytes >= ClipMaxImageBytes)
        return;
    for (int i = 0; i < item->snaps->formatCount; i++) {
        const char *type = item->snaps->formats[i].type;
        if (!strcmp(type, "public.png") || !strcmp(type, "public.tiff"))
            return;
    }
    CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)data, NULL);
    if (!source)
        return;
    CGImageRef image = clipScaledImage(source, (int)fmax(size.width, size.height));
    CFRelease(source);
    if (!image)
        return;
    CFMutableDataRef png = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef dest = png ? CGImageDestinationCreateWithData(png, CFSTR("public.png"), 1, NULL) : NULL;
    if (dest) {
        CGImageDestinationAddImage(dest, image, NULL);
        bool encoded = CGImageDestinationFinalize(dest);
        CFRelease(dest);
        size_t length = (size_t)CFDataGetLength(png);
        ClipFormat mapped = {0};
        if (encoded && length <= ClipMaxImageBytes - item->imageBytes && clipCacheImage(&mapped, (id)png)) {
            item->pngFallback = mapped.data;
            item->imageBytes += length;
            item->payloadBytes += length;
        }
    }
    if (png)
        CFRelease(png);
    CGImageRelease(image);
}

// Decode only a retained representation. A broken first flavor must not hide a usable alternative.
static bool clipImagePreview(ClipItem *item) {
    const ClipItemSnap *first = &item->snaps[0];
    for (int i = 0; i < first->formatCount; i++) {
        const ClipFormat *format = &first->formats[i];
        if (clipPriority(format->type) != ClipImageData)
            continue;
        item->thumb = clipDecodeThumbnail(format->data, &item->imageSize);
        if (item->thumb) {
            clipPreparePNG(item, format->data);
            return true;
        }
    }
    return false;
}
