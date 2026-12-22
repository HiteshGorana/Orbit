#pragma once

// Compact preorder records. A window's token dies with its registration,
// even if its PID, window ID or wins[] slot is reused.
enum { historyLimit = 10, maxRecords = 4 * WINDOWS + SPACES };
typedef struct {
    double weight;
    uint32_t token;
    uint16_t depth;
    uint8_t ws, flags;
} TileRecord;
enum {
    verticalFlag = 1,
    accordionFlag = 2,
    pendingFlag = 4,
    floatingFlag = 8,
    fullFlag = 16,
    noGapsFlag = 32,
    initializedFlag = 64
};
typedef struct {
    int start, end, active;
    uint32_t focus[SPACES];
} LayoutState;
typedef struct {
    LayoutState before, after;
    uint32_t changed;
} Edit;
static Edit edits[historyLimit];
static int cursor, editCount;
static uint32_t nextToken, resizeToken;
static char resizeCommand[160];
// Pack the used records together so small layouts touch only a few pages.
static TileRecord records[2 * (historyLimit + 1) * maxRecords];

void endResize(void) { resizeToken = 0; }

static bool recordTree(LayoutState *s, int ws, Node *node, Window *w, int depth) {
    if (s->end - s->start >= maxRecords)
        return false;
    TileRecord *r = &records[s->end++];
    *r = (TileRecord){.ws = ws, .depth = depth, .weight = node && depth ? node->weight : 1};
    if (w) {
        if (!w->token)
            w->token = ++nextToken;
        r->token = w->token;
        r->flags =
            (w->floating ? floatingFlag : 0) | (w->full ? fullFlag : 0) | (w->full && w->noGaps ? noGapsFlag : 0);
        if (spaces[ws].focus == w->ax)
            s->focus[ws] = w->token;
        return true;
    }
    r->flags =
        (node->vertical ? verticalFlag : 0) | (node->accordion ? accordionFlag : 0) | (node->pending ? pendingFlag : 0);
    if (!depth) {
        r->token = spaces[ws].screen;
        if (spaces[ws].initialized)
            r->flags |= initializedFlag;
    }
    for (Node *c = node->first; c; c = c->next)
        if (!recordTree(s, ws, c, c->index < 0 ? NULL : &wins[c->index], depth + 1))
            return false;
    return true;
}

static LayoutState captureLayout(int start) {
    LayoutState s = {.start = start, .end = start, .active = current};
    // Prepend in reverse so detached windows retain registration order after each tree.
    int first[SPACES], next[WINDOWS];
    for (int ws = 0; ws < cfg.n; ws++)
        first[ws] = -1;
    for (int i = n - 1; i >= 0; i--) {
        Window *w = &wins[i];
        if (w->leaf || w->desktop != activeDesktop || (unsigned)w->ws >= (unsigned)cfg.n)
            continue;
        next[i] = first[w->ws];
        first[w->ws] = i;
    }
    for (int ws = 0; ws < cfg.n; ws++) {
        if (!recordTree(&s, ws, &spaces[ws].root, NULL, 0))
            return (LayoutState){.end = -1};
        for (int i = first[ws]; i >= 0; i = next[i])
            if (!recordTree(&s, ws, NULL, &wins[i], 1))
                return (LayoutState){.end = -1};
    }
    return s;
}

static LayoutState beginEdit(void) { return captureLayout(editCount ? edits[editCount - 1].after.end : 0); }

static void finishEdit(LayoutState before, const char *resize, Window *w) {
    LayoutState after = captureLayout(before.end < 0 ? 0 : before.end);
    // shortcut: discard history on exceptionally deep trees beyond the session record limit.
    if (before.end < 0 || after.end < 0) {
        cursor = editCount = 0;
        endResize();
        return;
    }
    int a = before.start, b = after.start;
    uint32_t changed = 0;
    for (int ws = 0; ws < cfg.n; ws++) {
        int left = a, right = b;
        while (a < before.end && records[a].ws == ws)
            a++;
        while (b < after.end && records[b].ws == ws)
            b++;
        if (a - left != b - right || memcmp(records + left, records + right, (a - left) * sizeof *records))
            changed |= 1u << ws;
    }
    if (!changed)
        return;
    bool repeat = resize && cursor && resizeToken && resizeToken == w->token && !strcmp(resizeCommand, resize);
    if (resize) {
        resizeToken = w->token;
        strlcpy(resizeCommand, resize, sizeof resizeCommand);
    }
    if (repeat) {
        LayoutState *last = &edits[cursor - 1].after;
        repeat = last->end - last->start == before.end - before.start &&
                 !memcmp(records + last->start, records + before.start, (before.end - before.start) * sizeof *records);
    }
    if (repeat) {
        Edit *last = &edits[cursor - 1];
        int size = after.end - after.start;
        memmove(records + last->after.start, records + after.start, size * sizeof *records);
        after.start = last->after.start;
        after.end = after.start + size;
        last->after = after;
        return;
    }
    int dest = cursor ? edits[cursor - 1].after.end : 0;
    if (cursor == historyLimit) {
        int gap = edits[0].after.end;
        memmove(records, records + gap, (dest - gap) * sizeof *records);
        memmove(edits, edits + 1, (--cursor) * sizeof *edits);
        for (int i = 0; i < cursor; i++) {
            edits[i].before.start -= gap;
            edits[i].before.end -= gap;
            edits[i].after.start -= gap;
            edits[i].after.end -= gap;
        }
        dest -= gap;
    }
    int shift = before.start - dest;
    if (shift) {
        memmove(records + dest, records + before.start, (after.end - before.start) * sizeof *records);
        before.start -= shift;
        before.end -= shift;
        after.start -= shift;
        after.end -= shift;
    }
    edits[cursor++] = (Edit){before, after, changed};
    editCount = cursor;
}

static int windowForToken(uint32_t token) {
    for (int i = 0; i < n; i++)
        if (wins[i].token == token)
            return i;
    return -1;
}

static void replay(bool redo) {
    if (redo ? cursor == editCount : !cursor)
        return;
    Edit *edit = &edits[redo ? cursor : cursor - 1];
    LayoutState *s = redo ? &edit->after : &edit->before;
    Node *nodes[maxRecords] = {0};
    // Reserve missing containers before detaching anything.
    for (int j = s->start; j < s->end; j++) {
        TileRecord r = records[j];
        if (!(edit->changed & (1u << r.ws)) || !r.depth || (r.flags & floatingFlag))
            continue;
        int i = r.token ? windowForToken(r.token) : -1;
        if (r.token && (i < 0 || wins[i].leaf || wins[i].spare))
            continue;
        if (!(nodes[j - s->start] = malloc(sizeof(Node)))) {
            for (int k = 0; k < j - s->start; k++)
                free(nodes[k]);
            return;
        }
    }
    for (int j = s->start; j < s->end; j++) {
        TileRecord r = records[j];
        if (!r.depth || !r.token || !(edit->changed & (1u << r.ws)))
            continue;
        int i = windowForToken(r.token);
        if (i < 0)
            continue;
        Window *w = &wins[i];
        if (w->leaf) {
            detach(w->leaf);
            w->spare = w->leaf;
            w->leaf = NULL;
        }
        if (spaces[w->ws].focus == w->ax)
            spaces[w->ws].focus = NULL;
    }
    for (int ws = 0; ws < cfg.n; ws++)
        if (edit->changed & (1u << ws))
            normalize(&spaces[ws].root, cfg.flatten);
    Node *parents[WINDOWS + 1];
    for (int j = s->start; j < s->end; j++) {
        TileRecord r = records[j];
        if (!(edit->changed & (1u << r.ws)))
            continue;
        Workspace *space = &spaces[r.ws];
        Node *node = nodes[j - s->start];
        int i = -1;
        if (!r.depth) {
            node = &space->root;
            space->screen = r.token;
            space->initialized = (r.flags & initializedFlag) || node->first;
        } else {
            if (r.token) {
                i = windowForToken(r.token);
                if (i < 0)
                    continue;
                Window *w = &wins[i];
                if (w->ws != r.ws) {
                    w->manualFrame = CGRectZero;
                    w->masterRank = 0;
                }
                w->ws = r.ws;
                if (r.token == s->focus[r.ws])
                    space->focus = w->ax;
                bool restoreFloat = !w->floating || w->full;
                if (w->floating && !(r.flags & floatingFlag))
                    rememberFloating(w);
                w->floating = r.flags & floatingFlag;
                w->full = r.flags & fullFlag;
                w->noGaps = r.flags & noGapsFlag;
                if (w->floating) {
                    if (restoreFloat && !w->full && !w->hidden && !w->minimized)
                        place(w, w->floatingFrame);
                    continue;
                }
                if (w->spare)
                    node = w->spare;
                w->spare = NULL;
                w->leaf = node;
            }
            *node = (Node){.index = i, .weight = r.weight};
            insertNode(parents[r.depth - 1], NULL, node);
        }
        node->vertical = r.flags & verticalFlag;
        node->accordion = r.flags & accordionFlag;
        node->pending = r.flags & pendingFlag;
        parents[r.depth] = node;
    }
    for (int ws = 0; ws < cfg.n; ws++)
        if (edit->changed & (1u << ws)) {
            normalize(&spaces[ws].root, cfg.flatten);
            if (spaces[ws].initialized)
                prepare(&spaces[ws].root, -1);
        }
    cursor += redo ? 1 : -1;
    if (current != s->active) {
        previous = current;
        current = s->active;
    }
    layout();
    indicator(cfg.names[current]);
    raiseWindow(selected());
}
