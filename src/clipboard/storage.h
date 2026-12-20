#pragma once

static bool clipItemsEqual(const ClipItem *a, const ClipItem *b) {
    if (a->kind != b->kind || a->snapCount != b->snapCount || a->payloadBytes != b->payloadBytes)
        return false;
    for (int i = 0; i < a->snapCount; i++) {
        const ClipItemSnap *sa = &a->snaps[i], *sb = &b->snaps[i];
        if (sa->formatCount != sb->formatCount)
            return false;
        for (int j = 0; j < sa->formatCount; j++) {
            const ClipFormat *fa = &sa->formats[j], *fb = &sb->formats[j];
            if (!fa->type || !fb->type || strcmp(fa->type, fb->type))
                return false;
            if (!fa->data || !fb->data || !ONE(BOOL, fa->data, "isEqualToData:", id, fb->data))
                return false;
        }
    }
    return a->snapCount > 0;
}

static size_t clipTotalBytes(void) {
    size_t total = 0;
    for (int i = 0; i < clip.count; i++)
        total += clip.items[i].payloadBytes;
    return total;
}

static int clipImageCount(void) {
    int n = 0;
    for (int i = 0; i < clip.count; i++)
        if (clip.items[i].hasImage)
            n++;
    return n;
}

static void clipRemoveAt(int idx) {
    clipFreeItem(&clip.items[idx]);
    if (idx < clip.count - 1)
        memmove(&clip.items[idx], &clip.items[idx + 1], (size_t)(clip.count - idx - 1) * sizeof(ClipItem));
    clip.count--;
}

static int clipMarkIndex(uint64_t itemID) {
    for (int i = 0; i < clip.marked; i++)
        if (clip.marks[i] == itemID)
            return i;
    return -1;
}

static bool clipProtected(const ClipItem *item, uint64_t keepID) {
    return item->pinned || item->id == keepID || clipMarkIndex(item->id) >= 0;
}

static bool clipEvictOne(bool imageOnly, uint64_t keepID) {
    for (int i = clip.count - 1; i >= 0; i--) {
        if (!clipProtected(&clip.items[i], keepID) && (!imageOnly || clip.items[i].hasImage)) {
            clipRemoveAt(i);
            return true;
        }
    }
    return false;
}

static void clipInsertItem(ClipItem *incoming, uint64_t keepID) {
    for (int i = 0; i < clip.count; i++) {
        if (clipItemsEqual(&clip.items[i], incoming)) {
            // Identical bytes can come from another app. Keep the matching
            // metadata while the selected row depends on it for visibility.
            if (clip.items[i].id == keepID && clip.query[0] && !clipMatches(incoming, STR(clip.query))) {
                clip.items[i].timestamp = incoming->timestamp;
                clip.items[i].completeChangeCount = incoming->completeChangeCount;
                clipFreeItem(incoming);
                *incoming = clip.items[i];
            } else {
                incoming->pinned = clip.items[i].pinned;
                incoming->id = clip.items[i].id;
                clipFreeItem(&clip.items[i]);
            }
            memmove(&clip.items[1], &clip.items[0], (size_t)i * sizeof(ClipItem));
            clip.items[0] = *incoming;
            return;
        }
    }
    // Count the selection once, even if pinned. Reject impossible inserts before eviction.
    int protectedCount = 0, protectedImages = 0;
    size_t protectedBytes = 0;
    for (int i = 0; i < clip.count; i++) {
        if (clipProtected(&clip.items[i], keepID)) {
            protectedCount++;
            if (clip.items[i].hasImage)
                protectedImages++;
            protectedBytes += clip.items[i].payloadBytes;
        }
    }
    if ((incoming->hasImage && protectedImages >= ClipMaxImages) || protectedCount >= ClipMax ||
        protectedBytes + incoming->payloadBytes > ClipMaxTotalBytes) {
        clipFreeItem(incoming);
        return;
    }
    while (incoming->hasImage && clipImageCount() >= ClipMaxImages)
        clipEvictOne(true, keepID);
    while (clip.count >= ClipMax)
        clipEvictOne(false, keepID);
    while (clipTotalBytes() + incoming->payloadBytes > ClipMaxTotalBytes)
        clipEvictOne(false, keepID);
    incoming->id = ++clip.nextID;
    memmove(&clip.items[1], &clip.items[0], (size_t)clip.count * sizeof(ClipItem));
    clip.items[0] = *incoming;
    clip.count++;
}
