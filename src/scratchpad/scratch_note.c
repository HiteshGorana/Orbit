#include "scratchpad/scratch_note.h"
#include "shared/channel.h"
#include "shared/native.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool scratchPath(const char *home, char *path) {
    if (!home || !*home)
        return false;
    int n = snprintf(path, PATH_MAX, "%s/Library/Application Support/" ORBIT_NAME, home);
    if (n < 0 || n + sizeof "/scratchpad.txt.XXXXXX" > PATH_MAX || (mkdir(path, 0700) && errno != EEXIST))
        return false;
    return strlcat(path, "/scratchpad.txt", PATH_MAX) < PATH_MAX;
}

id scratchNoteCounts(id ns) {
    const char *s = ns ? MSG(const char *, ns, "UTF8String") : "";
    if (!s)
        s = "";
    size_t words = 0, chars = 0;
    bool inWord = false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if ((*p & 0xC0) != 0x80)
            chars++;
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            words++;
        }
    }
    char buf[64];
    if (chars == 0)
        buf[0] = '\0';
    else
        snprintf(buf, sizeof buf, "%zu %s · %zu %s", words, words == 1 ? "word" : "words", chars,
                 chars == 1 ? "char" : "chars");
    return STR(buf);
}

bool scratchNoteSave(const char *home, id text) {
    // Reject oversized pastes before allocating an encoded copy. Check exact bytes below.
    if (MSG(unsigned long, text, "length") > ScratchMaxBytes)
        return false;
    char dest[PATH_MAX];
    id data = ONE(id, text, "dataUsingEncoding:", unsigned long, 4);
    size_t len = MSG(unsigned long, data, "length");
    if (!data || len > ScratchMaxBytes || !scratchPath(home, dest))
        return false;
    const char *bytes = MSG(const char *, data, "bytes");
    char tmp[PATH_MAX];
    int n = snprintf(tmp, sizeof tmp, "%s.XXXXXX", dest);
    if (n <= 0 || (size_t)n >= sizeof tmp)
        return false;
    int fd = mkstemp(tmp);
    if (fd < 0)
        return false;
    size_t off = 0;
    bool ok = true;
    while (off < len) {
        ssize_t w = write(fd, bytes + off, len - off);
        if (w <= 0) {
            if (w < 0 && errno == EINTR)
                continue;
            ok = false;
            break;
        }
        off += (size_t)w;
    }
    if (close(fd) != 0)
        ok = false;
    if (ok && rename(tmp, dest) == 0)
        return true;
    unlink(tmp);
    return false;
}

id scratchNoteLoad(const char *home) {
    char src[PATH_MAX];
    if (!scratchPath(home, src))
        return NULL;
    int fd = open(src, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return errno == ENOENT ? STR("") : NULL;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > ScratchMaxBytes) {
        close(fd);
        return NULL;
    }
    size_t len = (size_t)st.st_size;
    char *buf = malloc(len + 1);
    size_t total = 0;
    while (buf && total < len) {
        ssize_t n = read(fd, buf + total, len - total);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        total += (size_t)n;
    }
    close(fd);
    id str = NULL;
    if (buf && total == len)
        str = ((id (*)(id, SEL, const void *, unsigned long, unsigned long))objc_msgSend)(
            GET(CLS("NSString"), "alloc"), sel_registerName("initWithBytes:length:encoding:"), buf, len, 4);
    free(buf);
    return MSG(id, str, "autorelease");
}
