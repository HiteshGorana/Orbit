#pragma once

// One-shot handoff between clean manager runs. Only window identities and
// native desktop layout metadata cross runs. AX references and recovery frames stay local.
typedef struct {
    union {
        struct {
            double stripWidth;
            int rank, masterRank;
        } tile;
        double offset;
    };
    double weight;
    union {
        pid_t pid;
        int stripMode;
    };
    uint64_t started;
    CGWindowID id;
    int index;
    unsigned depth;
    uint8_t vertical, accordion, floating, focused, initialized, format;
} SessionEntry;

// Legacy WorkspaceSessionV1/V2 record layout for one-shot migration on upgrade.
typedef struct {
    union {
        char name[32];
        struct {
            double stripWidth;
            int rank, masterRank;
        } tile;
    };
    union {
        uint64_t started;
        double offset;
    };
    double weight;
    union {
        pid_t pid;
        int stripMode;
    };
    CGWindowID id;
    int index;
    unsigned depth, screen;
    uint8_t vertical, accordion, floating, active, focused, dynamic, initialized;
} LegacySessionEntry;

static void saveBranch(CFMutableDataRef data, Desktop *d, Node *node, Window *w, unsigned depth) {
    SessionEntry e = {.depth = depth, .weight = node && depth ? node->weight : 1, .format = 2};
    if (!depth) {
        e.initialized = d->initialized;
        e.stripMode = d->stripMode;
        e.offset = d->offset;
        double ratio = d->masterRatios[d->orientation];
        if (d->orientation || ratio)
            e.index = d->orientation + 1;
        e.weight = ratio > 0 ? ratio : 1;
    }
    if (w) {
        e.tile.stripWidth = w->stripWidth;
        e.tile.rank = w->rank;
        e.tile.masterRank = w->masterRank;
        e.pid = w->pid;
        e.id = w->id;
        e.started = watchedStart(w->pid);
        e.floating = w->floating;
        e.focused = d->focus == w->ax;
    } else {
        e.vertical = node->vertical;
        e.accordion = node->accordion;
    }
    CFDataAppendBytes(data, (const UInt8 *)&e, sizeof e);
    if (!w)
        for (Node *c = node->first; c; c = c->next)
            saveBranch(data, d, c, c->index < 0 ? NULL : &wins[c->index], depth + 1);
}

CFDataRef saveSession(void) {
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    if (!data)
        return NULL;
    Desktop *d = currentDesktop();
    bool hasWindows = false;
    for (int i = 0; i < n; i++)
        if (wins[i].desktop == activeDesktop) {
            hasWindows = true;
            break;
        }
    if (!d->initialized && !d->stripMode && !hasWindows)
        return data;
    saveBranch(data, d, &d->root, NULL, 0);
    for (int i = 0; i < n; i++)
        if (wins[i].desktop == activeDesktop && !wins[i].leaf)
            saveBranch(data, d, NULL, &wins[i], 1);
    return data;
}

static void restoreLayoutMode(Desktop *d, int stripMode, int index, double weight) {
    if (stripMode < LayoutTiling || stripMode >= LayoutCount)
        return;
    d->stripMode = stripMode;
    if (index > 0 && index <= MasterCount) {
        d->orientation = index - 1;
        d->masterRatios[d->orientation] = weight >= .1 && weight <= .9 ? weight : 0;
    }
}

static bool applySession(CFDataRef data) {
    Desktop *d = currentDesktop();
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || d->initialized)
        return false;
    CFIndex bytes = CFDataGetLength(data);
    if (!bytes || bytes % sizeof(SessionEntry) || (size_t)bytes > (4 * WINDOWS + 1) * sizeof(SessionEntry))
        return false;
    int count = (int)(bytes / sizeof(SessionEntry));
    SessionEntry *entries = malloc(bytes);
    if (!entries)
        return false;
    CFDataGetBytes(data, CFRangeMake(0, bytes), (UInt8 *)entries);
    bool matched[WINDOWS] = {0}, any = false;
    unsigned nextDepth = 0;
    int roots = 0;
    for (int k = 0; k < count; k++) {
        SessionEntry *e = &entries[k];
        bool invalidRoot = !e->depth && (roots || e->id);
        if (e->format != 2 || invalidRoot || e->depth > nextDepth || e->depth > WINDOWS || !isfinite(e->weight) ||
            e->weight <= 0 || e->weight > 1e100) {
            free(entries);
            return false;
        }
        if (!e->depth)
            roots++;
        nextDepth = e->depth + !e->id;
        if (!e->id)
            continue;
        int index = -1;
        for (int i = 0; i < n; i++)
            if (!matched[i] && wins[i].desktop == activeDesktop && wins[i].pid == e->pid && wins[i].id == e->id &&
                e->started && e->started == watchedStart(e->pid)) {
                index = i;
                matched[i] = any = true;
                break;
            }
        e->index = index;
    }
    if (!any) {
        SessionEntry *e = &entries[0];
        if (!e->depth && (e->stripMode || e->index))
            restoreLayoutMode(d, e->stripMode, e->index, e->weight);
        free(entries);
        return false;
    }
    Node *parents[WINDOWS + 1];
    for (int k = 0; k < count; k++) {
        SessionEntry *e = &entries[k];
        if (!e->depth) {
            d->initialized = e->initialized;
            if (e->stripMode >= 0 && e->stripMode < LayoutCount) {
                restoreLayoutMode(d, e->stripMode, e->index, e->weight);
                d->offset = e->offset;
                if (!isfinite(d->offset) || fabs(d->offset) > INT32_MAX)
                    d->offset = 0;
            }
            parents[0] = &d->root;
            d->root.index = -1;
            d->root.vertical = e->vertical;
            d->root.accordion = e->accordion;
            continue;
        }
        if (e->id && e->index < 0)
            continue;
        Window *w = e->id ? &wins[e->index] : NULL;
        if (w) {
            w->stripWidth = e->tile.stripWidth;
            w->rank = e->tile.rank;
            w->masterRank = e->tile.masterRank > 0 && e->tile.masterRank <= WINDOWS ? e->tile.masterRank : 0;
            if (!isfinite(w->stripWidth) || w->stripWidth < 1 || w->stripWidth > INT32_MAX)
                w->stripWidth = 0;
            if (w->rank < 0 || w->rank > WINDOWS)
                w->rank = 0;
            if (e->focused && w->rank) {
                if (!w->token)
                    w->token = ++nextToken;
                d->anchor = w->token;
            }
            if (e->focused)
                d->focus = w->ax;
            w->floating = e->floating;
            if (w->floating)
                continue;
        }
        if (!d->initialized)
            continue;
        Node *parent = parents[e->depth - 1];
        Node *node = parent ? calloc(1, sizeof *node) : NULL;
        parents[e->depth] = node;
        if (!node)
            continue;
        node->index = w ? e->index : -1;
        node->weight = e->weight;
        node->vertical = e->vertical;
        node->accordion = e->accordion;
        insertNode(parent, NULL, node);
        if (w)
            w->leaf = node;
    }
    free(entries);
    if (d->initialized) {
        normalize(&d->root, cfg.flatten);
        prepare(&d->root, -1);
    }
    return true;
}

// One-shot migration from legacy WorkspaceSessionV1/V2: keep the active workspace's
// layout mode and tree, plus surviving windows' floating flags, without dropping windows.
static bool applyLegacySession(CFDataRef data, CFDictionaryRef all) {
    Desktop *d = currentDesktop();
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || d->initialized)
        return false;
    CFIndex bytes = CFDataGetLength(data);
    if (!bytes || bytes % sizeof(LegacySessionEntry) ||
        (size_t)bytes > (4 * WINDOWS + SPACES) * sizeof(LegacySessionEntry))
        return false;
    int count = (int)(bytes / sizeof(LegacySessionEntry));
    LegacySessionEntry *entries = malloc(bytes);
    if (!entries)
        return false;
    CFDataGetBytes(data, CFRangeMake(0, bytes), (UInt8 *)entries);
    bool matched[WINDOWS] = {0}, any = false;
    unsigned nextDepth = 0;
    int activeRoot = -1;
    for (int k = 0; k < count; k++) {
        LegacySessionEntry *e = &entries[k];
        bool invalidRoot = !e->depth && (e->id || !e->name[0] || !memchr(e->name, 0, sizeof e->name));
        if (invalidRoot || e->depth > nextDepth || e->depth > WINDOWS || !isfinite(e->weight) || e->weight <= 0 ||
            e->weight > 1e100) {
            free(entries);
            return false;
        }
        if (!e->depth && (activeRoot < 0 || e->active))
            activeRoot = k;
        nextDepth = e->depth + !e->id;
        if (!e->id)
            continue;
        int index = -1;
        for (int i = 0; i < n; i++)
            if (!matched[i] && wins[i].desktop == activeDesktop && wins[i].pid == e->pid && wins[i].id == e->id &&
                e->started && e->started == watchedStart(e->pid)) {
                index = i;
                matched[i] = any = true;
                break;
            }
        e->index = index;
    }
    if (activeRoot >= 0) {
        LegacySessionEntry *root = &entries[activeRoot];
        restoreLayoutMode(d, root->stripMode, root->index, root->weight);
        if (all) {
            CFStringRef rkey =
                CFStringCreateWithFormat(NULL, NULL, CFSTR("Master.%llu.%s"), desktops[activeDesktop].id, root->name);
            if (rkey) {
                CFDataRef rdata = CFDictionaryGetValue(all, rkey);
                CFRelease(rkey);
                double ratios[MasterCount];
                if (rdata && CFGetTypeID(rdata) == CFDataGetTypeID() && CFDataGetLength(rdata) == sizeof ratios) {
                    CFDataGetBytes(rdata, CFRangeMake(0, sizeof ratios), (UInt8 *)ratios);
                    for (int side = 0; side < MasterCount; side++)
                        if (side != d->orientation && ratios[side] >= .1 && ratios[side] <= .9)
                            d->masterRatios[side] = ratios[side];
                }
            }
        }
    }
    if (!any) {
        free(entries);
        return false;
    }
    Node *parents[WINDOWS + 1];
    bool inActive = false;
    for (int k = 0; k < count; k++) {
        LegacySessionEntry *e = &entries[k];
        if (!e->depth) {
            inActive = k == activeRoot;
            if (inActive) {
                d->initialized = e->initialized;
                if (e->stripMode >= 0 && e->stripMode < LayoutCount) {
                    d->offset = e->offset;
                    if (!isfinite(d->offset) || fabs(d->offset) > INT32_MAX)
                        d->offset = 0;
                }
                parents[0] = &d->root;
                d->root.index = -1;
                d->root.vertical = e->vertical;
                d->root.accordion = e->accordion;
            }
            continue;
        }
        if (e->id && e->index < 0)
            continue;
        Window *w = e->id ? &wins[e->index] : NULL;
        if (w) {
            w->floating = e->floating;
            if (!inActive)
                continue;
            w->stripWidth = e->tile.stripWidth;
            w->rank = e->tile.rank;
            w->masterRank = e->tile.masterRank > 0 && e->tile.masterRank <= WINDOWS ? e->tile.masterRank : 0;
            if (!isfinite(w->stripWidth) || w->stripWidth < 1 || w->stripWidth > INT32_MAX)
                w->stripWidth = 0;
            if (w->rank < 0 || w->rank > WINDOWS)
                w->rank = 0;
            if (e->focused && w->rank) {
                if (!w->token)
                    w->token = ++nextToken;
                d->anchor = w->token;
            }
            if (e->focused)
                d->focus = w->ax;
            if (w->floating)
                continue;
        }
        if (!inActive || !d->initialized)
            continue;
        Node *parent = parents[e->depth - 1];
        Node *node = parent ? calloc(1, sizeof *node) : NULL;
        parents[e->depth] = node;
        if (!node)
            continue;
        node->index = w ? e->index : -1;
        node->weight = e->weight;
        node->vertical = e->vertical;
        node->accordion = e->accordion;
        insertNode(parent, NULL, node);
        if (w)
            w->leaf = node;
    }
    free(entries);
    if (d->initialized) {
        normalize(&d->root, cfg.flatten);
        prepare(&d->root, -1);
    }
    return true;
}

static CFStringRef desktopKey(void) {
    return CFStringCreateWithFormat(NULL, NULL, CFSTR("%llu"), desktops[activeDesktop].id);
}
static CFStringRef ratioKey(void) {
    return CFStringCreateWithFormat(NULL, NULL, CFSTR("Master.%llu"), desktops[activeDesktop].id);
}
static void saveMasterRatios(CFMutableDictionaryRef all) {
    Desktop *d = currentDesktop();
    for (int side = 0; side < MasterCount; side++) {
        if (side == d->orientation || !d->masterRatios[side])
            continue;
        CFStringRef key = ratioKey();
        CFDataRef data = CFDataCreate(NULL, (const UInt8 *)d->masterRatios, sizeof d->masterRatios);
        if (key && data)
            CFDictionarySetValue(all, key, data);
        if (key)
            CFRelease(key);
        if (data)
            CFRelease(data);
        break;
    }
}
static void restoreMasterRatios(CFDictionaryRef all) {
    CFStringRef key = ratioKey();
    if (!key)
        return;
    CFDataRef data = CFDictionaryGetValue(all, key);
    CFRelease(key);
    double ratios[MasterCount];
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || CFDataGetLength(data) != sizeof ratios)
        return;
    CFDataGetBytes(data, CFRangeMake(0, sizeof ratios), (UInt8 *)ratios);
    for (int side = 0; side < MasterCount; side++)
        if (side != currentDesktop()->orientation && ratios[side] >= .1 && ratios[side] <= .9)
            currentDesktop()->masterRatios[side] = ratios[side];
}
static CFPropertyListRef startupSession;
CFPropertyListRef saveDesktops(void) {
    if (startupSession)
        return CFRetain(startupSession);
    CFMutableDictionaryRef all =
        CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!all)
        return NULL;
    int original = activeDesktop;
    for (int d = 0; d < SPACES && (!d || desktops[d].id); d++) {
        selectDesktop(d);
        CFDataRef data = saveSession();
        if (data) {
            CFStringRef key = desktopKey();
            CFDictionarySetValue(all, key, data);
            saveMasterRatios(all);
            CFRelease(key);
            CFRelease(data);
        }
    }
    selectDesktop(original);
    return all;
}
static bool resumeDesktops(CFPropertyListRef data) {
    if (CFGetTypeID(data) != CFDictionaryGetTypeID())
        return applySession(data) || applyLegacySession(data, NULL);
    bool resumed = false;
    int original = activeDesktop;
    for (int d = 0; d < SPACES && (!d || desktops[d].id); d++) {
        selectDesktop(d);
        CFStringRef key = desktopKey();
        CFDataRef entry = CFDictionaryGetValue(data, key);
        bool ok = applySession(entry);
        if (ok)
            restoreMasterRatios(data);
        else
            ok = applyLegacySession(entry, data);
        if (ok && d == original)
            resumed = true;
        CFRelease(key);
    }
    selectDesktop(original);
    return resumed;
}
void loadSession(CFPropertyListRef data) {
    startupSession = data; // Takes ownership until the first scan.
}
static bool consumeStartupSession(void) {
    bool resumed = false;
    if (startupSession) {
        resumed = resumeDesktops(startupSession);
        CFRelease(startupSession);
        startupSession = NULL;
    }
    return resumed;
}
