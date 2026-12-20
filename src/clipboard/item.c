#include "clipboard/item.h"
#include "shared/native.h"
#include <CommonCrypto/CommonDigest.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Worker only. Unlink before writing any payload. The last NSData owner releases
// the mapping, including when a paste outlives its history entry.
bool clipMapImage(ClipFormat *format, id data, const char *directory) {
    size_t length = MSG(unsigned long, data, "length");
    const unsigned char *bytes = MSG(const unsigned char *, data, "bytes");
    if (!bytes || !length || length > UINT32_MAX || !directory || !*directory)
        return false;
    char path[PATH_MAX];
    int n = snprintf(path, sizeof path, "%s/orbit-clip.XXXXXX", directory);
    if (n < 0 || (size_t)n >= sizeof path)
        return false;
    int fd = mkstemp(path);
    if (fd < 0)
        return false;
    if (unlink(path) || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
        close(fd);
        return false;
    }
    size_t offset = 0;
    while (offset < length) {
        ssize_t count = write(fd, bytes + offset, length - offset);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0) {
            close(fd);
            return false;
        }
        offset += (size_t)count;
    }
    void *mapping = mmap(NULL, length, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (mapping == MAP_FAILED)
        return false;
    id mapped = ((id (*)(id, SEL, void *, unsigned long, void (^)(void *, unsigned long)))objc_msgSend)(
        GET(CLS("NSData"), "alloc"), sel_registerName("initWithBytesNoCopy:length:deallocator:"), mapping, length,
        ^(void *ptr, unsigned long size) {
          munmap(ptr, size);
        });
    if (!mapped) {
        munmap(mapping, length);
        return false;
    }
    CC_SHA256(bytes, (CC_LONG)length, format->digest);
    format->data = mapped;
    format->mapped = true;
    return true;
}

static size_t clipUtf8SeqLen(unsigned char lead) {
    if (lead < 0x80)
        return 1;
    if ((lead & 0xE0) == 0xC0)
        return 2;
    if ((lead & 0xF0) == 0xE0)
        return 3;
    if ((lead & 0xF8) == 0xF0)
        return 4;
    return 1;
}

size_t clipUtf8Trim(const char *s, size_t len, size_t cap) {
    if (len <= cap)
        return len;
    size_t n = cap;
    // Back up across UTF-8 continuation bytes (10xxxxxx) to land on the split lead byte.
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80)
        n--;
    return n;
}

// Copy complete UTF-8 sequences only, collapsing whitespace when collapseWS is true.
size_t clipUtf8Copy(const char *src, char *dst, size_t cap, bool collapseWS) {
    if (!src || cap == 0)
        return 0;
    size_t o = 0;
    bool lastSpace = false;
    while (*src && o + 1 < cap) {
        unsigned char c = (unsigned char)*src;
        if (collapseWS && (c == '\n' || c == '\r' || c == '\t' || c == ' ')) {
            src++;
            if (!lastSpace && o > 0) {
                dst[o++] = ' ';
                lastSpace = true;
            }
            continue;
        }
        size_t sl = clipUtf8SeqLen(c);
        // Verify full sequence exists and fits before NUL terminator.
        bool valid = o + sl < cap;
        for (size_t k = 1; valid && k < sl; k++)
            valid = ((unsigned char)src[k] & 0xC0) == 0x80;
        if (!valid)
            break;
        memcpy(dst + o, src, sl);
        o += sl;
        src += sl;
        lastSpace = false;
    }
    dst[o] = '\0';
    return o;
}

void clipFreeSnaps(ClipItemSnap *snaps, int snapCount) {
    for (int i = 0; i < snapCount; i++) {
        for (int j = 0; j < snaps[i].formatCount; j++) {
            free(snaps[i].formats[j].type);
            if (snaps[i].formats[j].data)
                MSG(void, snaps[i].formats[j].data, "release");
        }
        free(snaps[i].formats);
    }
    free(snaps);
}

void clipFreeItem(ClipItem *it) {
    free(it->text);
    MSG(void, it->pngFallback, "release");
    clipFreeSnaps(it->snaps, it->snapCount);
    if (it->appIcon)
        MSG(void, it->appIcon, "release");
    if (it->thumb)
        MSG(void, it->thumb, "release");
    if (it->thumb2)
        MSG(void, it->thumb2, "release");
    memset(it, 0, sizeof *it);
}

bool clipIsURL(const char *s, size_t len) {
    if (len < 8)
        return false;
    bool http = !strncmp(s, "http://", 7) || !strncmp(s, "https://", 8);
    if (!http)
        return false;
    for (size_t i = 0; i < len && i < 2048; i++)
        if (s[i] == ' ' || s[i] == '\n' || s[i] == '\t')
            return false;
    return true;
}

const char *clipKindTag(int kind) {
    switch (kind) {
    case ClipKindRTF:
        return "RTF";
    case ClipKindURL:
        return "URL";
    case ClipKindImage:
        return "IMG";
    case ClipKindFile:
        return "FILE";
    case ClipKindDir:
        return "DIR";
    case ClipKindMulti:
        return "MULTI";
    case ClipKindOther:
        return "OTHER";
    default:
        return "TXT";
    }
}

void clipFormatAge(time_t now, time_t then, char *out, size_t cap) {
    long d = (long)(now - then);
    if (d < 60)
        snprintf(out, cap, "now");
    else if (d < 3600)
        snprintf(out, cap, "%ldm", d / 60);
    else if (d < 86400)
        snprintf(out, cap, "%ldh", d / 3600);
    else
        snprintf(out, cap, "%ldd", d / 86400);
}

bool clipItemsEqual(const ClipItem *a, const ClipItem *b) {
    if (a->kind != b->kind || a->snapCount != b->snapCount || a->payloadBytes != b->payloadBytes)
        return false;
    for (int i = 0; i < a->snapCount; i++) {
        const ClipItemSnap *sa = &a->snaps[i], *sb = &b->snaps[i];
        if (sa->formatCount != sb->formatCount)
            return false;
        for (int j = 0; j < sa->formatCount; j++) {
            const ClipFormat *fa = &sa->formats[j], *fb = &sb->formats[j];
            if (!fa->type || !fb->type || strcmp(fa->type, fb->type))
                return false;
            if (fa->mapped && fb->mapped) {
                size_t alen = fa->data ? MSG(size_t, fa->data, "length") : fa->storedLength;
                size_t blen = fb->data ? MSG(size_t, fb->data, "length") : fb->storedLength;
                if (!alen || alen != blen ||
                    memcmp(fa->digest, fb->digest, sizeof fa->digest))
                    return false;
            } else if (!fa->data || !fb->data || !ONE(BOOL, fa->data, "isEqualToData:", id, fb->data))
                return false;
        }
    }
    return a->snapCount > 0;
}

static bool clipContainsCI(const char *hay, id needleNS) {
    if (!hay || !hay[0])
        return false;
    id hayNS = STR(hay);
    if (!hayNS)
        return false;
    return ONE(BOOL, hayNS, "localizedCaseInsensitiveContainsString:", id, needleNS);
}

bool clipMatches(const ClipItem *it, id needle) {
    return !needle || clipContainsCI(it->text, needle) || clipContainsCI(it->appName, needle) ||
           clipContainsCI(clipKindTag(it->kind), needle);
}
