#pragma once

static bool clipPostCmdV(void) {
    CGEventSourceRef src = CGEventSourceCreate(kCGEventSourceStateCombinedSessionState);
    CGEventRef down = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_ANSI_V, true);
    CGEventRef up = CGEventCreateKeyboardEvent(src, (CGKeyCode)kVK_ANSI_V, false);
    bool ready = down && up;
    if (ready) {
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
    return ready;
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
static id clipBuildWriteObjects(const ClipItem *it) {
    id objects = clipBuildWriteObjectsFromSnaps(it->snaps, it->snapCount);
    if (objects && it->pngFallback)
        ((BOOL (*)(id, SEL, id, id))objc_msgSend)(GET(objects, "firstObject"), sel_registerName("setData:forType:"),
                                                  it->pngFallback, STR("public.png"));
    return objects;
}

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

// Count actual pasteboard items, since one history row can hold several images.
static size_t clipImageGroupCount(int selected) {
    size_t count = 0;
    for (int i = 0; i < (clip.marked ? clip.marked : 1); i++) {
        int row = clip.marked ? clipMarkedRow(i) : selected;
        if (row < 0 || !clip.items[row].hasImage)
            return 0;
        const ClipItem *it = &clip.items[row];
        for (int j = 0; j < it->snapCount; j++) {
            if (clipSnapKind(&it->snaps[j], NULL) != ClipImageData)
                return 0;
            count++;
        }
    }
    return count;
}

// Keep the original items detached from NSPasteboard so a failed later write can
// restore the preceding image without rereading a provider or looking up history.
static id clipImageWrite(id templates, unsigned long index) {
    id source = ONE(id, templates, "objectAtIndex:", unsigned long, index);
    id types = GET(source, "types");
    unsigned long count = MSG(unsigned long, types, "count");
    if (!count)
        return NULL;
    id copy = MSG(id, GET(CLS("NSPasteboardItem"), "new"), "autorelease");
    for (unsigned long i = 0; i < count; i++) {
        id type = ONE(id, types, "objectAtIndex:", unsigned long, i);
        id data = ONE(id, source, "dataForType:", id, type);
        if (!data || !((BOOL (*)(id, SEL, id, id))objc_msgSend)(copy, sel_registerName("setData:forType:"), data, type))
            return NULL;
    }
    return ONE(id, CLS("NSArray"), "arrayWithObject:", id, copy);
}

static enum ClipPriority clipGroupKind(void) {
    enum ClipPriority group = ClipCustomData;
    for (int i = 0; i < clip.marked; i++) {
        int row = clipMarkedRow(i);
        if (row < 0 || !clip.items[row].snapCount)
            return ClipCustomData;
        const ClipItem *it = &clip.items[row];
        for (int j = 0; j < it->snapCount; j++) {
            enum ClipPriority kind = clipSnapKind(&it->snaps[j], NULL);
            if (kind == ClipCustomData || (group != ClipCustomData && group != kind))
                return ClipCustomData;
            group = kind;
        }
    }
    return group;
}

// Borrow original formats only while building the outgoing pasteboard on the main queue.
// Preview reads the same composed bytes without creating pasteboard items.
static id clipGroupText(void) {
    int choice = clip.separatorIndex;
    id delimiter = choice >= 0 && choice < ClipCustomSeparator ? STR(clipSeparators[choice])
                                                               : GET(clip.customField, "stringValue");
    id sep = ONE(id, delimiter, "dataUsingEncoding:", unsigned long, 4);
    if (!sep)
        return NULL;
    id text = NULL;
    for (int i = 0; i < clip.marked; i++) {
        int row = clipMarkedRow(i);
        if (row < 0 || !clip.items[row].snapCount)
            return NULL;
        const ClipItem *it = &clip.items[row];
        for (int j = 0; j < it->snapCount; j++) {
            id plain = NULL;
            if (clipSnapKind(&it->snaps[j], &plain) != ClipTextData || !plain)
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
    return text;
}

static id clipGroupObjects(void) {
    enum ClipPriority kind = clipGroupKind();
    if (kind == ClipCustomData)
        return NULL;
    if (kind == ClipTextData) {
        id text = clipGroupText();
        if (!text)
            return NULL;
        ClipFormat format = {.type = "public.utf8-plain-text", .data = text};
        ClipItemSnap joined = {&format, 1};
        return clipBuildWriteObjectsFromSnaps(&joined, 1);
    }
    id objects = GET(CLS("NSMutableArray"), "array");
    for (int i = 0; i < clip.marked; i++) {
        id part = clipBuildWriteObjects(&clip.items[clipMarkedRow(i)]);
        if (!part)
            return NULL;
        ONE(void, objects, "addObjectsFromArray:", id, part);
        MSG(void, part, "release");
    }
    return MSG(id, objects, "retain");
}
