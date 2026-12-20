#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <objc/objc.h>
#include <stdbool.h>
#include <time.h>

enum {
    ClipKindText = 0,
    ClipKindRTF = 1,
    ClipKindURL = 2,
    ClipKindImage = 3,
    ClipKindFile = 4,
    ClipKindDir = 5,
    ClipKindMulti = 6,
    ClipKindOther = 7,
    ClipKindCount = 8
};

typedef struct {
    char *type; // UTI / pasteboard type string
    id data;    // retained immutable NSData
    bool mapped;
    size_t storedLength;
    unsigned char digest[32];
} ClipFormat;

typedef struct {
    ClipFormat *formats;
    int formatCount;
} ClipItemSnap;

typedef struct {
    uint64_t id;
    int64_t token;
    bool deferred, loading, failed;
    int kind;
    long completeChangeCount; // zero if any item or format was omitted
    bool pinned;
    bool hasImage;
    time_t timestamp;
    char *text; // display label / plain text preview
    size_t textLen;
    size_t payloadBytes, imageBytes, fallbackLength;
    char appName[64];
    id appIcon; // retained NSImage (may be NULL)
    ClipItemSnap *snaps;
    int snapCount;
    id thumb;  // retained bounded NSImage (image thumb or native file/dir icon)
    id thumb2; // retained second native icon for stacked MULTI preview
    CGSize imageSize;
    id pngFallback; // optional mapped PNG for outgoing paste only
} ClipItem;

size_t clipUtf8Trim(const char *s, size_t len, size_t cap);
size_t clipUtf8Copy(const char *src, char *dst, size_t cap, bool collapseWS);
bool clipMapImage(ClipFormat *format, id data, const char *directory);
void clipFreeSnaps(ClipItemSnap *snaps, int snapCount);
void clipFreeItem(ClipItem *it);
bool clipIsURL(const char *s, size_t len);
const char *clipKindTag(int kind);
void clipFormatAge(time_t now, time_t then, char *out, size_t cap);
bool clipItemsEqual(const ClipItem *a, const ClipItem *b);
bool clipMatches(const ClipItem *it, id needle);
