#pragma once

// One-shot handoff between clean manager runs. Only window identities and
// layout metadata cross runs. AX references and recovery frames stay local.
typedef struct {
    // Root and leaf metadata share the original fixed-size session record.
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
} SessionEntry;

static void saveBranch(CFMutableDataRef data, int ws, Node *node, Window *w, unsigned depth) {
    SessionEntry e = {.depth = depth, .weight = node && depth ? node->weight : 1};
    if (!depth) {
        strlcpy(e.name, cfg.names[ws], sizeof e.name);
        e.active = ws == current;
        e.dynamic = ws >= cfg.persistent;
        e.initialized = spaces[ws].initialized;
        e.screen = spaces[ws].screen;
        // Root records have no process identity. Keep the existing record size.
        e.stripMode = spaces[ws].stripMode;
        e.offset = spaces[ws].offset;
        // Older roots have index zero and weight one.
        double ratio = spaces[ws].masterRatios[spaces[ws].orientation];
        if (spaces[ws].orientation || ratio)
            e.index = spaces[ws].orientation + 1;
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
        e.focused = spaces[ws].focus == w->ax;
    } else {
        e.vertical = node->vertical;
        e.accordion = node->accordion;
    }
    CFDataAppendBytes(data, (const UInt8 *)&e, sizeof e);
    if (!w)
        for (Node *c = node->first; c; c = c->next)
            saveBranch(data, ws, c, c->index < 0 ? NULL : &wins[c->index], depth + 1);
}

CFDataRef saveSession(void) {
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    if (!data)
        return NULL;
    for (int ws = 0; ws < cfg.n; ws++) {
        if (!spaces[ws].initialized && !spaces[ws].stripMode && ws != current) {
            int i = 0;
            while (i < n && (wins[i].desktop != activeDesktop || wins[i].ws != ws))
                i++;
            if (i == n)
                continue;
        }
        saveBranch(data, ws, &spaces[ws].root, NULL, 0);
        for (int i = 0; i < n; i++)
            if (wins[i].desktop == activeDesktop && wins[i].ws == ws && !wins[i].leaf)
                saveBranch(data, ws, NULL, &wins[i], 1);
    }
    return data;
}

static int resolveSpace(const char *name);
static void restoreLayoutMode(Workspace *s, const SessionEntry *e) {
    s->stripMode = e->stripMode;
    if (e->index > 0 && e->index <= MasterCount) {
        s->orientation = e->index - 1;
        s->masterRatios[s->orientation] = e->weight >= .1 && e->weight <= .9 ? e->weight : 0;
    }
}
static bool applySession(CFDataRef data) {
    if (!data || CFGetTypeID(data) != CFDataGetTypeID() || spaces[current].initialized)
        return false;
    CFIndex bytes = CFDataGetLength(data);
    if (!bytes || bytes % sizeof(SessionEntry) || (size_t)bytes > (4 * WINDOWS + SPACES) * sizeof(SessionEntry))
        return false;
    int count = bytes / sizeof(SessionEntry);
    SessionEntry *entries = malloc(bytes);
    if (!entries)
        return false;
    CFDataGetBytes(data, CFRangeMake(0, bytes), (UInt8 *)entries);
    // Validate the whole stream before changing any tree. Resolve identities
    // against the first discovery pass, regardless of enumeration order.
    bool matched[WINDOWS] = {0}, any = false;
    unsigned nextDepth = 0;
    const char *rootNames[SPACES];
    int roots = 0;
    for (int k = 0; k < count; k++) {
        SessionEntry *e = &entries[k];
        bool invalidRoot =
            !e->depth && (roots == SPACES || e->id || !e->name[0] || !memchr(e->name, 0, sizeof e->name));
        if (invalidRoot || e->depth > nextDepth || e->depth > WINDOWS || !isfinite(e->weight) || e->weight <= 0 ||
            e->weight > 1e100) {
            free(entries);
            return false;
        }
        if (!e->depth) {
            // Dynamic names may have no configuration index until replay.
            for (int i = 0; i < roots; i++)
                if (!strcmp(rootNames[i], e->name)) {
                    free(entries);
                    return false;
                }
            rootNames[roots++] = e->name;
        }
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
        // With no surviving windows restore preferences only, never stale trees or focus.
        for (int k = 0; k < count; k++) {
            SessionEntry *e = &entries[k];
            if (e->depth || e->stripMode < LayoutTiling || (!e->stripMode && !e->index) || e->stripMode >= LayoutCount)
                continue;
            int index = space(&cfg, e->name);
            if (index < 0 && e->dynamic && cfg.n < SPACES)
                index = resolveSpace(e->name);
            if (index >= 0)
                restoreLayoutMode(&spaces[index], e);
        }
        free(entries);
        return false;
    }
    Node *parents[WINDOWS + 1];
    int ws = -1;
    for (int k = 0; k < count; k++) {
        SessionEntry *e = &entries[k];
        if (!e->depth) {
            ws = space(&cfg, e->name);
            if (ws < 0 && e->dynamic && cfg.n < SPACES)
                ws = resolveSpace(e->name);
            if (ws < 0)
                continue;
            Workspace *s = &spaces[ws];
            if (e->active)
                current = ws;
            s->initialized = e->initialized;
            s->screen = e->screen < SPACES ? e->screen : 0;
            if (e->stripMode >= 0 && e->stripMode < LayoutCount) {
                restoreLayoutMode(s, e);
                s->offset = e->offset;
                if (!isfinite(s->offset) || fabs(s->offset) > INT32_MAX)
                    s->offset = 0;
            }
            parents[0] = &s->root;
            s->root.index = -1;
            s->root.vertical = e->vertical;
            s->root.accordion = e->accordion;
            continue;
        }
        if (ws < 0) {
            if (e->id && e->index >= 0)
                matched[e->index] = false;
            continue;
        }
        if (e->id && e->index < 0)
            continue;
        Window *w = e->id ? &wins[e->index] : NULL;
        if (w) {
            w->ws = ws;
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
                spaces[ws].anchor = w->token;
            }
            if (e->focused)
                spaces[ws].focus = w->ax;
            w->floating = e->floating;
            if (w->floating)
                continue;
        }
        // A window sent to an unvisited workspace has no saved tile.
        // Let its first layout pick the configured orientation and mode.
        if (!spaces[ws].initialized)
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
    for (int i = 0; i < n; i++)
        if (!matched[i] && !wins[i].routed && wins[i].desktop == activeDesktop)
            wins[i].ws = current;
    for (int i = 0; i < cfg.n; i++)
        if (spaces[i].initialized) {
            normalize(&spaces[i].root, cfg.flatten);
            prepare(&spaces[i].root, -1);
        }
    return true;
}

// Keep the validated V1 tree format inside a dictionary keyed by native desktop.
static CFStringRef desktopKey(void) {
    return CFStringCreateWithFormat(NULL, NULL, CFSTR("%llu"), desktops[activeDesktop].id);
}
// Older managers can still read the active split from the fixed-size root.
static CFStringRef ratioKey(int ws) {
    return CFStringCreateWithFormat(NULL, NULL, CFSTR("Master.%llu.%s"), desktops[activeDesktop].id, cfg.names[ws]);
}
static void saveMasterRatios(CFMutableDictionaryRef all) {
    for (int ws = 0; ws < cfg.n; ws++) {
        Workspace *s = &spaces[ws];
        for (int side = 0; side < MasterCount; side++) {
            if (side == s->orientation || !s->masterRatios[side])
                continue;
            CFStringRef key = ratioKey(ws);
            CFDataRef data = CFDataCreate(NULL, (const UInt8 *)s->masterRatios, sizeof s->masterRatios);
            if (key && data)
                CFDictionarySetValue(all, key, data);
            if (key)
                CFRelease(key);
            if (data)
                CFRelease(data);
            break;
        }
    }
}
static void restoreMasterRatios(CFDictionaryRef all) {
    for (int ws = 0; ws < cfg.n; ws++) {
        CFStringRef key = ratioKey(ws);
        if (!key)
            continue;
        CFDataRef data = CFDictionaryGetValue(all, key);
        CFRelease(key);
        double ratios[MasterCount];
        if (!data || CFGetTypeID(data) != CFDataGetTypeID() || CFDataGetLength(data) != sizeof ratios)
            continue;
        CFDataGetBytes(data, CFRangeMake(0, sizeof ratios), (UInt8 *)ratios);
        for (int side = 0; side < MasterCount; side++)
            if (side != spaces[ws].orientation && ratios[side] >= .1 && ratios[side] <= .9)
                spaces[ws].masterRatios[side] = ratios[side];
    }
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
        return applySession(data);
    bool resumed = false;
    int original = activeDesktop;
    for (int d = 0; d < SPACES && (!d || desktops[d].id); d++) {
        selectDesktop(d);
        CFStringRef key = desktopKey();
        if (applySession(CFDictionaryGetValue(data, key)) && d == original)
            resumed = true;
        restoreMasterRatios(data);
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
