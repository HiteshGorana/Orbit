#include "clipboard/item.h"
#include "shared/native.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
            if (!fa->data || !fb->data || !ONE(BOOL, fa->data, "isEqualToData:", id, fb->data))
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
