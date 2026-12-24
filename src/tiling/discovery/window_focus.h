#pragma once

static uint64_t sequence;

static int selected(void) {
    int first = -1;
    for (int i = 0; i < n; i++)
        if (wins[i].desktop == activeDesktop && wins[i].ws == current && !wins[i].minimized) {
            if (wins[i].ax == spaces[current].focus)
                return i;
            if (first < 0 || wins[i].recent > wins[first].recent)
                first = i;
        }
    return first;
}
static void recordFocus(int i) {
    wins[i].recent = ++sequence;
    spaces[current].focus = wins[i].ax;
}
static void raiseWindow(int i) {
    if (i < 0)
        return;
    Window *w = &wins[i];
    recordFocus(i);
    managedFocus = true;
    AXUIElementSetAttributeValue(w->application, kAXFrontmostAttribute, kCFBooleanTrue);
    AXUIElementPerformAction(w->ax, kAXRaiseAction);
    AXUIElementSetAttributeValue(w->ax, kAXMainAttribute, kCFBooleanTrue);
}

static AXUIElementRef copyFocusedWindow(void) {
    AXUIElementRef sys = AXUIElementCreateSystemWide(), app = readAttr(sys, kAXFocusedApplicationAttribute);
    CFRelease(sys);
    if (!app)
        return NULL;
    AXUIElementRef ax = readAttr(app, kAXFocusedWindowAttribute);
    CFRelease(app);
    return ax;
}
static int focusedIndex(void) {
    AXUIElementRef ax = copyFocusedWindow();
    if (!ax)
        return -1;
    int i = find(ax, 0);
    CFRelease(ax);
    return i;
}

static int neighbor(int i, const char *dir) {
    bool vert = !strcmp(dir, "up") || !strcmp(dir, "down");
    int sign = (!strcmp(dir, "up") || !strcmp(dir, "left")) ? -1 : 1;
    CGRect a = wins[i].last;
    if (wins[i].floating && !wins[i].full)
        frame(wins[i].ax, &a);
    int best = -1;
    double score = INFINITY;
    for (int j = 0; j < n; j++)
        if (j != i && wins[j].desktop == activeDesktop && wins[j].ws == current && !wins[j].minimized &&
            (wins[i].floating || wins[j].floating)) {
            CGRect b = wins[j].last;
            if (wins[j].floating && !wins[j].full)
                frame(wins[j].ax, &b);
            double dx = CGRectGetMidX(b) - CGRectGetMidX(a), dy = CGRectGetMidY(b) - CGRectGetMidY(a);
            double dist = sign * (vert ? dy : dx), cost = dist + 2 * fabs(vert ? dx : dy);
            if (dist > 0 && cost < score) {
                score = cost;
                best = j;
            }
        }
    return best;
}
