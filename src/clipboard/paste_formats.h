#pragma once

static void clipPostCmdV(void) {
    CGEventSourceRef src = CGEventSourceCreate(kCGEventSourceStateCombinedSessionState);
    CGEventRef down = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_ANSI_V, true);
    CGEventRef up = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_ANSI_V, false);
    if (down && up) {
        CGEventSetFlags(down, kCGEventFlagMaskCommand);
        CGEventSetFlags(up, kCGEventFlagMaskCommand);
        CGEventPost(kCGHIDEventTap, down);
        CGEventPost(kCGHIDEventTap, up);
    }
    if (down)
        CFRelease(down);
    if (up)
        CFRelease(up);
    if (src)
        CFRelease(src);
}

static id clipBuildWriteObjectsFromSnaps(const ClipItemSnap *snaps, int snapCount) {
    if (!snaps || snapCount <= 0)
        return NULL;
    id arr = GET(CLS("NSMutableArray"), "new");
    for (int i = 0; i < snapCount; i++) {
        const ClipItemSnap *s = &snaps[i];
        id pbItem = GET(CLS("NSPasteboardItem"), "new");
        bool complete = s->formatCount > 0;
        for (int j = 0; j < s->formatCount && complete; j++) {
            id t = STR(s->formats[j].type);
            complete = t && s->formats[j].data &&
                       ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pbItem, sel_registerName("setData:forType:"),
                                                                 s->formats[j].data, t);
        }
        if (complete)
            ONE(void, arr, "addObject:", id, pbItem);
        MSG(void, pbItem, "release");
    }
    if ((int)MSG(unsigned long, arr, "count") != snapCount) {
        MSG(void, arr, "release");
        return NULL;
    }
    return arr; // retained
}

// Build fresh NSPasteboardItem objects for every restore.
static id clipBuildWriteObjects(const ClipItem *it) { return clipBuildWriteObjectsFromSnaps(it->snaps, it->snapCount); }

static int clipMarkedRow(int order) {
    for (int i = 0; i < clip.count; i++)
        if (clip.items[i].id == clip.marks[order])
            return i;
    return -1;
}

static const char *const clipSeparators[] = {"\n", " ", ", ", "\n\n", ""};
enum { ClipCustomSeparator = sizeof clipSeparators / sizeof *clipSeparators };

// Use the same format precedence for the footer and the actual paste.
static enum ClipPriority clipSnapKind(const ClipItemSnap *snap, id *plain) {
    enum ClipPriority kind = ClipCustomData;
    for (int k = 0; k < snap->formatCount; k++) {
        const ClipFormat *f = &snap->formats[k];
        enum ClipPriority priority = clipPriority(f->type);
        if (priority < kind)
            kind = priority;
        if (plain && priority == ClipTextData && !*plain)
            *plain = f->data;
    }
    return kind;
}

static bool clipTextGroup(void) {
    for (int i = 0; i < clip.marked; i++) {
        int row = clipMarkedRow(i);
        if (row < 0 || !clip.items[row].snapCount)
            return false;
        const ClipItem *it = &clip.items[row];
        for (int j = 0; j < it->snapCount; j++)
            if (clipSnapKind(&it->snaps[j], NULL) != ClipTextData)
                return false;
    }
    return true;
}

// Borrow original formats only while building the outgoing pasteboard on the main queue.
static id clipGroupObjects(bool *images) {
    enum ClipPriority group = ClipCustomData;
    id text = NULL, objects = NULL, sep = NULL;
    for (int i = 0; i < clip.marked; i++) {
        int row = clipMarkedRow(i);
        if (row < 0 || !clip.items[row].snapCount)
            return NULL;
        ClipItem *it = &clip.items[row];
        for (int j = 0; j < it->snapCount; j++) {
            ClipItemSnap *snap = &it->snaps[j];
            id plain = NULL;
            enum ClipPriority kind = clipSnapKind(snap, &plain);
            if (kind == ClipCustomData || (group != ClipCustomData && group != kind))
                return NULL;
            group = kind;
            if (kind == ClipTextData) {
                if (!sep) {
                    long choice = clip.separatorIndex;
                    id delimiter = choice >= 0 && choice < ClipCustomSeparator ? STR(clipSeparators[choice])
                                                                               : GET(clip.customField, "stringValue");
                    sep = ONE(id, delimiter, "dataUsingEncoding:", unsigned long, 4);
                }
                if (!plain || !sep)
                    return NULL;
                size_t n = MSG(unsigned long, text, "length");
                size_t gap = text ? MSG(unsigned long, sep, "length") : 0;
                if (gap > ClipMaxTotalBytes - n || MSG(unsigned long, plain, "length") > ClipMaxTotalBytes - n - gap)
                    return NULL;
                if (text)
                    ONE(void, text, "appendData:", id, sep);
                else
                    text = GET(CLS("NSMutableData"), "data");
                ONE(void, text, "appendData:", id, plain);
            }
        }
        if (group != ClipTextData) {
            if (!objects)
                objects = GET(CLS("NSMutableArray"), "array");
            id part = clipBuildWriteObjects(it);
            if (!part)
                return NULL;
            ONE(void, objects, "addObjectsFromArray:", id, part);
            MSG(void, part, "release");
        }
    }
    if (images)
        *images = group == ClipImageData;
    if (objects)
        return MSG(id, objects, "retain");
    ClipFormat format = {.type = "public.utf8-plain-text", .data = text};
    ClipItemSnap joined = {&format, 1};
    return clipBuildWriteObjectsFromSnaps(&joined, 1);
}
