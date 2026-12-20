#include "clipboard/item.h"
#include "shared/native.h"
#include <assert.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static ClipItem snapshot(const char *value) {
    ClipItem item = {.text = strdup(value), .snapCount = 2, .snaps = calloc(2, sizeof(ClipItemSnap))};
    // Simulate cancellation before the second item acquired any representations.
    ClipItemSnap *first = item.snaps;
    first->formatCount = 1;
    first->formats = calloc(1, sizeof(ClipFormat));
    first->formats->type = strdup("public.utf8-plain-text");
    first->formats->data = GET(ONE(id, STR(value), "dataUsingEncoding:", unsigned long, 4), "retain");
    assert(first->formats->data);
    return item;
}

int main(void) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    char buf[16];
    assert(clipUtf8Copy(" \nA\t  é界🙂", buf, sizeof buf, true) == 11);
    assert(!strcmp(buf, "A é界🙂"));
    assert(clipUtf8Trim(buf, 11, 10) == 7);
    assert(clipUtf8Copy("a🙂", buf, 5, false) == 1 && !strcmp(buf, "a"));
    assert(clipUtf8Copy("a\xe2\x82", buf, sizeof buf, false) == 1);
    assert(!clipUtf8Copy(NULL, buf, 0, false));
    assert(clipIsURL("http://x", 8) && clipIsURL("https://x", 9));
    assert(!clipIsURL("https://x y", 11) && !clipIsURL("file://x", 8));
    const char *ages[] = {"now", "1m", "1h", "1d"};
    int times[] = {59, 60, 3600, 86400};
    for (int i = 0; i < 4; i++) {
        clipFormatAge(times[i], 0, buf, sizeof buf);
        assert(!strcmp(buf, ages[i]));
    }
    char directory[] = "/tmp/orbit-map.XXXXXX";
    assert(mkdtemp(directory));
    ClipFormat first = {0}, second = {0};
    id bytes = ONE(id, STR("private"), "dataUsingEncoding:", unsigned long, 4);
    assert(clipMapImage(&first, bytes, directory));
    assert(clipMapImage(&second, bytes, directory));
    assert(!rmdir(directory)); // Neither mapping leaves a named file behind.
    ClipFormat missing = {0};
    assert(!clipMapImage(&missing, bytes, directory) && !missing.data);
    assert(!clipMapImage(&missing, NULL, "/tmp") && !missing.data);
    assert(first.mapped && second.mapped && !memcmp(first.digest, second.digest, sizeof first.digest));
    first.type = second.type = "public.png";
    ClipItemSnap sa = {&first, 1}, sb = {&second, 1};
    ClipItem stored = {.snaps = &sa, .snapCount = 1}, live = {.snaps = &sb, .snapCount = 1};
    first.storedLength = MSG(size_t, first.data, "length");
    MSG(void, first.data, "release");
    first.data = NULL;
    assert(clipItemsEqual(&stored, &live));
    first.storedLength++;
    assert(!clipItemsEqual(&stored, &live));
    assert(ONE(BOOL, bytes, "isEqualToData:", id, second.data));
    MSG(void, second.data, "release");
    ClipItem a = snapshot("Orbit"), b = snapshot("Orbit"), c = snapshot("other");
    assert(clipMatches(&a, STR("orbit")) && !clipMatches(&a, STR("absent")));
    assert(clipItemsEqual(&a, &b) && !clipItemsEqual(&a, &c));
    b.snaps->formats->type[0] = 'X';
    assert(!clipItemsEqual(&a, &b));
    b.snaps->formats->type[0] = 'p';
    MSG(void, b.snaps->formats->data, "release");
    b.snaps->formats->data = NULL;
    assert(!clipItemsEqual(&a, &b));
    clipFreeItem(&a);
    assert(!a.text && !a.snaps && !a.snapCount && !clipItemsEqual(&a, &a));
    clipFreeItem(&a);
    clipFreeItem(&b);
    clipFreeItem(&c);
    MSG(void, pool, "drain");
    return 0;
}
