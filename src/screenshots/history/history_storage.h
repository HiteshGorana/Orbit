#pragma once
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { ShotLimit = 10 };
typedef struct {
    int slot;
    struct timespec time;
    CGImageRef thumbnail;
    CGSize size;
} Shot;
static char shotFolder[PATH_MAX];

static bool initShotFolder(const char *home) {
    if (!home ||
        snprintf(shotFolder, sizeof shotFolder, "%s/Library/Application Support/Orbit", home) >=
            (int)sizeof shotFolder - 16 ||
        (mkdir(shotFolder, 0700) && errno != EEXIST)) {
        shotFolder[0] = 0;
        return false;
    }
    strlcat(shotFolder, "/History", sizeof shotFolder);
    return true;
}

static bool shotPath(int slot, char path[PATH_MAX]) {
    if (!shotFolder[0]) {
        id home = GET(GET(CLS("NSFileManager"), "defaultManager"), "homeDirectoryForCurrentUser");
        if (!initShotFolder(MSG(const char *, home, "fileSystemRepresentation")))
            return false;
    }
    return snprintf(path, PATH_MAX, "%s/%d.png", shotFolder, slot) < PATH_MAX;
}

// Fixed slots bound storage even after a restart. Replace the oldest file atomically.
static int listShots(Shot shots[ShotLimit]) {
    int count = 0;
    for (int i = 0; i < ShotLimit; i++) {
        char path[PATH_MAX];
        struct stat st;
        if (!shotPath(i, path))
            return -1;
        if (lstat(path, &st)) {
            if (errno != ENOENT)
                return -1;
            continue;
        }
        if (!S_ISREG(st.st_mode))
            continue;
        int j = count++;
        while (j && (shots[j - 1].time.tv_sec < st.st_mtimespec.tv_sec ||
                     (shots[j - 1].time.tv_sec == st.st_mtimespec.tv_sec &&
                      shots[j - 1].time.tv_nsec < st.st_mtimespec.tv_nsec))) {
            shots[j] = shots[j - 1];
            j--;
        }
        shots[j] = (Shot){.slot = i, .time = st.st_mtimespec};
    }
    return count;
}
static void storeShot(CFDataRef data) {
    Shot shots[ShotLimit];
    int count = listShots(shots);
    if (count < 0) {
        fprintf(stderr, "Could not read Orbit history.\n");
        return;
    }
    bool used[ShotLimit] = {0};
    for (int i = 0; i < count; i++)
        used[shots[i].slot] = true;
    int slot = 0;
    while (slot < ShotLimit && used[slot])
        slot++;
    if (slot == ShotLimit)
        slot = shots[count - 1].slot;
    char path[PATH_MAX];
    if (!shotPath(slot, path) || (mkdir(shotFolder, 0700) && errno != EEXIST) ||
        !((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)((id)data, sel_registerName("writeToFile:atomically:"), STR(path),
                                                     YES))
        fprintf(stderr, "Could not store screenshot in Orbit history.\n");
}

static bool deleteShot(int slot) {
    char path[PATH_MAX];
    return shotPath(slot, path) && !unlink(path);
}

// Return the original PNG bytes without re-encoding a single selection.
static CFDataRef copyShotPNG(int slot) {
    char path[PATH_MAX];
    if (!shotPath(slot, path))
        return NULL;
    return (CFDataRef)ONE(id, GET(CLS("NSData"), "alloc"), "initWithContentsOfFile:", id, STR(path));
}

static CGImageRef loadShot(int slot, int limit, CGSize *size) {
    char path[PATH_MAX];
    if (!shotPath(slot, path))
        return NULL;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (UInt8 *)path, strlen(path), false);
    CGImageSourceRef src = url ? CGImageSourceCreateWithURL(url, NULL) : NULL;
    if (url)
        CFRelease(url);
    if (!src)
        return NULL;
    CGImageRef image = NULL;
    if (limit) {
        CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, 0, NULL);
        if (props) {
            CFNumberRef w = CFDictionaryGetValue(props, kCGImagePropertyPixelWidth);
            CFNumberRef h = CFDictionaryGetValue(props, kCGImagePropertyPixelHeight);
            if (w && h) {
                CFNumberGetValue(w, kCFNumberDoubleType, &size->width);
                CFNumberGetValue(h, kCFNumberDoubleType, &size->height);
            }
            CFRelease(props);
        }
        CFNumberRef max = CFNumberCreate(NULL, kCFNumberIntType, &limit);
        const void *keys[] = {kCGImageSourceCreateThumbnailFromImageAlways, kCGImageSourceThumbnailMaxPixelSize,
                              kCGImageSourceShouldCacheImmediately};
        const void *values[] = {kCFBooleanTrue, max, kCFBooleanTrue};
        CFDictionaryRef options = CFDictionaryCreate(NULL, keys, values, 3, NULL, NULL);
        image = CGImageSourceCreateThumbnailAtIndex(src, 0, options);
        CFRelease(options);
        CFRelease(max);
    } else
        image = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    return image;
}
