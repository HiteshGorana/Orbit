#pragma once
#include <time.h>

void (*scrollMap)(const ScrollItem *, int);
bool (*scrollMotion)(void);
int scrollMode(void) {
    int mode = spaces[current].stripMode;
    return displayCount == 1 && !tilingPaused && (mode == LayoutSmart || mode == LayoutCenter) ? mode : 0;
}

static struct {
    Workspace *owner;
    CGRect area;
    double start, target, delta;
    uint64_t began, input;
    double focusLeft, focusWidth;
    bool pending, animate, hasGeometry;
} strip;
static void stripStop(void) {
    if (strip.owner && scrollMap)
        scrollMap(NULL, 0);
    strip.owner = NULL;
    strip.hasGeometry = false;
    strip.began = 0;
    strip.delta = 0;
    strip.animate = false;
    strip.input = 0;
}

// Rebuild from live membership so compaction never invalidates an animation.
static int stripOrder(Window **list) {
    int count = 0, after = -1;
    for (int i = 0; i < n; i++) {
        Window *w = &wins[i];
        if (w->desktop != activeDesktop || w->ws != current || w->floating || w->minimized)
            continue;
        if (!w->token)
            w->token = ++nextToken;
        int j = count++;
        while (j && w->rank && (!list[j - 1]->rank || list[j - 1]->rank > w->rank)) {
            list[j] = list[j - 1];
            j--;
        }
        list[j] = w;
    }
    for (int j = 0; j < count; j++) {
        Window *w = list[j];
        if (!w->rank && after >= 0) {
            memmove(list + after + 2, list + after + 1, (j - after - 1) * sizeof *list);
            list[++after] = w;
        }
        if (w->token == spaces[current].anchor)
            after = j;
    }
    for (int j = 0; j < count; j++)
        list[j]->rank = j + 1;
    return count;
}

static void stripTick(void);
static void stripSchedule(void) {
    if (strip.pending)
        return;
    strip.pending = true;
    uint64_t delay = NSEC_PER_SEC / 60;
    if (strip.began) {
        uint64_t elapsed = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - strip.began;
        if (elapsed >= 180 * NSEC_PER_MSEC)
            delay = 0;
        else if (elapsed + delay > 180 * NSEC_PER_MSEC)
            delay = 180 * NSEC_PER_MSEC - elapsed;
    }
    uint64_t generation = windowGeneration;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay), dispatch_get_main_queue(), ^{
      if (generation != windowGeneration)
          return;
      strip.pending = false;
      stripTick();
    });
}

static void stripLayout(CGRect area, int focused) {
    Workspace *s = &spaces[current];
    if (strip.owner != s) {
        stripStop();
        strip.owner = s;
    }
    bool changed = strip.hasGeometry && !CGRectEqualToRect(strip.area, area);
    strip.area = area;
    Window *list[WINDOWS];
    int count = stripOrder(list);
    double span = area.size.width, x = 0, left = 0, width = 0;
    uint32_t token = 0;
    for (int j = 0; j < count; j++) {
        Window *w = list[j];
        if (!w->stripWidth)
            w->stripWidth = w->last.size.width > 0 ? w->last.size.width : round(span * .6);
        w->stripWidth = fmax(w->minimum.width, fmin(span, w->stripWidth));
        if (w - wins == focused) {
            left = x;
            width = w->stripWidth;
            token = w->token;
        }
        x += w->stripWidth + cfg.x;
    }
    double limit = fmax(0, x - cfg.x - span);
    double dest = s->offset;
    changed |= strip.hasGeometry && (strip.focusLeft != left || strip.focusWidth != width);
    strip.focusLeft = left;
    strip.focusWidth = width;
    strip.hasGeometry = true;
    if (token && (changed || token != s->anchor || strip.animate || strip.began)) {
        dest = s->stripMode == 2 ? left + (width - span) / 2 : fmin(left, fmax(dest, left + width - span));
        s->anchor = token;
    }
    if (s->stripMode == 2 && token) {
        limit = fmax(limit, left + (width - span) / 2);
    }
    double low = s->stripMode == 2 && token ? fmin(0, left + (width - span) / 2) : 0;
    dest = fmax(low, fmin(limit, dest));
    if (strip.animate || (strip.began && dest != strip.target)) {
        strip.began = 0;
        if (dest != s->offset && scrollMotion && scrollMotion()) {
            strip.start = s->offset;
            strip.target = dest;
            strip.began = strip.input ? strip.input : clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        }
    }
    strip.animate = false;
    strip.input = 0;
    if (strip.began) {
        double t = fmin(1, (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - strip.began) / 180e6);
        s->offset = strip.start + (strip.target - strip.start) * (1 - (1 - t) * (1 - t) * (1 - t));
        if (t < 1)
            stripSchedule();
        else
            strip.began = 0;
    } else
        s->offset = dest;
    ScrollItem items[WINDOWS];
    stripPlainApp = 0;
    x = area.origin.x - round(s->offset);
    for (int j = 0; j < count; j++) {
        Window *w = list[j];
        CGRect r = CGRectMake(x, area.origin.y, w->stripWidth, fmax(area.size.height, w->minimum.height));
        bool visible = CGRectIntersectsRect(r, displays[0]);
        if (w->snapped && !w->hidden)
            visible = true;
        else if (w->full)
            place(w, w->noGaps ? displays[0] : area);
        else if (visible)
            place(w, r);
        else
            park(w, CGPointMake(CGRectGetMaxX(displays[0]) - 1, CGRectGetMaxY(displays[0]) - 1));
        items[j] = (ScrollItem){w->token, w->pid, visible, w->token == token};
        x += w->stripWidth + cfg.x;
    }
    stripPlainApp = -1;
    if (scrollMap)
        scrollMap(items, count);
}
static void stripTick(void) {
    if (!scrollMode() || strip.owner != &spaces[current] || checksSuspended || (!strip.began && !strip.delta))
        return;
    spaces[current].offset += strip.delta;
    strip.delta = 0;
    stripLayout(strip.area, selected());
    refreshFocusBorder();
}
void scrollPan(double delta) {
    if (scrollMode() && delta && strip.owner == &spaces[current]) {
        strip.began = 0;
        strip.delta += delta;
        stripSchedule();
    }
}
CFStringRef copyScrollTitle(uint32_t token) {
    int i = windowForToken(token);
    if (!scrollMode() || i < 0 || wins[i].desktop != activeDesktop || wins[i].ws != current)
        return NULL;
    CFTypeRef title = readAttr(wins[i].ax, kAXTitleAttribute);
    if (title && (CFGetTypeID(title) != CFStringGetTypeID() || !CFStringGetLength(title))) {
        CFRelease(title);
        return NULL;
    }
    return title;
}
static void stripFocus(Window *w) {
    int i = (int)(w - wins);
    strip.input = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    strip.delta = 0;
    strip.animate = true;
    // The ordinary layout pass handles membership, floating and fullscreen
    // transitions. A focus-only step can reuse the last prepared viewport.
    int old = selected();
    bool prepared =
        strip.owner == &spaces[current] && strip.hasGeometry && w->leaf && !w->full && old >= 0 && !wins[old].full;
    raiseWindow(i);
    if (prepared) {
        stripLayout(strip.area, i);
        refreshFocusBorder();
    } else
        layout();
}
void scrollSelect(uint32_t source, uint32_t target) {
    if (!scrollMode())
        return;
    Window *list[WINDOWS];
    int count = stripOrder(list), a = -1, b = -1;
    for (int j = 0; j < count; j++) {
        if (list[j]->token == source)
            a = j;
        if (list[j]->token == target)
            b = j;
    }
    if (a < 0 || b < 0)
        return;
    Window *w = list[a];
    for (int j = a; j != b;) {
        int next = j + (b > a ? 1 : -1);
        list[next]->rank = j + 1;
        j = next;
    }
    w->rank = b + 1;
    stripFocus(w);
}
int scrollRepeatLimit(const char *cmd) {
    if (!scrollMode() || (strcmp(cmd, "focus left") && strcmp(cmd, "focus right")))
        return 1;
    int i = selected();
    if (i < 0 || wins[i].floating || wins[i].full || !wins[i].rank)
        return 1;
    return 8;
}
void scrollRepeat(const char *cmd, int repeat) {
    Window *list[WINDOWS];
    int i = selected();
    if (i < 0)
        return;
    int count = stripOrder(list);
    int j = wins[i].rank - 1;
    if (j < 0 || j >= count || list[j] != &wins[i])
        return;
    int dir = cmd[6] == 'l' ? -1 : 1;
    // Retain intermediate focus history without raising transient windows.
    bool moved = false;
    while (repeat-- > 0 && j + dir >= 0 && j + dir < count) {
        if (moved)
            recordFocus((int)(list[j] - wins));
        moved = true;
        j += dir;
    }
    if (moved)
        stripFocus(list[j]);
}
static void stripResize(Window *w, const char *cmd) {
    int delta;
    if (sscanf(cmd, "resize smart %d", &delta) == 1 || sscanf(cmd, "resize width %d", &delta) == 1)
        w->stripWidth = fmax(1, w->stripWidth + delta);
    spaces[current].anchor = 0;
}
int workspaceLayout(int ws) { return spaces[ws].stripMode; }

static void clearWorkspaceSnaps(int ws) {
    for (int i = 0; i < n; i++)
        if (wins[i].desktop == activeDesktop && wins[i].ws == ws)
            wins[i].snapped = false;
}
void setWorkspaceLayout(int ws, int mode) {
    if (displayCount != 1 || tilingPaused || ws < 0 || ws >= cfg.n || mode < 0 || mode >= LayoutCount)
        return;
    Workspace *s = &spaces[ws];
    clearWorkspaceSnaps(ws);
    if (mode != s->stripMode && ws == current) {
        cancelTileDrag();
        endResize();
    }
    if (mode != s->stripMode && (mode == LayoutManual || s->stripMode == LayoutManual)) {
        for (int i = 0; i < n; i++) {
            Window *w = &wins[i];
            if (w->desktop != activeDesktop || w->ws != ws)
                continue;
            w->checkFrame = false;
            w->manualPrevious = CGRectZero;
            if (mode == LayoutMaster && !w->floating) {
                w->manualFrame = w->last;
                if (!w->hidden && !w->minimized)
                    frame(w->ax, &w->manualFrame);
            }
            // Free movement bypasses the placement cache. Force the first automatic write.
            if (mode != LayoutManual && !w->hidden && (!w->floating || w->full))
                w->last = CGRectZero;
        }
    }
    s->stripMode = mode;
    if ((mode == LayoutSmart || mode == LayoutCenter) && strip.owner == s)
        s->anchor = 0;
    if (ws == current)
        layout();
}

static bool stripCommand(const char *cmd) {
    Workspace *s = &spaces[current];
    if (!strncmp(cmd, "scroll ", 7) && strncmp(cmd, "scroll width ", 13)) {
        if (displayCount == 1) {
            bool disable = !strcmp(cmd, "scroll off") || (!strcmp(cmd, "scroll toggle") && scrollMode());
            setWorkspaceLayout(current, disable ? 0 : !strcmp(cmd, "scroll center") ? 2 : 1);
        }
        return true;
    }
    if (!scrollMode())
        return !strncmp(cmd, "scroll ", 7);
    int i = selected();
    if (!strncmp(cmd, "scroll width ", 13)) {
        if (i >= 0 && !wins[i].floating) {
            wins[i].stripWidth = round(strip.area.size.width * atoi(cmd + 13) / 100.);
            s->anchor = 0;
            layout();
        }
        return true;
    }
    if (i < 0 || wins[i].floating)
        return false;
    // Tree-only operations must leave the saved layout intact.
    if (!strncmp(cmd, "split ", 6) || !strncmp(cmd, "swap ", 5) || !strcmp(cmd, "move up") ||
        !strcmp(cmd, "move down") || !strcmp(cmd, "flatten-workspace-tree") || !strcmp(cmd, "balance-sizes"))
        return true;
    if (!strncmp(cmd, "layout ", 7) && strncmp(cmd, "layout floating", 15) && strcmp(cmd, "layout tiling")) {
        stripStop();
        s->stripMode = 0;
        return false;
    }
    if (!strcmp(cmd, "focus left") || !strcmp(cmd, "focus right")) {
        scrollRepeat(cmd, 1);
        return true;
    }
    if (!strcmp(cmd, "move left") || !strcmp(cmd, "move right")) {
        Window *list[WINDOWS];
        int count = stripOrder(list), j = wins[i].rank - 1;
        int k = j + (cmd[5] == 'l' ? -1 : 1);
        if (k >= 0 && k < count)
            scrollSelect(wins[i].token, list[k]->token);
        return true;
    }
    return false;
}
