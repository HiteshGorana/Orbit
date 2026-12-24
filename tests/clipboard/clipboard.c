// Interactive & unit tests for Orbit Clipboard History (no global hotkeys registered).
#include "orbit.h"
#include <assert.h>
#include <spawn.h>
extern char **environ;

static OSStatus stubRegister(UInt32 code, UInt32 mods, EventHotKeyID key, EventTargetRef target, OptionBits flags,
                             EventHotKeyRef *ref) {
    (void)mods;
    (void)key;
    (void)target;
    (void)flags;
    *ref = (EventHotKeyRef)(uintptr_t)(code + 1);
    return noErr;
}
#define RegisterEventHotKey stubRegister
#define UnregisterEventHotKey(ref) ((void)(ref))
#define main managerMain
#include "main.c"
#undef main
#include "tiling/windows.c"

static id testPBRef;
static int stubPasteCount;
static id getTestPB(void) { return testPBRef; }
static void stubPaste(void) { stubPasteCount++; }

static void pump(double sec) {
    uint64_t end = clock_gettime_nsec_np(CLOCK_MONOTONIC) + (uint64_t)(sec * NSEC_PER_SEC);
    uint64_t now;
    while ((now = clock_gettime_nsec_np(CLOCK_MONOTONIC)) < end)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (end - now) / 1e9, false);
}

static ClipItem makeTextItem(const char *txt, int kind, const char *appName) {
    ClipItem it = {0};
    it.kind = kind;
    it.timestamp = time(NULL);
    it.text = strdup(txt);
    it.textLen = strlen(txt);
    strlcpy(it.appName, appName, sizeof it.appName);
    it.snaps = calloc(1, sizeof *it.snaps);
    it.snapCount = 1;
    it.snaps[0].formats = calloc(1, sizeof *it.snaps[0].formats);
    it.snaps[0].formatCount = 1;
    it.snaps[0].formats[0].type = strdup("public.utf8-plain-text");
    id ns = STR(txt);
    id data = ONE(id, ns, "dataUsingEncoding:", unsigned long, 4 /* NSUTF8StringEncoding */);
    it.snaps[0].formats[0].data = MSG(id, data, "copy");
    it.payloadBytes = MSG(unsigned long, data, "length");
    return it;
}

static ClipItem makeImageItem(unsigned char seed) {
    ClipItem it = {0};
    it.kind = ClipKindImage;
    it.hasImage = true;
    it.timestamp = time(NULL);
    it.text = strdup("Image (10×10)");
    it.textLen = strlen(it.text);
    unsigned char buf[16] = {seed};
    id data = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
        (id)CLS("NSData"), sel_registerName("dataWithBytes:length:"), buf, sizeof buf);
    it.snaps = calloc(1, sizeof *it.snaps);
    it.snapCount = 1;
    it.snaps[0].formats = calloc(1, sizeof *it.snaps[0].formats);
    it.snaps[0].formatCount = 1;
    it.snaps[0].formats[0].type = strdup("public.png");
    it.snaps[0].formats[0].data = MSG(id, data, "copy");
    it.payloadBytes = sizeof buf;
    return it;
}

static ClipItem makeBigItem(const char *tag, size_t bytes, bool pinned) {
    ClipItem it = makeTextItem(tag, ClipKindOther, "BigApp");
    it.pinned = pinned;
    it.payloadBytes = bytes;
    return it;
}

static id keyEvent(id window, unsigned short code, const char *chars, unsigned long mods, BOOL repeat) {
    id s = STR(chars ? chars : "");
    return ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, id, id, BOOL,
                    unsigned short))objc_msgSend)(
        (id)CLS("NSEvent"),
        sel_registerName("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:"
                         "charactersIgnoringModifiers:isARepeat:keyCode:"),
        10 /* KeyDown */, CGPointZero, mods, 0.0, MSG(long, window, "windowNumber"), NULL, s, s, repeat, code);
}

static void clearHistory(void) {
    while (clip.count > 0)
        clipRemoveAt(0);
    clip.filteredCount = 0;
    clip.selected = 0;
    clip.scrollOffset = 0;
    clip.query[0] = '\0';
}

static void testPureModel(void) {
    // UTF-8 trimming across 4-byte emoji boundary.
    const char *emoji = "a😀b"; // 1 + 4 + 1 = 6 bytes
    assert(clipUtf8Trim(emoji, 6, 10) == 6);
    assert(clipUtf8Trim(emoji, 6, 5) == 5); // ends right after emoji
    assert(clipUtf8Trim(emoji, 6, 4) == 1); // mid-emoji -> back up to 'a'
    assert(clipUtf8Trim(emoji, 6, 3) == 1);
    assert(clipUtf8Trim(emoji, 6, 2) == 1);
    assert(clipUtf8Trim(emoji, 6, 1) == 1);

    // URL detection.
    assert(clipIsURL("https://example.com/a?b=1", 23));
    assert(clipIsURL("http://localhost:8080", 21));
    assert(!clipIsURL("https://a.com b", 15));
    assert(!clipIsURL("hi", 2));

    // Age formatting.
    char age[16];
    time_t now = 100000;
    clipFormatAge(now, now - 10, age, sizeof age);
    assert(!strcmp(age, "now"));
    clipFormatAge(now, now - 120, age, sizeof age);
    assert(!strcmp(age, "2m"));
    clipFormatAge(now, now - 7200, age, sizeof age);
    assert(!strcmp(age, "2h"));
    clipFormatAge(now, now - 172800, age, sizeof age);
    assert(!strcmp(age, "2d"));

    // Dedup keeps distinct RTF vs TXT and bumps identical item preserving pin.
    clearHistory();
    ClipItem a = makeTextItem("hello", ClipKindText, "Terminal");
    ClipItem b = makeTextItem("hello", ClipKindRTF, "Notes");
    clipInsertItem(&a, 0);
    clipInsertItem(&b, 0);
    assert(clip.count == 2);
    clip.items[1].pinned = true; // pin TXT "hello"
    uint64_t pinnedID = clip.items[1].id;
    ClipItem a2 = makeTextItem("hello", ClipKindText, "Terminal");
    clipInsertItem(&a2, 0);
    assert(clip.count == 2);
    assert(clip.items[0].id == pinnedID && clip.items[0].pinned);

    // Distinct custom payloads with same UTI must NOT collide.
    ClipItem c1 = makeTextItem("payload-1", ClipKindOther, "Figma");
    ClipItem c2 = makeTextItem("payload-2", ClipKindOther, "Figma");
    clipInsertItem(&c1, 0);
    clipInsertItem(&c2, 0);
    assert(clip.count == 4);

    // Selection identity preserved across background insert.
    clipRebuildFilter(0);
    clip.selected = 1;
    uint64_t keep = clipSelectedID();
    ClipItem d = makeTextItem("newest", ClipKindText, "Zed");
    clipInsertItem(&d, 0);
    clipRebuildFilter(keep);
    assert(clipSelectedID() == keep);

    // Image count cap evicts the oldest unpinned image.
    clearHistory();
    for (int i = 0; i < ClipMaxImages + 2; i++) {
        ClipItem im = makeImageItem((unsigned char)(i + 1));
        clipInsertItem(&im, 0);
    }
    assert(clipImageCount() == ClipMaxImages);

    // A full image cache must not evict unrelated text or pinned images.
    clearHistory();
    ClipItem retained = makeTextItem("keep", ClipKindText, "Fixture");
    clipInsertItem(&retained, 0);
    for (int i = 0; i < 21; i++) {
        ClipItem image = makeImageItem(i);
        image.pinned = i != 0;
        image.imageBytes = image.payloadBytes = ClipMaxImageBytes;
        clipInsertItem(&image, 0);
    }
    assert(clipImageCount() == 20 && clip.count == 21 && clip.items[20].kind == ClipKindText);
    ClipItem rejected = makeImageItem(42);
    rejected.imageBytes = rejected.payloadBytes = ClipMaxImageBytes;
    clipInsertItem(&rejected, 0);
    assert(!rejected.snaps && clip.count == 21 && clipTotalBytes() == 20 * ClipMaxImageBytes + 4);
    // Entry cap preserves pinned item.
    clearHistory();
    ClipItem pin = makeTextItem("keep-me", ClipKindText, "Notes");
    pin.pinned = true;
    clipInsertItem(&pin, 0);
    for (int i = 0; i < ClipMax + 5; i++) {
        char buf[32];
        snprintf(buf, sizeof buf, "entry-%d", i);
        ClipItem it = makeTextItem(buf, ClipKindText, "App");
        clipInsertItem(&it, 0);
    }
    assert(clip.count == ClipMax);
    bool foundPin = false;
    for (int i = 0; i < clip.count; i++)
        if (clip.items[i].pinned && !strcmp(clip.items[i].text, "keep-me"))
            foundPin = true;
    assert(foundPin);

    // Total byte budget rejects an impossible item BEFORE evicting unpinned history.
    clearHistory();
    ClipItem big1 = makeBigItem("big-1", 30 * 1024 * 1024, true);
    ClipItem big2 = makeBigItem("keep-unpinned", 1 * 1024 * 1024, false);
    ClipItem big3 = makeBigItem("too-big", 4 * 1024 * 1024, false);
    clipInsertItem(&big1, 0);
    clipInsertItem(&big2, 0);
    clipInsertItem(&big3, 0);
    assert(clip.count == 2);
    assert(!strcmp(clip.items[0].text, "keep-unpinned"));
    assert(!strcmp(clip.items[1].text, "big-1"));

    // clipUtf8Copy never splits multibyte UTF-8 at buffer boundary.
    char emojis[256] = {0};
    for (int i = 0; i < 50; i++)
        strlcat(emojis, "😀", sizeof emojis);
    char line[160];
    clipUtf8Copy(emojis, line, sizeof line, true);
    assert(STR(line) != NULL);
    assert(strlen(line) % 4 == 0 && strlen(line) <= 156);

    // Fresh NSPasteboardItem objects built on every call.
    ClipItem sample = makeTextItem("fresh-test", ClipKindText, "App");
    id o1 = clipBuildWriteObjects(&sample);
    id o2 = clipBuildWriteObjects(&sample);
    assert(o1 && o2);
    assert(ONE(id, o1, "objectAtIndex:", unsigned long, 0) != ONE(id, o2, "objectAtIndex:", unsigned long, 0));
    MSG(void, o1, "release");
    MSG(void, o2, "release");
    clipFreeItem(&sample);

    // Search filtering across text, app name, and tag.
    clearHistory();
    ClipItem s1 = makeTextItem("https://orbit.dev", ClipKindURL, "Chrome");
    ClipItem s2 = makeTextItem("Dashboard.pdf", ClipKindFile, "Finder");
    ClipItem s3 = makeTextItem("secret note", ClipKindRTF, "Notes");
    clipInsertItem(&s1, 0);
    clipInsertItem(&s2, 0);
    clipInsertItem(&s3, 0);
    strlcpy(clip.query, "chrome", sizeof clip.query);
    clipRebuildFilter(0);
    assert(clip.filteredCount == 1 && !strcmp(clip.items[clip.filtered[0]].text, "https://orbit.dev"));
    strlcpy(clip.query, "FILE", sizeof clip.query);
    clipRebuildFilter(0);
    assert(clip.filteredCount == 1 && !strcmp(clip.items[clip.filtered[0]].text, "Dashboard.pdf"));
    strlcpy(clip.query, "rtf", sizeof clip.query);
    clipRebuildFilter(0);
    assert(clip.filteredCount == 1 && !strcmp(clip.items[clip.filtered[0]].text, "secret note"));
    clearHistory();

    // Narrow 10000x1 image / corrupt data handled safely by clipDecodeThumbnail.
    CGSize sz = CGSizeZero;
    assert(!clipDecodeThumbnail(NULL, &sz));
    const char bad[] = "not an image";
    id badData = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
        (id)CLS("NSData"), sel_registerName("dataWithBytes:length:"), bad, sizeof bad);
    assert(!clipDecodeThumbnail(badData, &sz));

    puts("PASS: pure model");
}

static void awaitCopy(void) {
    uint64_t deadline = clock_gettime_nsec_np(CLOCK_MONOTONIC) + 3 * NSEC_PER_SEC;
    while (clip.copyBusy) {
        assert(clock_gettime_nsec_np(CLOCK_MONOTONIC) < deadline);
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
    }
}

static int failures;
#define CHECK_CLIP(expr)                                                                                               \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            fprintf(stderr, "FAIL %s\n", #expr);                                                                       \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

// Wrap a private pasteboard to simulate another writer during snapshot or failed write.
static id backing;
static int raceStage, writes;
static long testGeneration(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return MSG(long, backing, "changeCount");
}
static long testClear(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    return MSG(long, backing, "clearContents");
}
static void setPrivateText(id pb, const char *s) {
    MSG(long, pb, "clearContents");
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), STR(s),
                                                     STR("public.utf8-plain-text")));
}
static id testItems(id self, SEL cmd) {
    (void)self;
    (void)cmd;
    id items = GET(backing, "pasteboardItems");
    if (raceStage == 1)
        setPrivateText(backing, "new");
    return items;
}
static BOOL testWrite(id self, SEL cmd, id objs) {
    (void)self;
    (void)cmd;
    if (++writes == 1) {
        if (raceStage == 2)
            setPrivateText(backing, "new");
        return NO;
    }
    return ONE(BOOL, backing, "writeObjects:", id, objs);
}
static void testRollback(void) {
    Class c = objc_allocateClassPair(CLS("NSObject"), "OrbitTestBoard", 0);
    class_addMethod(c, sel_registerName("changeCount"), (IMP)testGeneration, "q@:");
    class_addMethod(c, sel_registerName("clearContents"), (IMP)testClear, "q@:");
    class_addMethod(c, sel_registerName("pasteboardItems"), (IMP)testItems, "@@:");
    class_addMethod(c, sel_registerName("writeObjects:"), (IMP)testWrite, "c@:@");
    objc_registerClassPair(c);
    backing = testPBRef;
    testPBRef = GET((id)c, "new");
    for (raceStage = 0; raceStage <= 2; raceStage++) {
        setPrivateText(backing, "old");
        writes = 0;
        clipCommitSelection(false);
        awaitCopy();
        id got = ONE(id, backing, "stringForType:", id, STR("public.utf8-plain-text"));
        CHECK_CLIP(ONE(BOOL, got, "isEqualToString:", id, STR(raceStage ? "new" : "old")));
        CHECK_CLIP(writes == (raceStage == 1 ? 0 : raceStage == 2 ? 1 : 2));
    }
    // A complete recorded item supplies rollback synchronously. Reading the board
    // again would trigger the competing writer in testItems.
    uint64_t selected = clipSelectedID();
    setPrivateText(backing, "cached");
    ClipItem cached = {0};
    long cc = MSG(long, backing, "changeCount");
    assert(clipBuildItemFromPB(backing, cc, "Fixture", NULL, &cached));
    assert(cached.completeChangeCount == cc);
    clipInsertItem(&cached, 0);
    clipRebuildFilter(selected);
    raceStage = 1;
    writes = 0;
    clipCommitSelection(false);
    assert(!clip.copyBusy && writes == 2);
    id got = ONE(id, backing, "stringForType:", id, STR("public.utf8-plain-text"));
    assert(ONE(BOOL, got, "isEqualToString:", id, STR("cached")));
    MSG(void, testPBRef, "release");
    testPBRef = backing;
    ClipFormat formats[] = {clip.items[0].snaps[0].formats[0], {.type = "public.rtf"}};
    ClipItemSnap incomplete = {.formats = formats, .formatCount = 2};
    id objects = clipBuildWriteObjectsFromSnaps(&incomplete, 1);
    CHECK_CLIP(!objects);
    if (objects)
        MSG(void, objects, "release");
}

static id makePNGData(size_t w, size_t h);

static void testSelectionRaces(void) {
    // No timer is running. Return itself must notice the copy made after opening.
    clip.paused = false;
    clipResetBaseline();
    toggleClipboard();
    assert(!clip.captureBusy && clip.filteredCount);
    setPrivateText(testPBRef, "between polls");
    long fresh = MSG(long, testPBRef, "changeCount");
    clipHandleKey(kVK_Return, 0, NO);
    CHECK_CLIP(clip.captureBusy && !clip.copyBusy);
    dispatch_sync(clip.worker, ^{
                  });
    pump(0.05);
    CHECK_CLIP(clip.visible && MSG(long, testPBRef, "changeCount") == fresh);
    CHECK_CLIP(!strcmp(clip.items[0].text, "between polls"));
    clipClosePanel(false);

    // Replace the copy after the worker finishes but before the main queue commits it.
    setPrivateText(testPBRef, "superseded");
    clipScheduleCaptureIfChanged();
    dispatch_sync(clip.worker, ^{
                  });
    setPrivateText(testPBRef, "latest");
    pump(.05);
    dispatch_sync(clip.worker, ^{
                  });
    pump(.05);
    CHECK_CLIP(!clip.captureBusy && !strcmp(clip.items[0].text, "latest"));
    CHECK_CLIP(strcmp(clip.items[1].text, "superseded"));

    // A deliberate selection still commits even when a new copy has not been polled.
    toggleClipboard();
    clipMoveSelection(1);
    assert(clip.selected == 1);
    uint64_t chosen = clipSelectedID();
    setPrivateText(testPBRef, "unpolled");
    clipHandleKey(kVK_Return, 0, NO);
    assert(!clip.captureBusy);
    awaitCopy();
    assert(!clip.visible && clip.items[0].id == chosen);
    id got = ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text"));
    assert(ONE(BOOL, got, "isEqualToString:", id, STR(clip.items[0].text)));

    // Capture into a full history with the oldest row explicitly selected.
    enum { Rows, Images, Bytes, NoVictim };
    for (int limit = Rows; limit <= NoVictim; limit++) {
        clearHistory();
        int count = limit == Rows ? ClipMax : limit == Images ? ClipMaxImages : 8;
        for (int i = 0; i < count; i++) {
            char label[32];
            snprintf(label, sizeof label, "old-%d", i);
            ClipItem item = limit == Images ? makeImageItem((unsigned char)(i + 1))
                                            : makeBigItem(label, limit == Rows ? 8 : ClipMaxPayloadBytes,
                                                          limit == NoVictim && i > 0);
            clipInsertItem(&item, 0);
        }
        clipResetBaseline();
        toggleClipboard();
        clipMoveSelection(count - 1);
        uint64_t selected = clipSelectedID(), newest = clip.items[0].id;
        if (limit == Images) {
            id png = makePNGData(16, 16);
            MSG(long, testPBRef, "clearContents");
            assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), png,
                                                             STR("public.png")));
            MSG(void, png, "release");
        } else {
            setPrivateText(testPBRef, "incoming");
        }
        clipScheduleCaptureIfChanged();
        assert(clip.captureBusy);
        dispatch_sync(clip.worker, ^{
                      });
        pump(0.05);
        CHECK_CLIP(clip.count == count && clipSelectedID() == selected);
        CHECK_CLIP(!clip.items[clip.filtered[clip.selected]].pinned);
        CHECK_CLIP((clip.items[0].id == newest) == (limit == NoVictim));
        clipClosePanel(false);
    }
    clip.paused = true;
}

static void testPanelIsolation(void) {
    clearHistory();
    ClipItem a = makeTextItem("first", ClipKindText, "Notes");
    ClipItem b = makeTextItem("second", ClipKindText, "Notes");
    clipInsertItem(&a, 0);
    clipInsertItem(&b, 0);
    strlcpy(clip.query, "Notes", sizeof clip.query);
    clipRebuildFilter(0);
    clip.selected = 1;
    uint64_t selected = clipSelectedID();
    ClipItem duplicate = makeTextItem("first", ClipKindText, "Mail");
    clipInsertItem(&duplicate, selected);
    clipRebuildFilter(selected);
    CHECK_CLIP(clip.filteredCount == 2 && clipSelectedID() == selected);

    for (int cmd = 0; cmd <= 1; cmd++) {
        toggleClipboard();
        clipMoveSelection(1);
        uint64_t previewID = clipSelectedID();
        assert(clipHandleKey(kVK_Tab, 0, NO) && clip.preview);
        long cc = MSG(long, testPBRef, "changeCount");
        CHECK_CLIP(!clipHandleKey(kVK_ANSI_1, cmd ? 1UL << 20 : 0, NO));
        awaitCopy();
        CHECK_CLIP(clip.visible && clip.preview && clipSelectedID() == previewID);
        CHECK_CLIP(MSG(long, testPBRef, "changeCount") == cc);
        clipClosePanel(false);
    }

    id other = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectMake(50, 50, 180, 80), 1UL, 2UL, NO);
    ONE(void, other, "setReleasedWhenClosed:", BOOL, NO);
    // Drive AppKit key notifications directly without relying on desktop activation.
    ONE(void, other, "orderFront:", id, NULL);
    toggleClipboard();
    assert(clip.visible);
    uint64_t opening = clip.openGen;
    id down = keyEvent(clip.panel, kVK_DownArrow, "", 0, NO);
    assert(clipMonitorKey(down, opening, other) == down && clip.selected == 0);
    assert(!clipMonitorKey(down, opening, clip.panel) && clip.selected == 1);
    id del = keyEvent(other, kVK_Delete, "", 0, NO);
    assert(GET(del, "window") == other);
    CHECK_CLIP(clipMonitorKey(del, opening, clip.panel) == del && clip.count == 2);
    id center = GET(CLS("NSNotificationCenter"), "defaultCenter");
    SEL post = sel_registerName("postNotificationName:object:");
    ((void (*)(id, SEL, id, id))objc_msgSend)(center, post, NSWindowDidResignKeyNotification, other);
    assert(clip.visible);
    ((void (*)(id, SEL, id, id))objc_msgSend)(center, post, NSWindowDidResignKeyNotification, clip.panel);
    CHECK_CLIP(!clip.visible && !clip.keyMonitor && !clip.suspendedKeys && !clip.resignKeyObserver);
    clipClosePanel(false);
    MSG(void, other, "close");
    MSG(void, other, "release");

    // Keep a matching row available so Return would otherwise trigger a paste.
    ClipItem candidate = makeTextItem("にほん", ClipKindText, "Notes");
    clipInsertItem(&candidate, 0);
    toggleClipboard();
    pump(0.05);
    id editor = GET(clip.searchField, "currentEditor");
    assert(editor);
    ((void (*)(id, SEL, id, CFRange, CFRange))objc_msgSend)(
        editor, sel_registerName("setMarkedText:selectedRange:replacementRange:"), STR("に"), CFRangeMake(1, 0),
        CFRangeMake(0, 0));
    assert(MSG(BOOL, editor, "hasMarkedText") && clip.filteredCount > 0);
    long before = MSG(long, testPBRef, "changeCount");
    unsigned short keys[] = {kVK_DownArrow, kVK_UpArrow, kVK_Delete, kVK_Tab, kVK_Return, kVK_Escape};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        id event = keyEvent(clip.panel, keys[i], "", 0, NO);
        CHECK_CLIP(clipMonitorKey(event, clip.openGen, clip.panel) == event);
    }
    CHECK_CLIP(clip.visible && !clip.copyBusy && !clip.preview && clip.count == 3);
    if (clip.visible) {
        MSG(void, editor, "unmarkText");
        assert(!MSG(BOOL, editor, "hasMarkedText"));
        id escape = keyEvent(clip.panel, kVK_Escape, "", 0, NO);
        assert(!clipMonitorKey(escape, clip.openGen, clip.panel) && !clip.visible);
    }
    awaitCopy();
    assert(MSG(long, testPBRef, "changeCount") == before);
}

static void clipFixtureQuery(const char *query) {
    ONE(void, clip.searchField, "setStringValue:", id, STR(query));
    clipSearchChanged(NULL, NULL, NULL);
}

static void clickFirstResult(double x) {
    CGPoint pt = CGPointMake(x, CGRectGetMaxY(rect(clip.listView, "frame")) - 4 - ClipRowH / 2);
    id click =
        ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:"
                             "clickCount:pressure:"),
            1UL, pt, 0UL, 0.0, MSG(long, clip.panel, "windowNumber"), NULL, 2L, 1L, 1.0f);
    ONE(void, clip.listView, "mouseDown:", id, click);
}

static void testClipFilters(void) {
    clearHistory();
    clip.paused = true;
    ClipItem image = makeImageItem(7);
    clipInsertItem(&image, 0);
    ClipItem link = makeTextItem("https://example.org", ClipKindURL, "Safari");
    clipInsertItem(&link, 0);
    const char *code = "int main(void) {\n\treturn 0;\n}";
    ClipItem text = makeTextItem(code, ClipKindText, "Code Editor");
    text.appIcon = MSG(id, indicatorImage(), "retain");
    clipInsertItem(&text, 0);
    toggleClipboard();
    clickFirstResult(CGRectGetMidX(clipTagRect(0)));
    assert(clip.filteredCount == 1 && clip.filterCount == 1 && !clip.copyBusy);
    CGRect field = rect(clip.searchField, "frame");
    assert(field.size.height == ceil(MSG(CGSize, clip.searchField, "intrinsicContentSize").height));
    assert(CGRectGetMidY(field) == CGRectGetMidY(rect(clip.chips[0], "frame")));
    clickFirstResult(26);
    assert(clip.filterCount == 2 && !strcmp(clip.source, "Code Editor"));
    uint64_t chosen = clipSelectedID();
    ClipItem duplicate = makeTextItem(code, ClipKindText, "Another Editor");
    clipInsertItem(&duplicate, chosen);
    clipRebuildFilter(chosen);
    assert(clipSelectedID() == chosen && !strcmp(clip.items[clip.filtered[0]].appName, "Code Editor"));
    clipToggleMark();
    uint64_t first = clipSelectedID();
    clipItemAction(NULL, NULL, ONE(id, clipActionsMenu(), "itemAtIndex:", long, 1));
    clipFixtureQuery("pin: return");
    assert(clip.filterCount == 3 && clip.filteredCount == 1 && !strcmp(clip.query, "return"));
    clipHandleKey(kVK_Tab, 0, false);
    id view = GET(clip.previewScroll, "documentView");
    assert(ONE(BOOL, GET(view, "string"), "isEqualToString:", id, STR(code)));
    clipHandleKey(kVK_Escape, 0, false);
    assert(clipSelectedID() == first && !strcmp(clip.query, "return") && GET(clip.searchField, "currentEditor"));
    clipTogglePin();
    assert(!clip.filteredCount && clip.marked == 1);
    clipFixtureQuery("");
    clipHandleKey(kVK_Delete, 0, false);
    assert(!clip.pinnedOnly && clip.filterCount == 2 && clip.count == 3);
    clipFilterAction(NULL, NULL, clip.chips[0]);
    assert(clip.filterCount == 1 && !clip.typeFilter);
    clipHandleKey(kVK_Delete, 0, false);
    clipFixtureQuery("url:absent");
    assert(!clip.filteredCount && MSG(BOOL, clip.moreButton, "isHidden"));
    assert(ONE(BOOL, GET(clip.hintLabel, "stringValue"), "isEqualToString:", id, STR("Esc Clear Search")));
    clipHandleKey(kVK_Escape, 0, false);
    assert(clip.visible && clip.filteredCount == 3 && !clip.filterCount && !clip.query[0] && clip.marked == 1);
    clipFixtureQuery("app:Code");
    assert(clip.filteredCount == 1);
    clipFixtureQuery("app:\"Code Editor\" txt: main");
    assert(clip.filteredCount == 1 && clipSelectedID() == first);
    clipFixtureQuery("");
    while (clip.filterCount)
        clipFilterAction(NULL, NULL, NULL);
    id staleDelete = ONE(id, clipActionsMenu(), "itemAtIndex:", long, 4);
    clipFixtureQuery("url:example");
    clipItemAction(NULL, NULL, staleDelete);
    assert(clip.count == 3);
    assert(clip.filteredCount == 1 && clip.items[clip.filtered[0]].kind == ClipKindURL);
    clipToggleMark();
    clipFixtureQuery("img:");
    assert(clip.filteredCount == 1 && clip.items[clip.filtered[0]].kind == ClipKindImage);
    assert(clip.marked == 2 && clip.marks[0] == first && clipMarkedRow(1) == 1);
    clipClosePanel(false);
    clearHistory();
}

static void testClipRanges(void) {
    clearHistory();
    clip.paused = true;
    for (int i = 0; i < 10; i++) {
        char label[16];
        snprintf(label, sizeof label, "row %d", i);
        ClipItem item = makeTextItem(label, ClipKindText, "Fixture");
        clipInsertItem(&item, 0);
    }
    toggleClipboard();
    assert(clip.scroller && !MSG(BOOL, clip.scroller, "isHidden"));
    ONE(void, clip.scroller, "setDoubleValue:", double, 1.0);
    clipScrollerChanged(clip.listView, NULL, clip.scroller);
    assert(clip.scrollOffset == 2 && clip.selected == 2 && !clip.marked);
    clipHandleKey(kVK_Tab, 0, false);
    clipHandleKey(kVK_UpArrow, 0, false);
    clipHandleKey(kVK_Tab, 0, false);
    assert(clip.scrollOffset == 2 && clip.selected == 2 && GET(clip.searchField, "currentEditor"));
    CGEventRef wheel = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, 3);
    assert(wheel);
    id event = ONE(id, CLS("NSEvent"), "eventWithCGEvent:", CGEventRef, wheel);
    ONE(void, clip.listView, "scrollWheel:", id, event);
    CFRelease(wheel);
    assert(clip.scrollOffset == 0 && clip.selected == 2);
    clipHandleKey(kVK_Tab, 0, false);
    assert(MSG(BOOL, clip.scroller, "isHidden"));
    clipScrollTo(2);
    assert(!clip.scrollOffset);
    clipHandleKey(kVK_Tab, 0, false);
    assert(!MSG(BOOL, clip.scroller, "isHidden"));
    clipSelectRow(0, false);
    assert(!clip.scrollOffset && MSG(double, clip.scroller, "doubleValue") == 0);
    unsigned long shift = 1UL << 17;
    clipHandleKey(kVK_Return, shift, false);
    clipHandleKey(kVK_Return, shift, true);
    assert(clip.marked == 1 && clip.visible);
    clipMoveSelection(3);
    clipHandleKey(kVK_UpArrow, shift, false);
    clipHandleKey(kVK_UpArrow, shift, true);
    assert(clip.marked == 4 && clipMarkedRow(0) == 0 && clipMarkedRow(1) == 3 && clipMarkedRow(3) == 1);
    clipHandleKey(kVK_DownArrow, shift, false);
    assert(clip.marked == 3 && clipMarkedRow(2) == 2);
    for (int i = 0; i < 9; i++)
        clipHandleKey(kVK_DownArrow, shift, true);
    assert(MSG(double, clip.scroller, "doubleValue") == 1);
    assert(clip.selected == 9 && clip.scrollOffset == 2 && clip.marked == 8 && clipMarkedRow(7) == 9);
    clipHandleKey(kVK_Tab, 0, false);
    assert(clip.combined && !MSG(BOOL, clip.backButton, "isHidden"));
    ONE(void, clip.backButton, "performClick:", id, NULL);
    assert(!clip.preview && clip.selected == 9 && clip.scrollOffset == 2 && clip.marked == 8);
    clipHandleKey(kVK_Escape, 0, false);
    clipMoveSelection(-9);
    CGRect list = rect(clip.listView, "frame");
    CGPoint pt = CGPointMake(100, CGRectGetMaxY(list) - 4 - 2.5 * ClipRowH);
    id click =
        ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:"
                             "clickCount:pressure:"),
            1UL, pt, shift, 0.0, MSG(long, clip.panel, "windowNumber"), NULL, 2L, 1L, 1.0f);
    ONE(void, clip.listView, "mouseDown:", id, click);
    assert(clip.visible && clip.marked == 3 && clipMarkedRow(2) == 2 && !clip.copyBusy);
    ONE(void, clip.searchField, "setStringValue:", id, STR("row 0"));
    clipSearchChanged(NULL, NULL, NULL);
    clipHandleKey(kVK_DownArrow, shift, false);
    assert(MSG(BOOL, clip.scroller, "isHidden"));
    assert(clip.marked == 4 && clipMarkedRow(3) == 9);
    clipClosePanel(false);
    clearHistory();
}

static id expectedPNG[ClipMaxPasteImages];
static void checkImagePaste(void) {
    id items = GET(testPBRef, "pasteboardItems");
    assert(MSG(long, items, "count") == 1 && stubPasteCount < ClipMaxPasteImages);
    id data = ONE(id, GET(items, "firstObject"), "dataForType:", id, STR("public.png"));
    assert(ONE(BOOL, data, "isEqualToData:", id, expectedPNG[stubPasteCount]));
    stubPasteCount++;
}

static void testImageSequence(void) {
    clearHistory();
    for (int i = 0; i <= ClipMaxPasteImages; i++) {
        id data = makePNGData(32 + i, 16);
        MSG(long, testPBRef, "clearContents");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), data,
                                                         STR("public.png")));
        ClipItem image = {0};
        assert(clipBuildItemFromPB(testPBRef, MSG(long, testPBRef, "changeCount"), "Fixture", NULL, &image));
        clipInsertItem(&image, 0);
        if (i)
            expectedPNG[ClipMaxPasteImages - i] = data;
        else
            MSG(void, data, "release");
    }
    toggleClipboard();
    clipSelectRow(ClipMaxPasteImages, true);
    long before = MSG(long, testPBRef, "changeCount");
    clipCommitSelection(true);
    awaitCopy();
    assert(clip.visible && !clip.imagePastePID && MSG(long, testPBRef, "changeCount") == before);
    clipSelectRow(ClipMaxPasteImages - 1, true);
    assert(clip.marked == ClipMaxPasteImages);
    // Fail a later write, with and without a competing copy during the failed write.
    id templates = clipGroupObjects();
    backing = testPBRef;
    testPBRef = GET(CLS("OrbitTestBoard"), "new");
    ClipPaste job = {GET(CLS("NSRunningApplication"), "currentApplication"), testPBRef, templates, clip.pasteGen};
    for (raceStage = 0; raceStage <= 2; raceStage += 2) {
        MSG(long, backing, "clearContents");
        assert(ONE(BOOL, backing, "writeObjects:", id, clipImageWrite(templates, 0)));
        long generation = MSG(long, backing, "changeCount");
        writes = 0;
        assert(!clipAdvanceImage(job, 1, &generation));
        assert(writes == (raceStage ? 1 : 2));
        if (raceStage) {
            id text = ONE(id, backing, "stringForType:", id, STR("public.utf8-plain-text"));
            assert(ONE(BOOL, text, "isEqualToString:", id, STR("new")));
        } else {
            id bytes = ONE(id, backing, "dataForType:", id, STR("public.png"));
            assert(ONE(BOOL, bytes, "isEqualToData:", id, expectedPNG[0]));
        }
    }
    MSG(void, templates, "release");
    MSG(void, testPBRef, "release");
    testPBRef = backing;
    if (clip.prevApp)
        MSG(void, clip.prevApp, "release");
    clip.prevApp = MSG(id, job.app, "retain");
    stubPasteCount = 0;
    clip.pasteFn = checkImagePaste;
    clipCommitSelection(true);
    awaitCopy();
    assert(!clip.visible && clip.imagePastePID == getpid());
    clearHistory(); // Pending paste owns the sequence independently of history.
    for (int i = 0; clip.imagePastePID && i < 160; i++)
        pump(.05);
    if (clip.imagePastePID || stubPasteCount != ClipMaxPasteImages) {
        id front = GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication");
        fprintf(stderr,
                "Image sequence completed %d/%d, pending pid %d, fixture frontmost %d, pasteboard generation %ld "
                "expected %ld\n",
                stubPasteCount, ClipMaxPasteImages, clip.imagePastePID,
                MSG(pid_t, front, "processIdentifier") == getpid(), MSG(long, testPBRef, "changeCount"),
                clip.selfChangeCount);
    }
    assert(!clip.imagePastePID && stubPasteCount == ClipMaxPasteImages);
    clip.pasteFn = stubPaste;
    for (int i = 0; i < ClipMaxPasteImages; i++) {
        MSG(void, expectedPNG[i], "release");
        expectedPNG[i] = NULL;
    }
}

static void testPasteTogether(void) {
    clearHistory();
    clip.paused = true;
    ClipItem a = makeTextItem("first😀", ClipKindText, "Fixture");
    ClipItem b = makeTextItem("second", ClipKindRTF, "Fixture");
    clipInsertItem(&a, 0);
    clipInsertItem(&b, 0);
    toggleClipboard();
    clipHandleKey(kVK_DownArrow, 0, false);
    clipHandleKey(kVK_Return, 1UL << 20, false);
    assert(clip.marked == 1 && !MSG(BOOL, clip.groupBar, "isHidden"));
    assert(!MSG(BOOL, clip.separatorBar, "isHidden"));
    assert(clipProtected(&clip.items[1], 0));
    ONE(void, clip.searchField, "setStringValue:", id, STR("second"));
    clipSearchChanged(NULL, NULL, NULL);
    clipHandleKey(kVK_Return, 1UL << 20, false);
    assert(clip.marked == 2 && clipMarkedRow(0) == 1 && clipMarkedRow(1) == 0);
    ONE(void, clip.customField, "setStringValue:", id, STR(" → "));
    clipFixtureQuery("txt:second");
    uint64_t selected = clipSelectedID();
    clipHandleKey(kVK_Tab, 0, false);
    assert(clip.combined && clip.filterCount == 1 && clip.filteredCount == 1);
    assert(ONE(BOOL, GET(clip.clearButton, "title"), "isEqualToString:", id, STR("Copy")));
    id preview = GET(clip.previewScroll, "documentView");
    const char *expected[] = {"first😀\nsecond",   "first😀 second", "first😀, second",
                              "first😀\n\nsecond", "first😀second",  "first😀 → second"};
    for (int i = 0; i <= ClipCustomSeparator; i++) {
        ONE(void, clip.separatorBar, "selectItemAtIndex:", long, i);
        clipGroupAction(NULL, NULL, clip.separatorBar);
        assert(clip.separatorIndex == i);
        id objects = clipGroupObjects();
        id text = ONE(id, GET(objects, "firstObject"), "stringForType:", id, STR("public.utf8-plain-text"));
        assert(ONE(BOOL, text, "isEqualToString:", id, STR(expected[i])));
        assert(ONE(BOOL, GET(preview, "string"), "isEqualToString:", id, text));
        MSG(void, objects, "release");
    }
    id note = ((id (*)(id, SEL, id, id, id))objc_msgSend)(
        (id)CLS("NSNotification"), sel_registerName("notificationWithName:object:userInfo:"),
        STR("NSControlTextDidChangeNotification"), clip.customField, NULL);
    ONE(void, clip.customField, "setStringValue:", id, STR(" / "));
    clipSearchChanged(NULL, NULL, note);
    assert(ONE(BOOL, GET(preview, "string"), "isEqualToString:", id, STR("first😀 / second")));
    ONE(void, clip.customField, "setStringValue:", id, STR(" → "));
    clipSearchChanged(NULL, NULL, note);
    clipHandleKey(kVK_Tab, 0, false);
    assert(!clip.preview && clipSelectedID() == selected && clip.filterCount == 1 && !strcmp(clip.query, "second"));
    assert(clip.marked == 2 && GET(clip.searchField, "currentEditor"));
    setPrivateText(testPBRef, "untouched");
    long before = MSG(long, testPBRef, "changeCount");
    clipCommitSelection(false);
    assert(clip.copyBusy);
    clipToggleMark();
    awaitCopy();
    assert(clip.visible && MSG(long, testPBRef, "changeCount") == before);
    clipToggleMark();
    ONE(void, clip.searchField, "setStringValue:", id, STR("missing"));
    clipSearchChanged(NULL, NULL, NULL);
    assert(!clip.filteredCount);
    clipHandleKey(kVK_Tab, 0, false);
    assert(clip.combined && ONE(BOOL, GET(preview, "string"), "isEqualToString:", id, STR(expected[5])));
    clipHandleKey(kVK_Escape, 0, false);
    assert(!clip.preview && !clip.filteredCount && clip.marked == 2);
    clipHandleKey(kVK_Tab, 0, false);
    ONE(void, clip.clearButton, "performClick:", id, NULL);
    awaitCopy();
    id result = ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text"));
    assert(!clip.visible && !clip.marked && ONE(BOOL, result, "isEqualToString:", id, STR("first😀 → second")));

    toggleClipboard();
    assert(MSG(BOOL, clip.groupBar, "isHidden") && !clip.separatorIndex);
    clipToggleMark();
    clipHandleKey(kVK_Escape, 0, false);
    assert(clip.visible && !clip.marked);
    for (int i = 0; i < 2; i++) {
        ClipItem file = makeTextItem(i ? "file:///tmp/B" : "file:///tmp/A", ClipKindFile, "Finder");
        free(file.snaps[0].formats[0].type);
        file.snaps[0].formats[0].type = strdup("public.file-url");
        clipInsertItem(&file, 0);
        clipRebuildFilter(0);
        clipToggleMark();
    }
    assert(MSG(BOOL, clip.separatorBar, "isHidden"));
    clip.selected = 2;
    clipToggleMark();
    before = MSG(long, testPBRef, "changeCount");
    clipCommitSelection(false);
    awaitCopy();
    assert(clip.visible && MSG(long, testPBRef, "changeCount") == before);
    clipToggleMark();
    if (clip.prevApp)
        MSG(void, clip.prevApp, "release");
    clip.prevApp = MSG(id, GET(CLS("NSRunningApplication"), "currentApplication"), "retain");
    stubPasteCount = 0;
    clipHandleKey(kVK_Return, 0, false);
    awaitCopy();
    pump(0.08);
    assert(!clip.visible && stubPasteCount == 1);
    id items = GET(testPBRef, "pasteboardItems");
    assert(MSG(long, items, "count") == 2);
    id url = ONE(id, GET(items, "firstObject"), "stringForType:", id, STR("public.file-url"));
    assert(ONE(BOOL, url, "isEqualToString:", id, STR("file:///tmp/A")));
    clearHistory();
    id png[3];
    for (int i = 0; i < 3; i++) {
        png[i] = makePNGData(12 + i, 8);
        MSG(long, testPBRef, "clearContents");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), png[i],
                                                         STR("public.png")));
        ClipItem image = {0};
        assert(clipBuildItemFromPB(testPBRef, MSG(long, testPBRef, "changeCount"), "Fixture", NULL, &image));
        clipInsertItem(&image, 0);
    }
    toggleClipboard();
    clipSelectSeparator(ClipCustomSeparator);
    clipSelectRow(2, true);
    clipHandleKey(kVK_ANSI_C, 1UL << 20, false);
    awaitCopy();
    items = GET(testPBRef, "pasteboardItems");
    assert(!clip.visible && MSG(long, items, "count") == 3);
    assert(MSG(BOOL, clip.separatorBar, "isHidden") && MSG(BOOL, clip.customField, "isHidden"));
    for (int i = 0; i < 3; i++) {
        id item = ONE(id, items, "objectAtIndex:", unsigned long, i);
        id data = ONE(id, item, "dataForType:", id, STR("public.png"));
        assert(ONE(BOOL, data, "isEqualToData:", id, png[2 - i]));
        expectedPNG[i] = png[2 - i];
    }
    clip.pasteFn = checkImagePaste;
    for (int run = 0; run < 3; run++) {
        toggleClipboard();
        clipSelectRow(2, true);
        if (clip.prevApp)
            MSG(void, clip.prevApp, "release");
        clip.prevApp = MSG(id, GET(CLS("NSRunningApplication"), "currentApplication"), "retain");
        stubPasteCount = 0;
        clipHandleKey(kVK_Return, 0, false);
        awaitCopy();
        pump(.1);
        assert(stubPasteCount == 1);
        if (run == 1)
            setPrivateText(testPBRef, "external");
        clipAppActivated(getpid());
        assert(clip.imagePastePID == getpid());
        if (run == 2) {
            clipAppActivated(getpid() + 1);
            clipAppActivated(getpid());
        }
        pump(.65);
        assert(!clip.imagePastePID);
        assert(stubPasteCount == (run ? 1 : 3));
        if (run == 1) {
            id saved = ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text"));
            assert(ONE(BOOL, saved, "isEqualToString:", id, STR("external")));
        }
    }
    clip.pasteFn = stubPaste;
    for (int i = 0; i < 3; i++) {
        MSG(void, expectedPNG[i], "release");
        expectedPNG[i] = NULL;
    }
    clearHistory();
    puts("PASS: paste together");
}

static void testInteractivePanel(void) {
    assert(load("tests/fixtures/example.toml", &cfg));
    assert(bindMode(&cfg, "main"));

    testPBRef = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    assert(testPBRef);
    clip.pasteboardFn = getTestPB;
    clip.pasteFn = stubPaste;
    stubPasteCount = 0;
    clip.paused = true; // Never read user's live pasteboard during test.
    clearHistory();
    ClipItem t1 = makeTextItem("alpha dashboard", ClipKindText, "Terminal");
    ClipItem t2 = makeTextItem("https://github.com/orbit", ClipKindURL, "Chrome");
    ClipItem t3 = makeTextItem("beta notes", ClipKindRTF, "Notes");
    clipInsertItem(&t1, 0);
    clipInsertItem(&t2, 0);
    clipInsertItem(&t3, 0);

    // Open panel.
    toggleClipboard();
    pump(0.05);
    assert(clip.visible && clip.panel && clip.searchField);

    // CRITICAL: Borderless nonactivating NSPanel must allow becoming key window for search!
    BOOL canKey = MSG(BOOL, clip.panel, "canBecomeKeyWindow");
    if (!canKey) {
        fprintf(stderr, "FAIL: clip.panel.canBecomeKeyWindow == NO (search cannot receive typing!)\n");
        abort();
    }
    BOOL isEditable = MSG(BOOL, clip.searchField, "isEditable");
    assert(isEditable);
    id fr = GET(clip.panel, "firstResponder");
    if (!fr || (fr != clip.searchField && !ONE(BOOL, fr, "isKindOfClass:", Class, CLS("NSTextView")))) {
        fprintf(stderr, "FAIL: searchField is not firstResponder (got %p)\n", (void *)fr);
        abort();
    }

    // Real keyboard typing into searchField via panel sendEvent:!
    const char *word = "beta";
    for (size_t i = 0; i < strlen(word); i++) {
        char ch[2] = {word[i], '\0'};
        id ev = keyEvent(clip.panel, 0, ch, 0, NO);
        ONE(void, clip.panel, "sendEvent:", id, ev);
    }
    pump(0.02);
    assert(!strcmp(clip.query, "beta"));
    assert(clip.filteredCount == 1);
    assert(!strcmp(clip.items[clip.filtered[0]].text, "beta notes"));

    // Clear query via real field editor selection/backspace.
    id fr2 = GET(clip.panel, "firstResponder");
    assert(fr2 && ONE(BOOL, fr2, "isKindOfClass:", Class, CLS("NSTextView")));
    ONE(void, fr2, "setString:", id, STR(""));
    id info = ((id (*)(id, SEL, id, id))objc_msgSend)(
        (id)CLS("NSDictionary"), sel_registerName("dictionaryWithObject:forKey:"), fr2, STR("NSFieldEditor"));
    id note = ((id (*)(id, SEL, id, id, id))objc_msgSend)(
        (id)CLS("NSNotification"), sel_registerName("notificationWithName:object:userInfo:"),
        STR("NSControlTextDidChangeNotification"), clip.searchField, info);
    ONE(void, clip.target, "controlTextDidChange:", id, note);
    assert(clip.filteredCount == 3);

    // Shift+1 ('!') with empty search must NOT consume or trigger direct paste!
    assert(!clipHandleKey(kVK_ANSI_1, 1UL << 17 /* Shift */, NO));
    assert(clip.visible);

    // Held Delete / Pin / Tab / Return / Copy repeats must be ignored.
    int countBefore = clip.count;
    assert(clipHandleKey(kVK_Delete, 0, YES));
    assert(clip.count == countBefore);
    assert(clipHandleKey(kVK_ANSI_P, 1UL << 20 /* Cmd */, YES));
    assert(!clip.items[clip.filtered[clip.selected]].pinned);
    assert(clipHandleKey(kVK_Tab, 0, YES));
    assert(!clip.preview);

    // Fresh Tab enters preview; clicking preview must NOT commit or close panel.
    assert(clipHandleKey(kVK_Tab, 0, NO));
    assert(clip.preview);
    id clickEv =
        ((id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, long, long, float))objc_msgSend)(
            (id)CLS("NSEvent"),
            sel_registerName("mouseEventWithType:location:modifierFlags:timestamp:windowNumber:context:eventNumber:"
                             "clickCount:pressure:"),
            1, CGPointMake(100, 100), 0UL, 0.0, MSG(long, clip.panel, "windowNumber"), NULL, 2L, 1L, 1.0f);
    ONE(void, clip.listView, "mouseDown:", id, clickEv);
    assert(clip.visible && clip.preview);

    // Fresh Escape exits preview first, second Escape closes panel cleanly.
    assert(clipHandleKey(kVK_Escape, 0, NO));
    assert(clip.visible && !clip.preview);
    assert(clipHandleKey(kVK_Escape, 0, NO));
    assert(!clip.visible);
    assert(countBefore == clip.count);

    // cmd-v binding conflict disables auto-paste and falls back to copy-only.
    int savedCfgCount = cfg.count;
    cfg.binds[cfg.count++] =
        (Binding){.mode = "main", .key = kVK_ANSI_V, .mods = cmdKey, .count = 1, .cmd = {"workspace 1"}};
    assert(clipHasCmdVBinding());
    managementDisabled = true;
    assert(bindMode(&cfg, "main") && !clipHasCmdVBinding());
    toggleClipboard();
    assert(clip.visible);
    clipClosePanel(false);
    assert(!clipHasCmdVBinding());
    managementDisabled = false;
    assert(bindMode(&cfg, "main") && clipHasCmdVBinding());
    toggleClipboard();
    pump(0.02);
    assert(clip.visible);
    clipMoveSelection(1);
    uint64_t chosen = clipSelectedID();
    long initial = MSG(long, testPBRef, "changeCount");
    CHECK_CLIP(!clipHandleKey(kVK_ANSI_1, (1UL << 20) | (1UL << 17), NO));
    CHECK_CLIP(!clipHandleKey(kVK_ANSI_1, (1UL << 20) | (1UL << 19), NO));
    CHECK_CLIP(clipHandleKey(kVK_ANSI_1, 0, YES));
    CHECK_CLIP(MSG(long, testPBRef, "changeCount") == initial);
    clipCommitSelection(true);
    awaitCopy();
    CHECK_CLIP(clipSelectedID() == chosen);
    testRollback();
    assert(clip.visible && stubPasteCount == 0); // stayed open with warning, did NOT post Cmd+V
    clipClosePanel(false);
    cfg.count = savedCfgCount;
    assert(!clipHasCmdVBinding());

    // Fresh Delete removes exactly 1 entry.
    toggleClipboard();
    pump(0.02);
    int beforeDel = clip.count;
    assert(clipHandleKey(kVK_Delete, 0, NO));
    assert(clip.count == beforeDel - 1);
    clipClosePanel(false);

    // Reopen in service mode and close — must NOT crash with __strlcpy_chk overlap!
    mode("service");
    toggleClipboard();
    pump(0.03);
    assert(clip.visible);
    clipClosePanel(false);
    assert(!clip.visible);
    assert(!strcmp(boundMode, "service"));

    // Repeated open/close + Light/Dark switch.
    for (int i = 0; i < 6; i++) {
        id name = STR(i % 2 ? "NSAppearanceNameAqua" : "NSAppearanceNameDarkAqua");
        ONE(void, clip.panel, "setAppearance:", id, ONE(id, CLS("NSAppearance"), "appearanceNamed:", id, name));
        toggleClipboard();
        pump(0.01);
        assert(clip.visible);
        MSG(void, clip.listView, "display");
        clipClosePanel(false);
        assert(!clip.visible);
    }

    // Resign active notification closes panel.
    toggleClipboard();
    pump(0.02);
    assert(clip.visible);
    ((void (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSNotificationCenter"), "defaultCenter"),
                                              sel_registerName("postNotificationName:object:"),
                                              NSApplicationDidResignActiveNotification, app);
    pump(0.02);
    assert(!clip.visible);

    setPrivateText(testPBRef, "fresh");
    long fresh = MSG(long, testPBRef, "changeCount");
    clip.paused = false;
    clip.lastChangeCount = fresh - 1;
    toggleClipboard();
    assert(clip.captureBusy);
    clipHandleKey(kVK_Return, 0, NO);
    CHECK_CLIP(clip.visible && MSG(long, testPBRef, "changeCount") == fresh);
    dispatch_sync(clip.worker, ^{
                  });
    pump(0.05);
    CHECK_CLIP(!strcmp(clip.items[0].text, "fresh"));
    clipClosePanel(false);
    setPrivateText(testPBRef, "stale");
    clipScheduleCaptureIfChanged();
    assert(clip.captureBusy);
    stopClipboard();
    dispatch_sync(clip.worker, ^{
                  });
    pump(0.05);
    CHECK_CLIP(strcmp(clip.items[0].text, "stale"));
    clip.paused = true;
    setPrivateText(testPBRef, "paused");
    clipScheduleCaptureIfChanged();
    assert(!clip.captureBusy);
    clip.paused = false;
    sessionLocked = true;
    clipScheduleCaptureIfChanged();
    assert(!clip.captureBusy);
    sessionLocked = false;
    clipResetBaseline();
    assert(clip.lastChangeCount == MSG(long, testPBRef, "changeCount"));
    clipScheduleCaptureIfChanged();
    assert(!clip.captureBusy);
    clip.paused = true;

    // Hold completion on the main queue while invalidating the original request.
    for (int action = 0; action < 5; action++) {
        setPrivateText(testPBRef, "keep");
        long cc = MSG(long, testPBRef, "changeCount");
        toggleClipboard();
        clipCommitSelection(true);
        assert(clip.copyBusy);
        dispatch_sync(clip.worker, ^{
                      });
        switch (action) {
        case 0:
            clipClosePanel(false);
            toggleClipboard();
            break;
        case 1:
            clipMoveSelection(1);
            break;
        case 2:
            stopClipboard();
            break;
        case 3:
            clipDeleteSelected();
            break;
        case 4:
            setPrivateText(testPBRef, "newer");
            cc = MSG(long, testPBRef, "changeCount");
            break;
        }
        awaitCopy();
        assert(clip.visible && MSG(long, testPBRef, "changeCount") == cc);
        clipClosePanel(false);
    }

    // Replacing the clipboard during the activation delay must cancel the paste.
    toggleClipboard();
    if (clip.prevApp)
        MSG(void, clip.prevApp, "release");
    clip.prevApp = MSG(id, GET(CLS("NSRunningApplication"), "currentApplication"), "retain");
    uint64_t pasteGeneration = clip.pasteGen;
    clipCommitSelection(true);
    awaitCopy();
    assert(!clip.visible && clip.pasteGen == pasteGeneration + 1);
    setPrivateText(testPBRef, "replacement");
    pump(0.08);
    assert(stubPasteCount == 0);

    // Restore service mode, then change the active binding before delayed dispatch.
    cfg.binds[cfg.count++] =
        (Binding){.mode = "main", .key = kVK_ANSI_V, .mods = cmdKey, .count = 1, .cmd = {"workspace 1"}};
    for (int conflict = 0; conflict <= 1; conflict++) {
        mode("service");
        toggleClipboard();
        if (clip.prevApp)
            MSG(void, clip.prevApp, "release");
        clip.prevApp = MSG(id, GET(CLS("NSRunningApplication"), "currentApplication"), "retain");
        assert(!clipHasCmdVBinding());
        stubPasteCount = 0;
        clipCommitSelection(true);
        awaitCopy();
        assert(!clip.visible);
        if (conflict)
            mode("main");
        assert(clipHasCmdVBinding() == conflict);
        pump(0.08);
        CHECK_CLIP(stubPasteCount == (conflict ? 0 : 1));
    }
    cfg.count--;
    mode("service");

    CGPoint caret = CGPointZero;
    CHECK_CLIP(clipCaretAnchor(CGRectMake(-90, 40, 0, 18), 900, &caret));
    CHECK_CLIP(caret.x == -90 && caret.y == 842);
    assert(clipCaretAnchor(CGRectMake(12, 3, 5, 6), 900, &caret));
    assert(!clipCaretAnchor(CGRectMake(12, 3, 0, 0), 900, &caret));
    assert(!clipCaretAnchor(CGRectMake(12, 3, -2, 6), 900, &caret));
    CHECK_CLIP(!clipCaretAnchor(CGRectMake(NAN, 3, 5, 6), 900, &caret));
    CHECK_CLIP(!clipCaretAnchor(CGRectMake(12, 3, INFINITY, 6), 900, &caret));

    testSelectionRaces();
    testPanelIsolation();
    testClipFilters();
    testClipRanges();
    testPasteTogether();
    testImageSequence();
    clearHistory();
    MSG(void, testPBRef, "releaseGlobally");
    testPBRef = NULL;
    clip.pasteboardFn = NULL;
    clip.pasteFn = NULL;
    puts("PASS: interactive panel");
}

static id makeImageData(size_t w, size_t h, CFStringRef type) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if (!ctx)
        return NULL;
    CGContextSetRGBFillColor(ctx, 0.2, 0.5, 0.9, 1.0);
    CGContextFillRect(ctx, CGRectMake(0, 0, (double)w, (double)h));
    CGImageRef cg = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    if (!cg)
        return NULL;
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef dst = CGImageDestinationCreateWithData(data, type, 1, NULL);
    if (dst) {
        CGImageDestinationAddImage(dst, cg, NULL);
        CGImageDestinationFinalize(dst);
        CFRelease(dst);
    }
    CGImageRelease(cg);
    return (id)data; // caller releases
}

static id makePNGData(size_t w, size_t h) { return makeImageData(w, h, CFSTR("public.png")); }

static void checkImageFormats(id pb) {
    const char *types[] = {"public.jpeg", "public.tiff", "com.compuserve.gif",  "com.microsoft.bmp",
                           "public.png",  "public.heic", "org.webmproject.webp"};
    assert(clipPriority("public.heic") == ClipImageData && clipPriority("org.webmproject.webp") == ClipImageData);
    for (size_t i = 0; i < sizeof types / sizeof *types; i++) {
        id type = STR(types[i]);
        // Lossless 64x32 solid RGB(17,34,51) WebP. ImageIO can read but not encode WebP.
        static const UInt8 webp[] = {0x52, 0x49, 0x46, 0x46, 0x24, 0x0,  0x0,  0x0,  0x57, 0x45, 0x42,
                                     0x50, 0x56, 0x50, 0x38, 0x4c, 0x17, 0x0,  0x0,  0x0,  0x2f, 0x3f,
                                     0xc0, 0x7,  0x0,  0x7,  0x50, 0x91, 0x46, 0x74, 0xa6, 0xff, 0x1,
                                     0x20, 0x21, 0xfc, 0x3f, 0xaf, 0x46, 0xf4, 0x3f, 0xf5, 0x1,  0x0};
        id bytes = !strcmp(types[i], "org.webmproject.webp") ? (id)CFDataCreate(NULL, webp, sizeof webp)
                                                             : makeImageData(64, 32, (CFStringRef)type);
        assert(bytes && MSG(unsigned long, bytes, "length"));
        id obj = GET(CLS("NSPasteboardItem"), "new");
        if (!i) {
            assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName("setString:forType:"),
                                                             STR("https://example.org"),
                                                             STR("public.utf8-plain-text")));
            assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName("setData:forType:"),
                                                             GET(CLS("NSData"), "data"), STR("public.png")));
        }
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(obj, sel_registerName("setData:forType:"), bytes, type));
        MSG(long, pb, "clearContents");
        assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, obj)));
        MSG(void, obj, "release");
        ClipItem image = {0};
        assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Fixture", NULL, &image));
        assert(image.kind == ClipKindImage && image.thumb && image.imageSize.width == 64);
        assert(clipSnapKind(image.snaps, NULL) == ClipImageData);
        id objects = clipBuildWriteObjects(&image);
        if (i >= 2 && strcmp(types[i], "public.png")) {
            assert(image.pngFallback && image.imageBytes > MSG(unsigned long, bytes, "length"));
            id fallback = ONE(id, GET(objects, "firstObject"), "dataForType:", id, STR("public.png"));
            CGSize size = CGSizeZero;
            id preview = clipDecodeThumbnail(fallback, &size);
            assert(preview && size.width == 64 && size.height == 32);
            MSG(void, preview, "release");
            id rollback = clipBuildWriteObjectsFromSnaps(image.snaps, image.snapCount);
            assert(!ONE(id, GET(rollback, "firstObject"), "dataForType:", id, STR("public.png")));
            MSG(void, rollback, "release");
        }
        if (!strcmp(types[i], "public.png") || !strcmp(types[i], "public.tiff"))
            assert(!image.pngFallback);
        clipFreeItem(&image);
        id original = ONE(id, GET(objects, "firstObject"), "dataForType:", id, type);
        assert(ONE(BOOL, original, "isEqualToData:", id, bytes));
        MSG(void, objects, "release");
        MSG(void, bytes, "release");
    }
}

static void checkLargeImage(id pb) {
    id data = makePNGData(32, 16);
    ONE(void, data, "setLength:", unsigned long, ClipMaxImageBytes);
    for (int i = 0; i < 2; i++) {
        MSG(long, pb, "clearContents");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setData:forType:"), data,
                                                         STR("public.png")));
        ClipItem image = {0};
        bool ok = clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Fixture", NULL, &image);
        if (!i) {
            assert(ok && image.imageBytes == ClipMaxImageBytes && image.snaps->formats->mapped);
            assert(ONE(BOOL, image.snaps->formats->data, "isEqualToData:", id, data));
            clipFreeItem(&image);
            ONE(void, data, "setLength:", unsigned long, ClipMaxImageBytes + 1);
        } else {
            assert(!ok && !image.snaps);
        }
    }
    MSG(void, data, "release");
}

static void testPrivatePasteboard(void) {
    id pb = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    assert(pb);

    checkImageFormats(pb);
    checkLargeImage(pb);

    // 1. Plain text round-trip.
    MSG(long, pb, "clearContents");
    id t1 = STR("hello world");
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), t1,
                                                     STR("public.utf8-plain-text")));
    ClipItem it = {0};
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Terminal", NULL, &it));
    assert(it.kind == ClipKindText && !strcmp(it.text, "hello world"));
    clipFreeItem(&it);

    // 2. Concealed item in multi-item pasteboard MUST be rejected.
    MSG(long, pb, "clearContents");
    id pbi1 = GET(CLS("NSPasteboardItem"), "new");
    id pbi2 = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pbi1, sel_registerName("setString:forType:"), STR("normal"),
                                              STR("public.utf8-plain-text"));
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(pbi2, sel_registerName("setString:forType:"), STR("s3cr3t"),
                                              STR("org.nspasteboard.ConcealedType"));
    id pair = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), (id[]){pbi1, pbi2}, 2UL);
    assert(ONE(BOOL, pb, "writeObjects:", id, pair));
    MSG(void, pbi1, "release");
    MSG(void, pbi2, "release");
    assert(!clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "1Password", NULL, &it));

    // 3. Transient & AutoGenerated MUST be rejected.
    const char *blocked[] = {"org.nspasteboard.TransientType", "org.nspasteboard.AutoGeneratedType"};
    for (int i = 0; i < 2; i++) {
        MSG(long, pb, "clearContents");
        id b = GET(CLS("NSPasteboardItem"), "new");
        ((BOOL (*)(id, SEL, id, id))objc_msgSend)(b, sel_registerName("setString:forType:"), STR("tmp"),
                                                  STR(blocked[i]));
        id arr = ONE(id, CLS("NSArray"), "arrayWithObject:", id, b);
        assert(ONE(BOOL, pb, "writeObjects:", id, arr));
        MSG(void, b, "release");
        assert(!clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "App", NULL, &it));
    }

    // 4. Browser link with public.html MUST classify as URL, not RTF.
    MSG(long, pb, "clearContents");
    id uItem = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(uItem, sel_registerName("setString:forType:"), STR("https://example.com"),
                                              STR("public.utf8-plain-text"));
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(uItem, sel_registerName("setString:forType:"),
                                              STR("<a href='https://example.com'>x</a>"), STR("public.html"));
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, uItem)));
    MSG(void, uItem, "release");
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Chrome", NULL, &it));
    assert(it.kind == ClipKindURL && !strcmp(it.text, "https://example.com"));
    clipFreeItem(&it);

    // 5. Same plain text with DIFFERENT RTF bytes MUST NOT dedup!
    clearHistory();
    ClipItem r1 = {0}, r2 = {0};
    const char *rtfA = "{\\rtf1\\ansi\\b hello}", *rtfB = "{\\rtf1\\ansi\\i hello}";
    MSG(long, pb, "clearContents");
    id ri = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setData:forType:"),
                                              ONE(id, STR(rtfA), "dataUsingEncoding:", unsigned long, 4),
                                              STR("public.rtf"));
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setString:forType:"), STR("hello"),
                                              STR("public.utf8-plain-text"));
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, ri)));
    MSG(void, ri, "release");
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Notes", NULL, &r1));
    assert(r1.kind == ClipKindRTF && r1.completeChangeCount);
    id originalTypes = GET(ONE(id, GET(pb, "pasteboardItems"), "objectAtIndex:", unsigned long, 0), "types");
    assert(ONE(BOOL, ONE(id, originalTypes, "objectAtIndex:", unsigned long, 0), "isEqual:", id, STR("public.rtf")));
    CHECK_CLIP(!strcmp(r1.snaps[0].formats[0].type, "public.rtf"));
    id replay = clipBuildWriteObjects(&r1);
    MSG(long, pb, "clearContents");
    assert(ONE(BOOL, pb, "writeObjects:", id, replay));
    id replayTypes = GET(ONE(id, GET(pb, "pasteboardItems"), "objectAtIndex:", unsigned long, 0), "types");
    CHECK_CLIP(ONE(BOOL, originalTypes, "isEqualToArray:", id, replayTypes));
    MSG(void, replay, "release");

    MSG(long, pb, "clearContents");
    ri = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setData:forType:"),
                                              ONE(id, STR(rtfB), "dataUsingEncoding:", unsigned long, 4),
                                              STR("public.rtf"));
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setString:forType:"), STR("hello"),
                                              STR("public.utf8-plain-text"));
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, ri)));
    MSG(void, ri, "release");
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Notes", NULL, &r2));
    assert(r2.kind == ClipKindRTF);
    clipInsertItem(&r1, 0);
    clipInsertItem(&r2, 0);
    assert(clip.count == 2);

    // 6. RTF where optional public.rtf exceeds 4 MiB downgrades accurately to TXT.
    size_t bigRtfLen = ClipMaxPayloadBytes + 1024;
    char *bigRtf = malloc(bigRtfLen);
    assert(bigRtf);
    memset(bigRtf, 'x', bigRtfLen);
    id bigRtfData = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
        (id)CLS("NSData"), sel_registerName("dataWithBytes:length:"), bigRtf, bigRtfLen);
    free(bigRtf);
    MSG(long, pb, "clearContents");
    ri = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setData:forType:"), bigRtfData, STR("public.rtf"));
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ri, sel_registerName("setString:forType:"), STR("plain fallback"),
                                              STR("public.utf8-plain-text"));
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, ri)));
    MSG(void, ri, "release");
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "TextEdit", NULL, &it));
    assert(it.kind == ClipKindText && !strcmp(it.text, "plain fallback"));
    assert(!it.completeChangeCount && it.snaps[0].formatCount == 1);
    assert(!strcmp(it.snaps[0].formats[0].type, "public.utf8-plain-text"));
    clipInsertItem(&it, 0);

    // A partial backup must never be reported as fully restored.
    backing = pb;
    testPBRef = GET(CLS("OrbitTestBoard"), "new");
    clip.pasteboardFn = getTestPB;
    raceStage = writes = 0;
    clipRebuildFilter(0);
    clipCommitSelection(false);
    assert(clip.copyBusy);
    awaitCopy();
    CHECK_CLIP(writes == 1);
    MSG(void, testPBRef, "release");
    testPBRef = NULL;
    clip.pasteboardFn = NULL;

    // 7. Custom format (OTHER) captures & preserves raw bytes, distinct payloads don't dedup.
    clearHistory();
    ClipItem o1 = {0}, o2 = {0};
    for (int i = 0; i < 2; i++) {
        MSG(long, pb, "clearContents");
        id ci = GET(CLS("NSPasteboardItem"), "new");
        unsigned char bytes[4] = {1, 2, 3, (unsigned char)i};
        id cd = ((id (*)(id, SEL, const void *, unsigned long))objc_msgSend)(
            (id)CLS("NSData"), sel_registerName("dataWithBytes:length:"), bytes, sizeof bytes);
        ((BOOL (*)(id, SEL, id, id))objc_msgSend)(ci, sel_registerName("setData:forType:"), cd,
                                                  STR("com.example.custom"));
        assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, ci)));
        MSG(void, ci, "release");
        assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "CustomApp", NULL, i ? &o2 : &o1));
    }
    assert(o1.kind == ClipKindOther && o2.kind == ClipKindOther);
    clipInsertItem(&o1, 0);
    clipInsertItem(&o2, 0);
    assert(clip.count == 2);

    // 8. Real single file (FILE), folder (DIR), and multi-item (MULTI).
    char absFile[PATH_MAX], absDir[PATH_MAX];
    assert(realpath("Makefile", absFile));
    assert(realpath("src", absDir));
    id fileURL = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(absFile));
    id dirURL = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(absDir));
    MSG(long, pb, "clearContents");
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, fileURL)));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, &it));
    assert(it.kind == ClipKindFile && !strcmp(it.text, "Makefile"));
    clipFreeItem(&it);

    MSG(long, pb, "clearContents");
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, dirURL)));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, &it));
    assert(it.kind == ClipKindDir && !strcmp(it.text, "src"));
    clipFreeItem(&it);

    MSG(long, pb, "clearContents");
    id both = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), (id[]){fileURL, dirURL}, 2UL);
    assert(ONE(BOOL, pb, "writeObjects:", id, both));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, &it));
    assert(it.kind == ClipKindMulti && strstr(it.text, "2 items:"));
    clipFreeItem(&it);

    // First URL plus its optional format fits exactly, leaving no space for URL two.
    id first = GET(CLS("NSPasteboardItem"), "new");
    id urlData = ONE(id, GET(fileURL, "absoluteString"), "dataUsingEncoding:", unsigned long, 4);
    id extra = ONE(id, CLS("NSMutableData"), "dataWithLength:", unsigned long,
                   ClipMaxPayloadBytes - MSG(unsigned long, urlData, "length"));
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(first, sel_registerName("setData:forType:"), urlData,
                                                     STR("public.file-url")));
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(first, sel_registerName("setData:forType:"), extra,
                                                     STR("com.orbit.extra")));
    id crowded = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), (id[]){first, dirURL}, 2UL);
    MSG(long, pb, "clearContents");
    assert(ONE(BOOL, pb, "writeObjects:", id, crowded));
    MSG(void, first, "release");
    bool recorded = clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, &it);
    CHECK_CLIP(recorded);
    if (recorded) {
        assert(it.kind == ClipKindMulti && it.snapCount == 2 && !it.completeChangeCount);
        assert(it.payloadBytes <= ClipMaxPayloadBytes && it.snaps[0].formatCount == 1);
        for (int i = 0; i < 2; i++) {
            ClipFormat *url = &it.snaps[i].formats[0];
            assert(!strcmp(url->type, "public.file-url"));
            id expectedURL = i ? dirURL : fileURL;
            id expectedData = ONE(id, GET(expectedURL, "absoluteString"), "dataUsingEncoding:", unsigned long, 4);
            assert(ONE(BOOL, url->data, "isEqualToData:", id, expectedData));
        }
        clipFreeItem(&it);
    }

    // Each item needs its own representation, even when one file determines the label.
    for (int reverse = 0; reverse < 2; reverse++) {
        id file = GET(CLS("NSPasteboardItem"), "new");
        id textItem = GET(CLS("NSPasteboardItem"), "new");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(file, sel_registerName("setData:forType:"), urlData,
                                                         STR("public.file-url")));
        if (!reverse)
            assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(file, sel_registerName("setData:forType:"), extra,
                                                             STR("com.orbit.extra")));
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(textItem, sel_registerName("setString:forType:"),
                                                         STR("separate text"), STR("public.utf8-plain-text")));
        id items[] = {reverse ? textItem : file, reverse ? file : textItem};
        id mixed = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
            (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), items, 2UL);
        MSG(long, pb, "clearContents");
        assert(ONE(BOOL, pb, "writeObjects:", id, mixed));
        MSG(void, file, "release");
        MSG(void, textItem, "release");
        long cc = MSG(long, pb, "changeCount");
        bool captured = clipBuildItemFromPB(pb, cc, "Fixture", NULL, &it);
        CHECK_CLIP(captured);
        if (!captured)
            continue;
        assert(it.snapCount == 2 && it.payloadBytes <= ClipMaxPayloadBytes);
        assert(it.completeChangeCount == (reverse ? cc : 0));
        id objects = clipBuildWriteObjects(&it);
        MSG(long, pb, "clearContents");
        assert(ONE(BOOL, pb, "writeObjects:", id, objects));
        MSG(void, objects, "release");
        id restored = GET(pb, "pasteboardItems");
        assert(MSG(unsigned long, restored, "count") == 2);
        id f = ONE(id, restored, "objectAtIndex:", unsigned long, reverse);
        id t = ONE(id, restored, "objectAtIndex:", unsigned long, 1 - reverse);
        assert(ONE(BOOL, ONE(id, f, "dataForType:", id, STR("public.file-url")), "isEqualToData:", id, urlData));
        assert(ONE(BOOL, ONE(id, t, "stringForType:", id, STR("public.utf8-plain-text")), "isEqual:", id,
                   STR("separate text")));
        clipFreeItem(&it);
    }

    char longPath[300] = "/tmp/";
    for (int i = 0; i < 63; i++)
        strlcat(longPath, "😀", sizeof longPath);
    id longURL = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(longPath));
    id paths = ((id (*)(id, SEL, const id *, unsigned long))objc_msgSend)(
        (id)CLS("NSArray"), sel_registerName("arrayWithObjects:count:"), (id[]){longURL, fileURL}, 2UL);
    MSG(long, pb, "clearContents");
    assert(ONE(BOOL, pb, "writeObjects:", id, paths));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, &it));
    CHECK_CLIP(STR(it.text) != NULL);
    clipFreeItem(&it);

    // 9. Multi-file dedup beyond 16 paths: 18 files differing only in #18 must NOT collide!
    clearHistory();
    ClipItem m1 = {0}, m2 = {0};
    for (int variant = 0; variant < 2; variant++) {
        id arr = GET(CLS("NSMutableArray"), "array");
        for (int i = 0; i < 18; i++) {
            char p[64];
            snprintf(p, sizeof p, "/tmp/orbit_fake_%d.txt", (i == 17 && variant == 1) ? 999 : i);
            ONE(void, arr, "addObject:", id, ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(p)));
        }
        MSG(long, pb, "clearContents");
        assert(ONE(BOOL, pb, "writeObjects:", id, arr));
        assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Finder", NULL, variant ? &m2 : &m1));
    }
    clipInsertItem(&m1, 0);
    clipInsertItem(&m2, 0);
    assert(clip.count == 2);

    // 10. Real PNG image + narrow 1000x1 strip thumbnail dims >= 1.
    id png = makePNGData(64, 32);
    assert(png);
    MSG(long, pb, "clearContents");
    id imgItem = GET(CLS("NSPasteboardItem"), "new");
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(imgItem, sel_registerName("setData:forType:"), png, STR("public.png"));
    assert(ONE(BOOL, pb, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, imgItem)));
    MSG(void, imgItem, "release");
    MSG(void, png, "release");
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "Preview", NULL, &it));
    assert(it.kind == ClipKindImage && it.hasImage && it.thumb);
    assert(it.imageSize.width == 64 && it.imageSize.height == 32);
    clipFreeItem(&it);

    id strip = makePNGData(1000, 1);
    assert(strip);
    CGSize ssz = CGSizeZero;
    id sthumb = clipDecodeThumbnail(strip, &ssz);
    MSG(void, strip, "release");
    assert(sthumb);
    CGSize tsz = MSG(CGSize, sthumb, "size");
    assert(tsz.width >= 1 && tsz.height >= 1);
    MSG(void, sthumb, "release");

    // 11. Stale changeCount (TOCTOU simulation) MUST reject capture.
    long staleCC = MSG(long, pb, "changeCount") - 1;
    assert(!clipBuildItemFromPB(pb, staleCC, "App", NULL, &it));

    // 12. > 4 MiB plain text MUST be rejected (no silent 64 KiB truncation).
    size_t bigTxtLen = ClipMaxPayloadBytes + 16;
    char *bigTxt = malloc(bigTxtLen + 1);
    assert(bigTxt);
    memset(bigTxt, 'A', bigTxtLen);
    bigTxt[bigTxtLen] = '\0';
    MSG(long, pb, "clearContents");
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), STR(bigTxt),
                                                     STR("public.utf8-plain-text")));
    free(bigTxt);
    assert(!clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "App", NULL, &it));

    // 13. Long text (100 KB > 64 KB preview, < 4 MB payload): preserves FULL bytes, NOT truncated!
    size_t midLen = 100 * 1024;
    char *midA = malloc(midLen + 1), *midB = malloc(midLen + 1);
    assert(midA && midB);
    memset(midA, 'Z', midLen);
    midA[midLen] = '\0';
    memset(midB, 'Z', midLen);
    midB[midLen] = '\0';
    midB[midLen - 1] = 'Y'; // differs ONLY after 64 KB!
    clearHistory();
    ClipItem l1 = {0}, l2 = {0};
    MSG(long, pb, "clearContents");
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), STR(midA),
                                                     STR("public.utf8-plain-text")));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "App", NULL, &l1));
    MSG(long, pb, "clearContents");
    assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(pb, sel_registerName("setString:forType:"), STR(midB),
                                                     STR("public.utf8-plain-text")));
    assert(clipBuildItemFromPB(pb, MSG(long, pb, "changeCount"), "App", NULL, &l2));
    free(midA);
    free(midB);
    clipInsertItem(&l1, 0);
    clipInsertItem(&l2, 0);
    assert(clip.count == 2); // MUST NOT collide!

    // 14. 50-emoji label redraw in listView (multibyte UTF-8 truncation at 159 bytes).
    clearHistory();
    char emojis[256] = {0};
    for (int i = 0; i < 50; i++)
        strlcat(emojis, "😀", sizeof emojis);
    ClipItem em = makeTextItem(emojis, ClipKindText, "EmojiApp");
    clipInsertItem(&em, 0);
    clipRebuildFilter(0);
    clipEnsurePanel();
    clipLayoutPanel();
    MSG(void, clip.listView, "display");

    // 15. Delete last item while in preview mode cleanly exits preview.
    clip.preview = true;
    clip.selected = 0;
    clipDeleteSelected();
    assert(clip.count == 0 && clip.filteredCount == 0 && !clip.preview);
    assert(ONE(BOOL, GET(clip.hintLabel, "stringValue"), "isEqualToString:", id, STR("Esc Close")));
    MSG(void, clip.listView, "display");

    // 16. Repeated writeObjects: restore into private pasteboard preserves all formats twice.
    ClipItem rt = makeTextItem("restore-twice", ClipKindText, "App");
    for (int pass = 0; pass < 2; pass++) {
        id objs = clipBuildWriteObjects(&rt);
        assert(objs);
        long cleared = MSG(long, pb, "clearContents");
        assert(ONE(BOOL, pb, "writeObjects:", id, objs));
        assert(MSG(long, pb, "changeCount") == cleared);
        MSG(void, objs, "release");
        id got = ONE(id, pb, "stringForType:", id, STR("public.utf8-plain-text"));
        assert(got && ONE(BOOL, got, "isEqualToString:", id, STR("restore-twice")));
    }
    clipFreeItem(&rt);

    MSG(void, pb, "releaseGlobally");
    clearHistory();
    puts("PASS: private pasteboard");
}

#include <mach/mach.h>
#include <sys/resource.h>

static void reportMemory(const char *stage) {
    task_vm_info_data_t vm;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    struct rusage usage;
    assert(task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vm, &count) == KERN_SUCCESS);
    assert(getrusage(RUSAGE_SELF, &usage) == 0);
    printf("%s payload=%.2f footprint=%.2f peakRSS=%.2f MiB\n", stage, clipTotalBytes() / 1048576.,
           vm.phys_footprint / 1048576., usage.ru_maxrss / 1048576.);
}

static int compareTime(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

typedef struct {
    double handler[100], completion[100], probe[100];
} CopyTimes;

static void timeCopy(CopyTimes *times, int i) {
    __block uint64_t probe = 0;
    uint64_t start = clock_gettime_nsec_np(CLOCK_MONOTONIC);
    dispatch_async(dispatch_get_main_queue(), ^{
      probe = clock_gettime_nsec_np(CLOCK_MONOTONIC);
    });
    clipCommitSelection(false);
    uint64_t returned = clock_gettime_nsec_np(CLOCK_MONOTONIC);
    awaitCopy();
    uint64_t done = clock_gettime_nsec_np(CLOCK_MONOTONIC);
    while (!probe)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
    if (i >= 0) {
        times->handler[i] = (returned - start) / 1e6;
        times->completion[i] = (done - start) / 1e6;
        times->probe[i] = (probe - start) / 1e6;
    }
    id got = ONE(id, testPBRef, "stringForType:", id, STR("public.utf8-plain-text"));
    assert(ONE(BOOL, got, "isEqualToString:", id, STR("selected")));
}

static void reportTimes(CopyTimes *times) {
    double *series[] = {times->handler, times->probe, times->completion};
    const char *labels[] = {"handler", "probe", "completion"};
    for (int i = 0; i < 3; i++) {
        double *t = series[i];
        qsort(t, 100, sizeof *t, compareTime);
        printf("%s p50/p95/p99 %.3f %.3f %.3f ms\n", labels[i], t[49], t[94], t[98]);
    }
}

static int providerCalls;
static void delayedData(id self, SEL cmd, id board, id item, id type) {
    (void)self;
    (void)cmd;
    (void)board;
    providerCalls++;
    usleep(20000);
    assert(
        ((BOOL (*)(id, SEL, id, id))objc_msgSend)(item, sel_registerName("setString:forType:"), STR("delayed"), type));
}

// A separate owner serves promised data on its own AppKit run loop.
static void serveDelayedProvider(void) {
    testPBRef = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    assert(testPBRef);
    puts(MSG(const char *, GET(testPBRef, "name"), "UTF8String"));
    fflush(stdout);
    Class c = objc_allocateClassPair(CLS("NSObject"), "OrbitDelayedProvider", 0);
    assert(class_addProtocol(c, objc_getProtocol("NSPasteboardItemDataProvider")));
    class_addMethod(c, sel_registerName("pasteboard:item:provideDataForType:"), (IMP)delayedData, "v@:@@@");
    objc_registerClassPair(c);
    id provider = GET((id)c, "new");
    while (getchar() == 1) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        id item = GET(CLS("NSPasteboardItem"), "new");
        id types = ONE(id, CLS("NSArray"), "arrayWithObject:", id, STR("com.orbit.lazy"));
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(item, sel_registerName("setDataProvider:forTypes:"), provider,
                                                         types));
        MSG(long, testPBRef, "clearContents");
        assert(ONE(BOOL, testPBRef, "writeObjects:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, item)));
        int before = providerCalls;
        putchar(1);
        fflush(stdout);
        uint64_t deadline = clock_gettime_nsec_np(CLOCK_MONOTONIC) + 3 * NSEC_PER_SEC;
        while (providerCalls == before) {
            assert(clock_gettime_nsec_np(CLOCK_MONOTONIC) < deadline);
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
        }
        assert(providerCalls == before + 1);
        MSG(void, item, "release");
        MSG(void, pool, "drain");
    }
    MSG(void, provider, "release");
    MSG(void, testPBRef, "releaseGlobally");
}

#include <sys/socket.h>
#include <sys/wait.h>

static void measureDelayedProvider(char *exe) {
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    posix_spawn_file_actions_t actions;
    assert(!posix_spawn_file_actions_init(&actions));
    assert(!posix_spawn_file_actions_addclose(&actions, pair[0]));
    assert(!posix_spawn_file_actions_adddup2(&actions, pair[1], STDIN_FILENO));
    assert(!posix_spawn_file_actions_adddup2(&actions, pair[1], STDOUT_FILENO));
    assert(!posix_spawn_file_actions_addclose(&actions, pair[1]));
    pid_t pid;
    assert(!posix_spawn(&pid, exe, &actions, NULL, (char *[]){exe, "--provider", NULL}, environ));
    posix_spawn_file_actions_destroy(&actions);
    close(pair[1]);
    FILE *reply = fdopen(pair[0], "r");
    char name[512];
    assert(reply && fgets(name, sizeof name, reply));
    name[strcspn(name, "\n")] = 0;
    id previous = testPBRef;
    testPBRef = ONE(id, CLS("NSPasteboard"), "pasteboardWithName:", id, STR(name));
    assert(testPBRef);
    CopyTimes times;
    for (int i = -5; i < 100; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        assert(write(pair[0], "\1", 1) == 1 && fgetc(reply) == 1);
        timeCopy(&times, i);
        MSG(void, pool, "drain");
    }
    testPBRef = previous;
    fclose(reply);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status));
    puts("20 ms provider");
    reportTimes(&times);
}

static void measureImageHistory(void) {
    clearHistory();
    double capture[300], insert[300];
    for (int i = 0; i < 300; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        id png = makePNGData(640 + i, 480);
        // Pad each real image to the same payload size to exercise same-size deduplication.
        ONE(void, png, "setLength:", unsigned long, 1024 * 1024);
        MSG(long, testPBRef, "clearContents");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), png,
                                                         STR("public.png")));
        MSG(void, png, "release");
        long cc = MSG(long, testPBRef, "changeCount");
        __block ClipItem image = {0};
        uint64_t start = clock_gettime_nsec_np(CLOCK_MONOTONIC);
        dispatch_sync(clipWorker(), ^{
          id inner = GET(CLS("NSAutoreleasePool"), "new");
          assert(clipBuildItemFromPB(testPBRef, cc, "Fixture", NULL, &image));
          MSG(void, inner, "drain");
        });
        uint64_t built = clock_gettime_nsec_np(CLOCK_MONOTONIC);
        clipInsertItem(&image, 0);
        capture[i] = (built - start) / 1e6;
        insert[i] = (clock_gettime_nsec_np(CLOCK_MONOTONIC) - built) / 1e6;
        assert(clip.count == (i < ClipMaxImages ? i + 1 : ClipMaxImages));
        assert(clip.items[0].imageSize.width == 640 + i);
        MSG(void, pool, "drain");
        if (i == 99 || i == 299)
            reportMemory(i == 99 ? "100 images" : "after 300 images");
    }
    assert(clip.items[99].imageSize.width == 840 && clipTotalBytes() == 100 * 1024 * 1024);
    uint64_t newest = clip.items[0].id;
    ClipItem duplicate = {0};
    assert(clipBuildItemFromPB(testPBRef, MSG(long, testPBRef, "changeCount"), "Fixture", NULL, &duplicate));
    clipInsertItem(&duplicate, 0);
    assert(clip.items[0].id == newest && clip.count == 100);
    qsort(capture, 300, sizeof *capture, compareTime);
    qsort(insert, 300, sizeof *insert, compareTime);
    printf("Image snapshot p50/p95/p99 %.3f %.3f %.3f ms\n", capture[149], capture[284], capture[296]);
    printf("History insert p50/p95/p99 %.3f %.3f %.3f ms\n", insert[149], insert[284], insert[296]);
    clearHistory();
    MSG(long, testPBRef, "clearContents");
    reportMemory("after image clear");
}

static void measureSearch(void) {
    for (int i = 0; i < ClipMax; i++) {
        char text[96];
        snprintf(text, sizeof text, "Project meeting notes and release checklist %d", i);
        clip.items[clip.count++] = makeTextItem(text, ClipKindText, "Notes");
    }
    double samples[100];
    const char *queries[] = {"meeting", "notes", "999", "missing", "checklist 2"};
    clock_t start = clock();
    for (int i = 0; i < 100; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        strlcpy(clip.query, queries[i % 5], sizeof clip.query);
        uint64_t begin = clock_gettime_nsec_np(CLOCK_MONOTONIC);
        clipRebuildFilter(0);
        samples[i] = (clock_gettime_nsec_np(CLOCK_MONOTONIC) - begin) / 1e6;
        MSG(void, pool, "drain");
    }
    double cpu = 1000. * (clock() - start) / CLOCKS_PER_SEC;
    qsort(samples, 100, sizeof *samples, compareTime);
    printf("%d rows 100 searches cpu=%.3f ms median=%.3f ms p95=%.3f ms ", ClipMax, cpu, samples[49], samples[94]);
    reportMemory("search");
    clearHistory();
}

static void measureClipboard(char *exe) {
    measureSearch();
    testPBRef = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    assert(testPBRef);
    clip.pasteboardFn = getTestPB;
    clip.paused = true;
    ClipItem item = makeTextItem("selected", ClipKindText, "Fixture");
    clipInsertItem(&item, 0);
    clipRebuildFilter(0);
    reportMemory("start");
    uint64_t chosen = clipSelectedID();
    size_t sizes[] = {64, 64, 3 * 1024 * 1024, 8 * 1024 * 1024};
    for (size_t k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        id data = ONE(id, CLS("NSMutableData"), "dataWithLength:", unsigned long, sizes[k]);
        memset(MSG(void *, data, "mutableBytes"), 42, sizes[k]);
        CopyTimes times;
        for (int i = -5; i < 100; i++) {
            id iteration = GET(CLS("NSAutoreleasePool"), "new");
            setPrivateText(testPBRef, "previous");
            assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), data,
                                                             STR("com.orbit.fixture")));
            if (k == 1 || k == 2) {
                ClipItem captured = {0};
                assert(clipBuildItemFromPB(testPBRef, MSG(long, testPBRef, "changeCount"), "Fixture", NULL, &captured));
                clipInsertItem(&captured, 0);
            }
            clipRebuildFilter(chosen);
            timeCopy(&times, i);
            MSG(void, iteration, "drain");
        }
        printf("%zu B %s\n", sizes[k], k == 1 || k == 2 ? "captured" : "uncached");
        reportTimes(&times);
        MSG(void, pool, "drain");
        reportMemory("after copies");
    }
    clearHistory();
    ClipItem selected = makeTextItem("selected", ClipKindText, "Fixture");
    clipInsertItem(&selected, 0);
    clipRebuildFilter(0);
    measureDelayedProvider(exe);
    clearHistory();
    for (int i = 0; i < 16; i++) {
        id pool = GET(CLS("NSAutoreleasePool"), "new");
        id data = ONE(id, CLS("NSMutableData"), "dataWithLength:", unsigned long, ClipMaxPayloadBytes);
        memset(MSG(void *, data, "mutableBytes"), i + 1, ClipMaxPayloadBytes);
        MSG(long, testPBRef, "clearContents");
        assert(((BOOL (*)(id, SEL, id, id))objc_msgSend)(testPBRef, sel_registerName("setData:forType:"), data,
                                                         STR("com.orbit.fixture")));
        ClipItem captured = {0};
        assert(clipBuildItemFromPB(testPBRef, MSG(long, testPBRef, "changeCount"), "Fixture", NULL, &captured));
        clipInsertItem(&captured, 0);
        MSG(void, pool, "drain");
        if (i == 7 || i == 15)
            reportMemory(i == 7 ? "full" : "after rollover");
    }
    assert(clipTotalBytes() == ClipMaxTotalBytes);
    clearHistory();
    measureImageHistory();
    MSG(void, testPBRef, "releaseGlobally");
    reportMemory("after clear");
}

int main(int argc, char **argv) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    if (argc == 2 && !strcmp(argv[1], "--provider")) {
        serveDelayedProvider();
        MSG(void, pool, "drain");
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--measure")) {
        measureClipboard(argv[0]);
        MSG(void, pool, "drain");
        return 0;
    }
    testPureModel();
    testInteractivePanel();
    testPrivatePasteboard();
    MSG(void, pool, "drain");
    if (failures)
        return 1;
    puts("ALL CLIPBOARD TESTS PASSED");
    return 0;
}
