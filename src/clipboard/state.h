#pragma once
#include "clipboard/item.h"

enum {
    ClipMax = 1000,
    ClipMaxImages = 100,
    ClipMaxPasteImages = 20,
    ClipMaxTextBytes = 64 * 1024,
    ClipMaxImageBytes = 50 * 1024 * 1024,
    ClipMaxCacheBytes = 1024 * 1024 * 1024,
    ClipMaxPayloadBytes = 4 * 1024 * 1024,
    ClipMaxTotalBytes = 32 * 1024 * 1024,
    ClipMaxImageDim = 16384,
    ClipThumbMax = 360,
    ClipW = 460,
    ClipHeaderH = 42,
    ClipRowH = 40,
    ClipVisibleRows = 8,
    ClipFootH = 28,
    ClipGroupBarH = 32,
    ClipFilterCount = 3,
    ClipPreviewH = 220
};

static struct {
    ClipItem items[ClipMax];
    int count;
    size_t imageBudget;
    int filtered[ClipMax];
    int filteredCount;
    int selected;
    uint64_t marks[ClipMax], marksGen;
    int marked, rangeAnchor, rangeBase;
    id groupBar, countLabel, separatorBar, customFieldBox, customField, pasteButton;
    int separatorIndex;
    int scrollOffset;
    double scrollRemainder;
    id scroller;
    uint64_t nextID;
    uint64_t openGen;
    uint64_t pasteGen;
    pid_t imagePastePID;
    uint64_t captureGen;
    bool captureBusy;
    bool copyBusy;
    bool suspendedKeys;
    bool userMoved;
    bool preview;
    bool paused;
    bool visible;
    id (*pasteboardFn)(void);
    void (*pasteFn)(void);
    long lastChangeCount;
    long selfChangeCount;
    dispatch_source_t pollTimer;
    dispatch_queue_t worker;
    id panel;
    id moreButton, chips[ClipFilterCount], previewScroll;
    id backButton, clearButton;
    bool combined, previewFailed, previewWasCombined;
    uint64_t previewID, previewOrigin, previewGen;
    int previewOffset;
    bool filtersDirty;
    int filters[ClipFilterCount], filterCount;
    int typeFilter; // Zero for all kinds, otherwise ClipKind + 1.
    char source[64];
    bool pinnedOnly;
    id searchField;
    id listView;
    id hintLabel;
    id prevApp; // retained NSRunningApplication while panel is open
    id keyMonitor;
    id outsideMonitor;
    id resignObserver;
    id resignKeyObserver;
    id target; // retained NSObject delegate
    id titleAttrs;
    id metaAttrs;
    id badgeAttrs;
    id emptyAttrs;
    id tagAttrs[ClipKindCount];
    id kindIcons[ClipKindCount];
    int hoverRow;
    double anchorTopY;
    char query[128];
} clip;
