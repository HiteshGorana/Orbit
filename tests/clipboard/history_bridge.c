#include "shared/native.h"
#include <dispatch/dispatch.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "clipboard/state.h"
#include "clipboard/search.h"
#include "clipboard/storage.h"

static void clipLayoutPanel(void) {}
static bool clipCacheImage(ClipFormat *f, id data) { return clipMapImage(f, data, "build"); }
static id clipDecodeThumbnail(id data, CGSize *size) {
    (void)data;
    (void)size;
    return NULL;
}
#include "clipboard/history.h"

static void waitForHistory(void) {
    dispatch_sync(historyQueue(), ^{
                  });
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.02, false);
}

int main(void) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    history.enabled = true;
    history.days = 30;
    historyStart();
    waitForHistory();
    assert(history.ready && !clip.count);
    ClipItem row = {.text = strdup("multi"),
                    .timestamp = time(NULL),
                    .kind = ClipKindMulti,
                    .hasImage = true,
                    .snapCount = 2,
                    .snaps = calloc(2, sizeof(ClipItemSnap))};
    for (int i = 0; i < 2; i++) {
        row.snaps[i].formatCount = 1;
        row.snaps[i].formats = calloc(1, sizeof(ClipFormat));
    }
    ClipFormat *text = row.snaps[0].formats, *image = row.snaps[1].formats;
    text->type = strdup("public.utf8-plain-text");
    text->data = GET(ONE(id, STR("sample"), "dataUsingEncoding:", unsigned long, 4), "retain");
    image->type = strdup("public.png");
    assert(clipCacheImage(image, text->data));
    row.payloadBytes = 12;
    row.imageBytes = 6;
    clipInsertItem(&row, 0);
    historySave(&clip.items[0]);
    historyEdit(clip.items[0].token, 1);
    waitForHistory();
    clipRemoveAt(0);
    dispatch_source_cancel(history.timer);
    dispatch_release(history.timer);
    historyStart();
    waitForHistory();
    ClipItem *restored = &clip.items[0];
    assert(clip.count == 1 && restored->pinned && restored->deferred && !restored->completeChangeCount);
    assert(!restored->snaps[1].formats->data);
    historyRequestImages(restored);
    waitForHistory();
    assert(!restored->deferred &&
           ONE(BOOL, restored->snaps[1].formats->data, "isEqualToData:", id, restored->snaps[0].formats->data));
    restored->timestamp -= 31 * 86400;
    historyExpire();
    waitForHistory();
    assert(!clip.count);
    dispatch_sync(historyQueue(), ^{
      id rows = orbitHistoryOpen(0);
      assert(rows && !MSG(long, rows, "count"));
      MSG(void, rows, "release");
      assert(orbitHistoryEdit(0, -1));
    });
    dispatch_source_cancel(history.timer);
    dispatch_release(history.timer);
    MSG(void, pool, "drain");
    puts("Clipboard history bridge passed");
}
