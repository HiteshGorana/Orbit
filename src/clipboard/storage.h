#pragma once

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

static void clipInsertItem(ClipItem *incoming, uint64_t keepID) {
    for (int i = 0; i < clip.count; i++) {
        if (clipItemsEqual(&clip.items[i], incoming)) {
            // Identical bytes can come from another app. Keep the matching
            // metadata while the selected row depends on it for visibility.
            if (clip.items[i].id == keepID && ((clip.source[0] && strcasecmp(clip.source, incoming->appName)) ||
                                               (clip.query[0] && !clipMatches(incoming, STR(clip.query))))) {
                if (clip.items[i].deferred) {
                    // Use the newly captured bytes for rollback, retaining the matching label.
                    char *label = incoming->text;
                    incoming->text = clip.items[i].text;
                    clip.items[i].text = label;
                    incoming->textLen = clip.items[i].textLen;
                    memcpy(incoming->appName, clip.items[i].appName, sizeof incoming->appName);
                    incoming->id = clip.items[i].id;
                    incoming->pinned = clip.items[i].pinned;
                    clipFreeItem(&clip.items[i]);
                } else {
                    clip.items[i].timestamp = incoming->timestamp;
                    clip.items[i].completeChangeCount = incoming->completeChangeCount;
                    clipFreeItem(incoming);
                    *incoming = clip.items[i];
                }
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
    // Plan all evictions before touching history. An impossible insert must leave it intact.
    int count = clip.count + 1, images = clipImageCount() + incoming->hasImage;
    size_t imageLimit = clip.imageBudget ? clip.imageBudget : ClipMaxCacheBytes;
    size_t disk = incoming->imageBytes, memory = clipTotalBytes() + incoming->payloadBytes;
    for (int i = 0; i < clip.count; i++)
        disk += clip.items[i].imageBytes;
    memory -= disk;
    bool remove[ClipMax] = {0};
    for (int i = clip.count - 1; i >= 0; i--) {
        const ClipItem *item = &clip.items[i];
        if (clipProtected(item, keepID))
            continue;
        if ((images > ClipMaxImages && item->hasImage) || (disk > imageLimit && item->imageBytes) ||
            (memory > ClipMaxTotalBytes && item->payloadBytes > item->imageBytes)) {
            remove[i] = true;
            count--;
            images -= item->hasImage;
            disk -= item->imageBytes;
            memory -= item->payloadBytes - item->imageBytes;
        }
    }
    if (count > ClipMax)
        for (int i = clip.count - 1; i >= 0; i--)
            if (!clipProtected(&clip.items[i], keepID)) {
                remove[i] = true;
                count--;
                break;
            }
    if (count > ClipMax || images > ClipMaxImages || disk > imageLimit || memory > ClipMaxTotalBytes) {
        clipFreeItem(incoming);
        return;
    }
    for (int i = clip.count - 1; i >= 0; i--)
        if (remove[i])
            clipRemoveAt(i);
    incoming->id = ++clip.nextID;
    memmove(&clip.items[1], &clip.items[0], (size_t)clip.count * sizeof(ClipItem));
    clip.items[0] = *incoming;
    clip.count++;
}
