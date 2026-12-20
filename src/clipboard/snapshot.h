#pragma once

// The history label describes the whole copy. Each source item independently
// needs a file URL, plain text, image, or its first usable custom representation.
enum ClipPriority { ClipFileData, ClipImageData, ClipTextData, ClipCustomData };

static enum ClipPriority clipPriority(const char *type) {
    if (!strcmp(type, "public.file-url"))
        return ClipFileData;
    if (!strcmp(type, "public.utf8-plain-text") || !strcmp(type, "NSStringPboardType"))
        return ClipTextData;
    static const char *const images[] = {
        "public.png",           "public.tiff",        "public.jpeg",       "public.heic", "public.heif",
        "org.webmproject.webp", "com.compuserve.gif", "com.microsoft.bmp", "public.webp", "public.avif",
        "public.jpeg-2000",     "image/png",          "image/jpeg",        "image/tiff",  "image/gif",
        "image/webp",           "image/heic",         "image/bmp"};
    for (size_t i = 0; i < sizeof images / sizeof *images; i++)
        if (!strcmp(type, images[i]))
            return ClipImageData;
    return ClipCustomData;
}

// Snapshot immutable NSData copies (never retain NSPasteboardItem across ownership changes).
static bool clipSnapshotData(id pb, bool *complete, ClipItemSnap **outSnaps, int *outCount, size_t *outBytes,
                             size_t *outImageBytes) {
    // History can keep partial data. A rollback (no completeness output) requires every format.
    bool all = true;
    id srcItems = GET(pb, "pasteboardItems");
    if (!srcItems)
        return false;
    unsigned long n = MSG(unsigned long, srcItems, "count");
    if (n == 0 || n > INT_MAX)
        return false;
    ClipItemSnap *snaps = calloc(n, sizeof *snaps);
    if (!snaps)
        return false;
    size_t total = 0, imageBytes = 0;
    char directory[PATH_MAX] = {0};
    bool ok = true;

    // Keep the same borrowed type lists for both passes. Validate every item
    // before asking any provider to materialize data.
    struct ClipSource {
        id types;
        enum ClipPriority preferred;
        int reserved;
    };
    struct ClipSource *sources = calloc(n, sizeof *sources);
    if (!sources) {
        free(snaps);
        return false;
    }
    for (unsigned long i = 0; i < n; i++) {
        id src = ONE(id, srcItems, "objectAtIndex:", unsigned long, i);
        id types = GET(src, "types");
        unsigned long tn = MSG(unsigned long, types, "count");
        if (!tn || tn > INT_MAX || clipTypesBlocked(types)) {
            ok = false;
            break;
        }
        sources[i] = (struct ClipSource){types, ClipCustomData, -1};
        for (unsigned long j = 0; j < tn; j++) {
            id type = ONE(id, types, "objectAtIndex:", unsigned long, j);
            const char *name = MSG(const char *, type, "UTF8String");
            if (name) {
                enum ClipPriority priority = clipPriority(name);
                if (priority < sources[i].preferred)
                    sources[i].preferred = priority;
            }
        }
        snaps[i].formats = calloc(tn, sizeof *snaps[i].formats);
        if (!snaps[i].formats) {
            ok = false;
            break;
        }
        snaps[i].formatCount = (int)tn;
    }

    // The payload budget is shared. Reserve essential formats for every item
    // before allowing optional representations from any item to spend it.
    for (int pass = 0; pass < 2 && ok; pass++) {
        for (unsigned long i = 0; i < n && ok; i++) {
            id src = ONE(id, srcItems, "objectAtIndex:", unsigned long, i);
            struct ClipSource *source = &sources[i];
            id types = source->types;
            unsigned long tn = MSG(unsigned long, types, "count");
            ClipItemSnap *snap = &snaps[i];
            for (unsigned long j = 0; j < tn; j++) {
                id tObj = ONE(id, types, "objectAtIndex:", unsigned long, j);
                const char *tUtf8 = tObj ? MSG(const char *, tObj, "UTF8String") : NULL;
                if (!tUtf8 || !tUtf8[0])
                    continue;
                enum ClipPriority priority = clipPriority(tUtf8);
                // Skip the reserved format and any candidates already tried before it.
                bool preferred = priority == source->preferred;
                if (pass == 0 && !preferred)
                    continue;
                if (pass == 1 && preferred && (int)j <= source->reserved)
                    continue;
                bool image = priority == ClipImageData;
                size_t available = image ? ClipMaxImageBytes - imageBytes : ClipMaxPayloadBytes - (total - imageBytes);
                if (!available)
                    continue;
                id data = ONE(id, src, "dataForType:", id, tObj);
                if (!data)
                    continue;
                size_t dlen = MSG(unsigned long, data, "length");
                if (dlen > available)
                    continue;
                ClipFormat stored = {.type = strdup(tUtf8)};
                if (!stored.type)
                    continue;
                if (image) {
                    if (!directory[0]) {
                        size_t len = confstr(_CS_DARWIN_USER_TEMP_DIR, directory, sizeof directory);
                        if (!len || len > sizeof directory)
                            directory[0] = 0;
                    }
                    if (clipMapImage(&stored, data, directory))
                        imageBytes += dlen;
                } else {
                    stored.data = MSG(id, data, "copy");
                }
                if (!stored.data) {
                    free(stored.type);
                    continue;
                }
                snap->formats[j] = stored;
                total += dlen;
                if (pass == 0) {
                    source->reserved = (int)j;
                    break;
                }
            }
            if (source->reserved < 0)
                ok = false;
        }
    }
    free(sources);
    if (!ok) {
        clipFreeSnaps(snaps, (int)n);
        return false;
    }
    for (unsigned long i = 0; i < n; i++) {
        // Compact only after reading, preserving the provider's preferred order.
        ClipItemSnap *snap = &snaps[i];
        int kept = 0;
        for (int j = 0; j < snap->formatCount; j++)
            if (snap->formats[j].data)
                snap->formats[kept++] = snap->formats[j];
        if (kept != snap->formatCount)
            all = false;
        snap->formatCount = kept;
    }
    if (!complete && !all) {
        clipFreeSnaps(snaps, (int)n);
        return false;
    }
    if (complete)
        *complete = all;
    *outSnaps = snaps;
    *outCount = (int)n;
    *outBytes = total;
    *outImageBytes = imageBytes;
    return true;
}
