#pragma once

enum {
    ClipMax = 40,
    ClipMaxImages = 6,
    ClipMaxTextBytes = 64 * 1024,
    ClipMaxImageBytes = 4 * 1024 * 1024,
    ClipMaxPayloadBytes = 4 * 1024 * 1024,
    ClipMaxTotalBytes = 32 * 1024 * 1024,
    ClipMaxImageDim = 16384,
    ClipThumbMax = 360,
    ClipW = 460,
    ClipHeaderH = 42,
    ClipRowH = 34,
    ClipVisibleRows = 8,
    ClipFootH = 28,
    ClipGroupBarH = 32,
    ClipGroupTopGap = 5,
    ClipPreviewH = 220,
    ClipPreviewMax = 4096
};

enum {
    ClipKindText = 0,
    ClipKindRTF = 1,
    ClipKindURL = 2,
    ClipKindImage = 3,
    ClipKindFile = 4,
    ClipKindDir = 5,
    ClipKindMulti = 6,
    ClipKindOther = 7,
    ClipKindCount = 8
};

typedef struct {
    char *type; // UTI / pasteboard type string
    id data;    // retained immutable NSData
} ClipFormat;

typedef struct {
    ClipFormat *formats;
    int formatCount;
} ClipItemSnap;

typedef struct {
    uint64_t id;
    int kind;
    long completeChangeCount; // zero if any item or format was omitted
    bool pinned;
    bool hasImage;
    time_t timestamp;
    char *text; // display label / plain text preview
    size_t textLen;
    size_t payloadBytes;
    char appName[64];
    id appIcon; // retained NSImage (may be NULL)
    ClipItemSnap *snaps;
    int snapCount;
    id thumb;  // retained bounded NSImage (image thumb or native file/dir icon)
    id thumb2; // retained second native icon for stacked MULTI preview
    CGSize imageSize;
} ClipItem;

static struct {
    ClipItem items[ClipMax];
    int count;
    int filtered[ClipMax];
    int filteredCount;
    int selected;
    uint64_t marks[ClipMax], marksGen;
    int marked, rangeAnchor, rangeBase;
    id groupBar, countLabel, separatorBar, separatorBtns[6], customFieldBox, customField, pasteButton;
    int separatorIndex;
    int scrollOffset;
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
    id fxView;
    id headerSep;
    id headerPipe;
    id footSep;
    id searchIcon;
    id searchField;
    id closeBtn;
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
    id pinAttrs, badgeAttrs;
    id previewAttrs;
    id emptyAttrs;
    id tagAttrs[ClipKindCount];
    id kindIcons[ClipKindCount];
    int hoverRow;
    double anchorTopY;
    char query[128];
} clip;
