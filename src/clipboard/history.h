#pragma once

// History.swift returns owned arrays. Only this queue touches SQLite and Keychain.
extern id orbitHistoryOpen(int64_t cutoff);
extern id orbitHistoryImages(int64_t token);
extern bool orbitHistorySave(int64_t token, int64_t stamp, bool pinned, id row, id images, id keep);
extern bool orbitHistoryEdit(int64_t token, int pin);

static struct {
    dispatch_queue_t queue;
    dispatch_source_t timer;
    uint64_t generation;
    long days;
    id menuItem;
    bool enabled, opening, ready;
} history;

static dispatch_queue_t historyQueue(void) {
    if (!history.queue)
        history.queue = dispatch_queue_create("local.orbit.history", DISPATCH_QUEUE_SERIAL);
    return history.queue;
}

static id historyNumber(int64_t n) { return ONE(id, CLS("NSNumber"), "numberWithLongLong:", long long, n); }
static id historyAt(id list, unsigned long i) { return ONE(id, list, "objectAtIndex:", unsigned long, i); }
static long historyValue(id list, unsigned long i) { return MSG(long, historyAt(list, i), "longValue"); }
static void historyAdd(id list, id value) { ONE(void, list, "addObject:", id, value); }

static void historyReport(const char *message) {
    fprintf(stderr, "Orbit: %s\n", message);
    dispatch_async(dispatch_get_main_queue(), ^{
      ONE(void, history.menuItem, "setTitle:", id, STR(message));
    });
}

static void historyEdit(int64_t token, int pin) {
    if (!token)
        return;
    dispatch_async(historyQueue(), ^{
      if (!orbitHistoryEdit(token, pin))
          historyReport("Clipboard Storage — Edit Failed");
    });
}

// Retain immutable data, never the mutable item or its snapshot pointers.
// Each format stores [type, bytes] or [type, digest, length] for a deferred image.
static void historySave(ClipItem *item) {
    if (!history.ready || !item->snapCount || !item->text)
        return;
    id row = GET(CLS("NSMutableArray"), "new");
    id images = GET(CLS("NSMutableArray"), "new");
    id keep = GET(CLS("NSMutableArray"), "new");
    historyAdd(row, historyNumber(item->kind));
    historyAdd(row, STR(item->text) ?: STR(""));
    historyAdd(row, STR(item->appName) ?: STR(""));
    size_t fallback = MSG(size_t, item->pngFallback, "length");
    historyAdd(row, historyNumber(fallback));
    for (int i = 0; i < item->snapCount; i++) {
        id snap = GET(CLS("NSMutableArray"), "array");
        historyAdd(row, snap);
        for (int j = 0; j < item->snaps[i].formatCount; j++) {
            ClipFormat *f = &item->snaps[i].formats[j];
            id format = GET(CLS("NSMutableArray"), "array");
            historyAdd(snap, format);
            historyAdd(format, STR(f->type));
            if (f->mapped) {
                CFDataRef digest = CFDataCreate(NULL, f->digest, sizeof f->digest);
                historyAdd(format, (id)digest);
                CFRelease(digest);
                historyAdd(format, historyNumber(MSG(long, f->data, "length")));
                historyAdd(images, f->data);
            } else
                historyAdd(format, f->data);
        }
    }
    if (fallback)
        historyAdd(images, item->pngFallback);
    int64_t token;
    do {
        arc4random_buf(&token, sizeof token);
    } while (!token);
    item->token = token;
    for (int i = 0; i < clip.count; i++)
        if (clip.items[i].token && &clip.items[i] != item)
            historyAdd(keep, historyNumber(clip.items[i].token));
    time_t stamp = item->timestamp;
    bool pinned = item->pinned;
    dispatch_async(historyQueue(), ^{
      id pool = GET(CLS("NSAutoreleasePool"), "new");
      if (!orbitHistorySave(token, stamp, pinned, row, images, keep))
          historyReport("Clipboard Storage — Save Failed");
      MSG(void, row, "release");
      MSG(void, images, "release");
      MSG(void, keep, "release");
      MSG(void, pool, "drain");
    });
}

static bool historyDecode(id record, ClipItem *item) {
    item->token = historyValue(record, 0);
    item->timestamp = historyValue(record, 1);
    item->pinned = historyValue(record, 2);
    id row = historyAt(record, 3);
    item->kind = (int)historyValue(row, 0);
    item->text = strdup(MSG(const char *, historyAt(row, 1), "UTF8String"));
    if (!item->text)
        return false;
    item->textLen = strlen(item->text);
    strlcpy(item->appName, MSG(const char *, historyAt(row, 2), "UTF8String"), sizeof item->appName);
    item->fallbackLength = historyValue(row, 3);
    item->payloadBytes = item->imageBytes = item->fallbackLength;
    int n = (int)MSG(long, row, "count") - 4;
    if (n <= 0 || !(item->snaps = calloc(n, sizeof *item->snaps)))
        return false;
    item->snapCount = n;
    for (int i = 0; i < n; i++) {
        id snap = historyAt(row, i + 4);
        ClipItemSnap *s = &item->snaps[i];
        int count = (int)MSG(long, snap, "count");
        if (count <= 0 || !(s->formats = calloc(count, sizeof *s->formats)))
            return false;
        s->formatCount = count;
        for (int j = 0; j < count; j++) {
            id format = historyAt(snap, j);
            ClipFormat *f = &s->formats[j];
            f->type = strdup(MSG(const char *, historyAt(format, 0), "UTF8String"));
            if (!f->type)
                return false;
            id bytes = historyAt(format, 1);
            if (MSG(long, format, "count") == 3) {
                f->mapped = true;
                memcpy(f->digest, MSG(const void *, bytes, "bytes"), sizeof f->digest);
                f->storedLength = historyValue(format, 2);
                item->imageBytes += f->storedLength;
                item->hasImage = item->deferred = true;
            } else
                f->data = MSG(id, bytes, "retain");
            item->payloadBytes += f->mapped ? f->storedLength : MSG(size_t, bytes, "length");
        }
    }
    return true;
}

static void historyRequestImages(ClipItem *item) {
    if (!item->deferred || item->loading || item->failed)
        return;
    item->loading = true;
    int64_t token = item->token;
    dispatch_async(historyQueue(), ^{
      id pool = GET(CLS("NSAutoreleasePool"), "new");
      id images = orbitHistoryImages(token);
      int count = (int)MSG(long, images, "count");
      ClipFormat *mapped = calloc(count, sizeof *mapped);
      bool ok = count > 0 && mapped;
      id thumb = NULL;
      CGSize size = CGSizeZero;
      for (int i = 0; ok && i < count; i++) {
          id data = historyAt(images, i);
          ok = clipCacheImage(&mapped[i], data);
          if (ok && !thumb)
              thumb = clipDecodeThumbnail(data, &size);
      }
      MSG(void, images, "release");
      MSG(void, pool, "drain");
      dispatch_async(dispatch_get_main_queue(), ^{
        for (int r = 0; r < clip.count; r++) {
            ClipItem *it = &clip.items[r];
            if (it->token != token)
                continue;
            it->loading = false;
            int k = 0;
            for (int i = 0; ok && i < it->snapCount; i++)
                for (int j = 0; j < it->snaps[i].formatCount; j++) {
                    ClipFormat *f = &it->snaps[i].formats[j];
                    if (f->mapped && k < count)
                        f->data = MSG(id, mapped[k++].data, "retain");
                }
            if (ok && it->fallbackLength && k < count)
                it->pngFallback = MSG(id, mapped[k++].data, "retain");
            it->failed = !ok || k != count;
            it->deferred = it->failed;
            it->thumb = MSG(id, thumb, "retain");
            it->imageSize = size;
            ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
            break;
        }
        MSG(void, thumb, "release");
        if (mapped)
            for (int i = 0; i < count; i++)
                MSG(void, mapped[i].data, "release");
        free(mapped);
      });
    });
}

static void historyExpire(void) {
    time_t cutoff = time(NULL) - history.days * 86400;
    uint64_t keep = clipSelectedID();
    bool changed = false;
    for (int i = clip.count - 1; i >= 0; i--) {
        ClipItem *it = &clip.items[i];
        if (!it->token || it->timestamp > cutoff)
            continue;
        int mark = clipMarkIndex(it->id);
        if (mark >= 0) {
            clip.marked--;
            memmove(clip.marks + mark, clip.marks + mark + 1, (clip.marked - mark) * sizeof *clip.marks);
            clip.marksGen++;
        }
        historyEdit(it->token, -1);
        clipRemoveAt(i);
        changed = true;
    }
    if (changed) {
        clipRebuildFilter(keep);
        if (clip.visible)
            clipLayoutPanel();
        ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
    }
}

static void historyStart(void) {
    // Leave room for non-image data, labels, and SQLite pages inside the database cap.
    clip.imageBudget = history.enabled ? ClipMaxCacheBytes - 96 * 1024 * 1024 : 0;
    if (!history.enabled)
        return;
    history.opening = true;
    uint64_t generation = ++history.generation;
    time_t cutoff = time(NULL) - history.days * 86400;
    dispatch_async(historyQueue(), ^{
      id pool = GET(CLS("NSAutoreleasePool"), "new");
      id rows = orbitHistoryOpen(cutoff);
      long count = MSG(long, rows, "count");
      ClipItem *items = (rows && count <= ClipMax) ? calloc(count > 0 ? (size_t)count : 1, sizeof *items) : NULL;
      bool ok = rows && items && count <= ClipMax;
      for (int i = 0; ok && i < count; i++)
          ok = historyDecode(historyAt(rows, i), &items[i]);
      MSG(void, rows, "release");
      MSG(void, pool, "drain");
      dispatch_async(dispatch_get_main_queue(), ^{
        if (generation == history.generation) {
            history.opening = false;
            bool fits = ok && count <= ClipMax - clip.count;
            history.ready = fits;
            if (fits) {
                for (int i = 0; i < count; i++) {
                    items[i].id = ++clip.nextID;
                    clip.items[clip.count++] = items[i];
                }
                clipRebuildFilter(0);
                if (clip.visible)
                    clipLayoutPanel();
                ONE(void, clip.listView, "setNeedsDisplay:", BOOL, YES);
                history.timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
                dispatch_source_set_timer(history.timer, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC),
                                          60 * NSEC_PER_SEC, NSEC_PER_SEC);
                dispatch_source_set_event_handler(history.timer, ^{
                  historyExpire();
                });
                dispatch_resume(history.timer);
                free(items);
                trimMemory();
                return;
            }
            historyReport("Clipboard Storage — Unavailable");
        }
        if (items)
            for (int i = 0; i < count && i < ClipMax; i++)
                clipFreeItem(&items[i]);
        free(items);
      });
    });
}
