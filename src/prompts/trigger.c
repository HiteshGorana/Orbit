#include "prompts/trigger.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static bool listed(const char *list, const char *bundle) {
    while (*list) {
        list += strspn(list, ", \t");
        size_t n = strcspn(list, ", \t");
        if (n && strlen(bundle) == n && !strncasecmp(list, bundle, n))
            return true;
        list += n;
    }
    return false;
}

bool triggerAllows(const TriggerRule *rule, const char *bundle) {
    if (!bundle || !*bundle)
        return !(rule->flags & TriggerOff) && !rule->apps[0] && !rule->excluded[0];
    return !(rule->flags & TriggerOff) && (!rule->apps[0] || listed(rule->apps, bundle)) &&
           !listed(rule->excluded, bundle);
}

bool triggerScopesOverlap(const TriggerRule *a, const TriggerRule *b) {
    if ((a->flags | b->flags) & TriggerOff)
        return false;
    const char *p = a->apps[0] ? a->apps : b->apps;
    if (!*p)
        return true;
    while (*p) {
        p += strspn(p, ", \t");
        size_t n = strcspn(p, ", \t");
        char bundle[sizeof a->apps];
        memcpy(bundle, p, n);
        bundle[n] = 0;
        if (n && triggerAllows(a, bundle) && triggerAllows(b, bundle))
            return true;
        p += n;
    }
    return false;
}

static unsigned char fold(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c; }

static int compareKeys(const char *a, const char *b) {
    while (*a && fold(*a) == fold(*b)) {
        a++;
        b++;
    }
    return (int)fold(*a) - fold(*b);
}

static int compareEntries(const void *a, const void *b) {
    int order = compareKeys(((const TriggerEntry *)a)->key, ((const TriggerEntry *)b)->key);
    return order ? order : strcmp(((const TriggerEntry *)a)->key, ((const TriggerEntry *)b)->key);
}

bool triggerAdd(TriggerIndex *index, const TriggerRule *rule, int item) {
    const char *p = rule->keys;
    while (*p) {
        p += strspn(p, ", \t");
        if (!*p)
            break;
        size_t n = strcspn(p, ", \t");
        if (n >= TriggerBytes || strcspn(p, "\r\n") < n)
            return false;
        if (index->count == index->capacity) {
            size_t cap = index->capacity ? index->capacity * 2 : 8;
            TriggerEntry *entries = realloc(index->entries, cap * sizeof *entries);
            if (!entries)
                return false;
            index->entries = entries;
            index->capacity = cap;
        }
        TriggerEntry *e = &index->entries[index->count++];
        memcpy(e->key, p, n);
        e->key[n] = 0;
        e->flags = rule->flags;
        e->item = item;
        index->starts[fold(*p)] = true;
        p += n;
    }
    return true;
}

static bool clash(const char *a, size_t na, unsigned fa, const char *b, size_t nb, unsigned fb) {
    size_t n = na < nb ? na : nb;
    if (na != nb && ((na < nb ? fa : fb) & TriggerSpace))
        return false;
    for (size_t i = 0; i < n; i++)
        if (a[i] != b[i] && ((fa & fb & TriggerCase) || fold(a[i]) != fold(b[i])))
            return false;
    return true;
}

// Compare only the edited aliases. Existing unrelated entries cannot invalidate an edit.
bool triggerConflicts(const TriggerRule *a, const TriggerRule *b) {
    if (!a->keys[0] || !b->keys[0] || (a != b && !triggerScopesOverlap(a, b)))
        return false;
    const char *sep = ", \t";
    for (const char *p = a->keys; *(p += strspn(p, sep));) {
        size_t n = strcspn(p, sep);
        for (const char *q = a == b ? p + n : b->keys; *(q += strspn(q, sep));) {
            size_t m = strcspn(q, sep);
            if (clash(p, n, a->flags, q, m, b->flags))
                return true;
            q += m;
        }
        p += n;
    }
    return false;
}

bool triggerCompile(TriggerIndex *index) {
    if (index->count < 2)
        return true;
    qsort(index->entries, index->count, sizeof(TriggerEntry), compareEntries);
    for (size_t i = 1; i < index->count; i++) {
        TriggerEntry *a = &index->entries[i - 1], *b = a + 1;
        if (clash(a->key, strlen(a->key), a->flags, b->key, strlen(b->key), b->flags))
            return false;
    }
    return true;
}

void triggerFree(TriggerIndex *index) {
    free(index->entries);
    *index = (TriggerIndex){0};
}

// Search only suffixes that start a compiled key. Keep the original spelling for AX verification.
const TriggerEntry *triggerFeed(const TriggerIndex *index, TriggerBuffer *b, const char *scalar) {
    if (!strcmp(scalar, "\b")) {
        while (b->length) {
            unsigned char c = b->bytes[--b->length];
            b->bytes[b->length] = 0;
            if ((c & 0xc0) != 0x80)
                break;
        }
        return NULL;
    }
    bool space = !strcmp(scalar, " ");
    if (!space) {
        size_t n = strlen(scalar);
        if (!n || n > 4) {
            *b = (TriggerBuffer){0};
            return NULL;
        }
        if (!b->length && !index->starts[fold(*scalar)])
            return NULL;
        if (b->length + n >= TriggerBytes) {
            size_t cut = b->length + n - TriggerBytes + 1;
            while (((unsigned char)b->bytes[cut] & 0xc0) == 0x80)
                cut++;
            b->length -= cut;
            memmove(b->bytes, b->bytes + cut, b->length);
        }
        memcpy(b->bytes + b->length, scalar, n + 1);
        b->length += n;
    }
    for (const char *s = b->bytes; *s; s++) {
        if (!index->starts[fold(*s)])
            continue;
        size_t lo = 0, hi = index->count;
        while (lo < hi) {
            size_t m = lo + (hi - lo) / 2;
            const TriggerEntry *e = &index->entries[m];
            int order = compareKeys(s, e->key);
            if (!order && (e->flags & TriggerCase))
                order = strcmp(s, e->key);
            if (!order) {
                if (!!(e->flags & TriggerSpace) == space)
                    return e;
                break;
            }
            if (order < 0)
                hi = m;
            else
                lo = m + 1;
        }
    }
    if (space)
        *b = (TriggerBuffer){0};
    return NULL;
}
