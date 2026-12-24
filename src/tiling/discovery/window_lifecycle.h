#pragma once

typedef struct {
    pid_t pid;
    AXObserverRef observer;
    dispatch_source_t exitSource;
    uint64_t started;
    bool dirty, retryDesktop, appSubscribed;
} Watch;
static Watch watches[WINDOWS];
static int nw;
static void event(AXObserverRef obs, AXUIElementRef ax, CFStringRef name, void *context) {
    (void)context;
    int j = 0;
    while (j < nw && watches[j].observer != obs)
        j++;
    if (j == nw)
        return;
    int i = find(ax, watches[j].pid);
    if (CFEqual(name, kAXResizedNotification) || CFEqual(name, kAXWindowResizedNotification) ||
        CFEqual(name, kAXMovedNotification) || CFEqual(name, kAXWindowMovedNotification)) {
        if (i >= 0) {
            noteTileMotion(&wins[i]);
            checkLater(&wins[i]);
            if (cfg.borderWidth && (manualPlacement() || wins[i].floating) && i == selected())
                refreshFocusBorder();
        }
        return;
    }
    if (CFEqual(name, kAXUIElementDestroyedNotification)) {
        if (i < 0)
            return;
        drop(i);
    } else if (i >= 0 && CFEqual(name, kAXWindowMiniaturizedNotification)) {
        if (!eq(ax, kAXMinimizedAttribute, kCFBooleanTrue))
            return;
        wins[i].minimized = true;
    } else if (i >= 0 && CFEqual(name, kAXWindowDeminiaturizedNotification)) {
        if (!eq(ax, kAXMinimizedAttribute, kCFBooleanFalse))
            return;
        wins[i].minimized = false;
        wins[i].last = CGRectZero;
    } else if (i < 0 || CFEqual(name, kAXWindowCreatedNotification) ||
               (windowSpaces && CFEqual(name, kAXFocusedWindowChangedNotification)))
        watches[j].dirty = true;
    schedule();
}
static void removeWatch(int i) {
    CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(watches[i].observer), kCFRunLoopCommonModes);
    CFRelease(watches[i].observer);
    dispatch_source_cancel(watches[i].exitSource);
    dispatch_release(watches[i].exitSource);
    watches[i] = watches[--nw];
}
void forget(pid_t pid) {
    // A root promotion can change orientation and layout before the next
    // removal. Keep sequential normalization for nested removals with flattening.
    uint32_t touched[SPACES] = {0}, sequential[SPACES] = {0};
    if (cfg.flatten)
        for (int j = 0; j < n; j++) {
            Window *w = &wins[j];
            if (w->pid == pid && w->leaf && w->leaf->parent->parent)
                sequential[w->desktop] |= 1u << w->ws;
        }
    int first = n;
    for (int j = n - 1; j >= 0; j--) {
        Window *w = &wins[j];
        if (w->pid != pid)
            continue;
        if (w->leaf && !(sequential[w->desktop] & (1u << w->ws))) {
            touched[w->desktop] |= 1u << w->ws;
            detach(w->leaf);
            free(w->leaf);
            w->leaf = NULL;
        }
        releaseWindow(w);
        first = j;
    }
    bool removed = first < n;
    if (removed)
        discardProcess(pid);
    int dst = first;
    for (int j = first + 1; j < n; j++) {
        if (wins[j].pid == pid)
            continue;
        wins[dst] = wins[j];
        if (wins[dst].leaf)
            wins[dst].leaf->index = dst;
        dst++;
    }
    n = dst;
    if (removed)
        for (int d = 0; d < SPACES; d++)
            for (uint32_t mask = touched[d]; mask; mask &= mask - 1)
                normalize(&desktops[d].workspaces[__builtin_ctz(mask)].root, cfg.flatten);
    for (int i = 0; i < nw; i++)
        if (watches[i].pid == pid) {
            removeWatch(i);
            break;
        }
    schedule();
}
static uint64_t processStart(pid_t pid) {
    struct proc_bsdinfo info;
    if (proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &info, sizeof info) != sizeof info)
        return 0;
    return info.pbi_start_tvsec * 1000000 + info.pbi_start_tvusec;
}
static bool subscribeApp(AXObserverRef o, pid_t pid) {
    AXUIElementRef app = AXUIElementCreateApplication(pid);
    AXError e1 = AXObserverAddNotification(o, app, kAXWindowCreatedNotification, NULL);
    AXError e2 = AXObserverAddNotification(o, app, kAXFocusedWindowChangedNotification, NULL);
    CFRelease(app);
    return (e1 == kAXErrorSuccess || e1 == kAXErrorNotificationAlreadyRegistered) &&
           (e2 == kAXErrorSuccess || e2 == kAXErrorNotificationAlreadyRegistered);
}
static void observeAttempt(pid_t pid, int attempt);
static void retryObserve(pid_t pid, uint64_t started, int attempt) {
    uint64_t generation = windowGeneration;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 150 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (generation != windowGeneration)
          return;
      if (checksSuspended)
          return;
      uint64_t now = processStart(pid);
      if (now && (!started || now == started))
          observeAttempt(pid, attempt);
    });
}
static void observeAttempt(pid_t pid, int attempt) {
    if (checksSuspended || pid <= 0)
        return;
    uint64_t started = processStart(pid);
    for (int i = 0; i < nw; i++)
        if (watches[i].pid == pid) {
            if (started && watches[i].started && watches[i].started != started) {
                forget(pid);
                break;
            }
            if (!watches[i].appSubscribed) {
                watches[i].appSubscribed = subscribeApp(watches[i].observer, pid);
                if (!watches[i].appSubscribed && attempt < 3)
                    retryObserve(pid, started, attempt + 1);
            }
            watches[i].dirty = true;
            // Some applications omit resize notifications.
            for (int j = 0; j < n; j++)
                if (wins[j].pid == pid)
                    checkLater(&wins[j]);
            schedule();
            return;
        }
    if (nw == WINDOWS)
        return;
    AXObserverRef o;
    if (AXObserverCreate(pid, event, &o)) {
        if (attempt < 3)
            retryObserve(pid, started, attempt + 1);
        return;
    }
    // A workspace notice can be missed or arrive after the PID has been reused.
    dispatch_source_t source =
        dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, pid, DISPATCH_PROC_EXIT, dispatch_get_main_queue());
    if (!source) {
        CFRelease(o);
        return;
    }
    bool subscribed = subscribeApp(o, pid);
    CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(o), kCFRunLoopCommonModes);
    watches[nw++] = (Watch){pid, o, source, started, true, false, subscribed};
    dispatch_source_set_event_handler(source, ^{
      for (int i = 0; i < nw; i++)
          if (watches[i].exitSource == source) {
              forget(pid);
              break;
          }
    });
    dispatch_resume(source);
    if (!subscribed && attempt < 3)
        retryObserve(pid, started, attempt + 1);
    schedule();
}
void observe(pid_t pid) { observeAttempt(pid, 0); }

static uint64_t watchedStart(pid_t pid) {
    for (int i = 0; i < nw; i++)
        if (watches[i].pid == pid)
            return watches[i].started;
    return 0;
}
