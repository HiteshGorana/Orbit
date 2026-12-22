#pragma once

static bool masterMode(void) { return displayCount == 1 && !tilingPaused && spaces[current].stripMode == LayoutMaster; }
int masterOrientation(int ws) { return spaces[ws].orientation; }

void setMasterLayout(int ws, int orientation) {
    if (ws < 0 || ws >= cfg.n || orientation < 0 || orientation >= MasterCount || displayCount != 1 || tilingPaused)
        return;
    spaces[ws].orientation = orientation;
    setWorkspaceLayout(ws, LayoutMaster);
}

static double masterFraction(const Workspace *s) {
    if (s->masterRatios[s->orientation])
        return s->masterRatios[s->orientation];
    if (s->orientation == MasterCentered)
        return .5;
    return s->orientation == MasterTop || s->orientation == MasterBottom ? .6 : .65;
}
static void masterSwap(Window *a, Window *b) {
    int rank = a->masterRank;
    a->masterRank = b->masterRank;
    b->masterRank = rank;
}

// Include temporarily unavailable members in the rank sequence so restoring
// a minimized window cannot create two masters.
static int masterOrder(Window **list, int focused) {
    // Compact sparse ranks in linear time, then append unranked arrivals.
    Window *ranked[WINDOWS] = {0};
    int highest = 0, arrivals = 0;
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (w->desktop != activeDesktop || w->ws != current)
            continue;
        int rank = w->masterRank;
        if (rank > 0 && rank <= WINDOWS && !ranked[rank - 1]) {
            ranked[rank - 1] = w;
            if (rank > highest)
                highest = rank;
        } else if (!w->floating && !w->minimized)
            list[arrivals++] = w;
    }
    int count = 0;
    for (int i = 0; i < highest; i++)
        if (ranked[i])
            ranked[count++] = ranked[i];
    if (count) {
        memmove(list + count, list, arrivals * sizeof *list);
        memcpy(list, ranked, count * sizeof *list);
    }
    count += arrivals;
    if (count && !highest && focused >= 0 && !wins[focused].floating) {
        for (int j = 0; j < count; j++)
            if (list[j] == &wins[focused]) {
                memmove(list + 1, list, j * sizeof *list);
                list[0] = &wins[focused];
                break;
            }
    }
    int visible = 0;
    for (int j = 0; j < count; j++) {
        Window *w = list[j];
        w->masterRank = j + 1;
        if (!w->floating && !w->minimized)
            list[visible++] = w;
    }
    return visible;
}
static void masterLayout(CGRect area, int focused, TileVisitor visit) {
    Window *list[WINDOWS];
    int count = masterOrder(list, focused);
    Node tiles[WINDOWS];
    for (int j = 0; j < count; j++)
        tiles[j] = (Node){.index = (int)(list[j] - wins), .minimum = list[j]->minimum, .visible = true, .weight = 1};
    Workspace *s = &spaces[current];
    layoutMasterTiles(tiles, count, s->orientation, masterFraction(s), area, &cfg, visit);
}
static void masterResize(const char *cmd) {
    Workspace *s = &spaces[current];
    bool vertical = s->orientation == MasterTop || s->orientation == MasterBottom;
    double span =
        vertical ? displays[0].size.height - cfg.top - cfg.bottom - cfg.y
                 : displays[0].size.width - cfg.left - cfg.right - cfg.x * (s->orientation == MasterCentered ? 2 : 1);
    if (span > 0)
        s->masterRatios[s->orientation] = fmax(.1, fmin(.9, masterFraction(s) + atoi(strrchr(cmd, ' ') + 1) / span));
}
static bool masterCommand(const char *cmd) {
    if (!strncmp(cmd, "master ", 7)) {
        if (masterMode()) {
            if (!strcmp(cmd, "master rotate"))
                setMasterLayout(current, (masterOrientation(current) + 1) % MasterCount);
            else {
                Window *list[WINDOWS];
                int i = selected();
                if (i >= 0 && !wins[i].floating && masterOrder(list, i) && list[0] != &wins[i]) {
                    masterSwap(list[0], &wins[i]);
                    layout();
                }
            }
        }
        return true;
    }
    if (!masterMode())
        return false;
    // Keep tree edits out of the saved tiling layout.
    if (!strncmp(cmd, "split ", 6) || !strncmp(cmd, "swap ", 5) || !strncmp(cmd, "join-with ", 10) ||
        !strncmp(cmd, "move ", 5) || !strcmp(cmd, "flatten-workspace-tree") || !strcmp(cmd, "balance-sizes"))
        return true;
    if (!strncmp(cmd, "layout ", 7) && strncmp(cmd, "layout floating", 15) && strcmp(cmd, "layout tiling"))
        spaces[current].stripMode = LayoutTiling;
    if (strncmp(cmd, "focus ", 6) || !strcmp(cmd, "focus last"))
        return false;
    int from = selected(), best = -1;
    if (from < 0)
        return true;
    bool vertical = !strcmp(cmd + 6, "up") || !strcmp(cmd + 6, "down");
    int sign = !strcmp(cmd + 6, "up") || !strcmp(cmd + 6, "left") ? -1 : 1;
    CGRect origin = wins[from].last;
    double distance = INFINITY;
    for (int j = 0; j < n; j++) {
        Window *w = &wins[j];
        if (w->desktop != activeDesktop || w->ws != current || w->floating || w->minimized || w->hidden)
            continue;
        double dx = CGRectGetMidX(w->last) - CGRectGetMidX(origin), dy = CGRectGetMidY(w->last) - CGRectGetMidY(origin);
        double along = sign * (vertical ? dy : dx), across = fabs(vertical ? dx : dy);
        double width = vertical ? origin.size.width + w->last.size.width : origin.size.height + w->last.size.height;
        if (along > 0 && across < width / 2 && along + across < distance) {
            best = j;
            distance = along + across;
        }
    }
    if (best >= 0) {
        raiseWindow(best);
        layout();
    }
    return true;
}
