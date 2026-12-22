#pragma once

static void switchTo(int ws) {
    if (ws < 0 || ws >= cfg.n || ws == current)
        return;
    cancelTileDrag();
    previous = current;
    current = ws;
    layout();
    indicator(cfg.names[current]);
    raiseWindow(selected());
}
// Dynamic names are appended in visit order. Recycle an unused slot only
// at capacity; never evict the back-and-forth target or an inhabited space.
static int resolveSpace(const char *name) {
    int idx = space(&cfg, name);
    if (idx >= 0)
        return idx;
    if (cfg.n < SPACES)
        idx = cfg.n++;
    else {
        for (idx = cfg.persistent; idx < cfg.n; idx++) {
            if (idx == current || idx == previous)
                continue;
            int d = 0;
            while (d < SPACES && desktops[d].id) {
                if (d != activeDesktop && (desktops[d].active == idx || desktops[d].back == idx))
                    break;
                d++;
            }
            if (d < SPACES && desktops[d].id)
                continue;
            int j = 0;
            while (j < n && wins[j].ws != idx)
                j++;
            if (j == n)
                break;
        }
        if (idx == cfg.n)
            return -1;
        // A recycled slot no longer denotes the workspace in older edits.
        cursor = editCount = 0;
        endResize();
        for (int d = 0; d < SPACES; d++)
            desktops[d].workspaces[idx] = (Workspace){0};
    }
    strlcpy(cfg.names[idx], name, sizeof cfg.names[idx]);
    return idx;
}

static void moveToSpace(Window *w, int target, bool follow) {
    removeLeaf(w);
    w->manualFrame = CGRectZero;
    w->masterRank = w->rank = 0;
    w->ws = target;
    spaces[target].focus = w->ax;
    spaces[current].focus = NULL;
    if (follow) {
        // Preserve the source workspace's focus history without raising
        // a window that will immediately be parked.
        int next = selected();
        if (next >= 0)
            recordFocus(next);
        switchTo(target);
    } else {
        layout();
        raiseWindow(selected());
    }
}
