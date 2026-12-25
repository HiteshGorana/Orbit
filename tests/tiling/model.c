#include "orbit.h"
static int writes, layoutCount;
static CFStringRef lastWrite, previousWrite;
static CFStringRef failKey;
static bool denied, sampleFullscreen, sampleMinimized;
static char shown[32];
static AXError writeMock(AXUIElementRef ax, CFStringRef key, CFTypeRef value) {
    (void)ax;
    assert(!CFEqual(key, kAXMinimizedAttribute));
    (void)value;
    previousWrite = lastWrite;
    lastWrite = key;
    writes++;
    if (denied)
        return kAXErrorAPIDisabled;
    if (failKey && CFEqual(key, failKey))
        return kAXErrorCannotComplete;
    return kAXErrorSuccess;
}
static AXError actionMock(AXUIElementRef ax, CFStringRef key) {
    (void)ax;
    (void)key;
    return kAXErrorSuccess;
}
static int singles;
static AXError batchError;
static CFArrayRef reply;
static AXError batchMock(AXUIElementRef ax, CFArrayRef keys, AXCopyMultipleAttributeOptions options,
                         CFArrayRef *values) {
    assert(!ax && !options && CFArrayGetCount(keys) == 4);
    if (reply)
        *values = CFRetain(reply);
    return batchError;
}
static CGRect sampleFrame;
static AXUIElementRef sampleWindow, manualFocus;
static AXUIElementRef missingWindow;
static int fullScans, scansAtSchedule;
static int enhancedReads;
static bool countEnhanced;
static AXError enhancedError;
static AXError readMock(AXUIElementRef ax, CFStringRef key, CFTypeRef *value) {
    if (countEnhanced && CFEqual(key, CFSTR("AXEnhancedUserInterface"))) {
        enhancedReads++;
        if (!enhancedError)
            *value = CFRetain(kCFBooleanFalse);
        return enhancedError;
    }
    if (missingWindow && CFEqual(key, kAXWindowsAttribute)) {
        fullScans++;
        *value = CFArrayCreate(NULL, NULL, 0, NULL);
        return kAXErrorSuccess;
    }
    if (missingWindow && CFEqual(key, kAXRoleAttribute))
        return ax == missingWindow ? kAXErrorInvalidUIElement : kAXErrorCannotComplete;
    if (manualFocus && (CFEqual(key, kAXFocusedApplicationAttribute) || CFEqual(key, kAXFocusedWindowAttribute))) {
        *value = CFRetain(manualFocus);
        return kAXErrorSuccess;
    }
    if (sampleWindow && ax == sampleWindow) {
        if ((sampleFullscreen && CFEqual(key, CFSTR("AXFullScreen"))) ||
            (sampleMinimized && CFEqual(key, kAXMinimizedAttribute)))
            *value = CFRetain(kCFBooleanTrue);
        else if (CFEqual(key, kAXTitleAttribute))
            *value = CFRetain(CFSTR("Trip Notes"));
        else if (CFEqual(key, CFSTR("AXFrame")))
            *value = AXValueCreate(kAXValueCGRectType, &sampleFrame);
        else
            *value = CFRetain(kCFBooleanFalse);
        return kAXErrorSuccess;
    }
    if (ax)
        return AXUIElementCopyAttributeValue(ax, key, value);
    CGRect rect = CGRectMake(-300, 80, 200, 400);
    singles++;
    if (CFEqual(key, kAXSubroleAttribute))
        *value = CFRetain(kAXStandardWindowSubrole);
    else if (CFEqual(key, kAXPositionAttribute))
        *value = AXValueCreate(kAXValueCGPointType, &rect.origin);
    else if (CFEqual(key, kAXSizeAttribute))
        *value = AXValueCreate(kAXValueCGSizeType, &rect.size);
    else
        return kAXErrorAttributeUnsupported;
    return kAXErrorSuccess;
}
static AXError subscribeError;
static bool mockSubscribe;
static AXError subscribeMock(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void *refcon) {
    if (mockSubscribe)
        return subscribeError;
    return AXObserverAddNotification(observer, element, notification, refcon);
}
#define AXObserverAddNotification subscribeMock
#define AXUIElementCopyMultipleAttributeValues batchMock
#define AXUIElementCopyAttributeValue readMock
#define AXUIElementSetAttributeValue writeMock
#define AXUIElementPerformAction actionMock
static bool primaryDown;
#define CGEventSourceButtonState(source, button) primaryDown
#include "tiling/windows.c"
#undef CGEventSourceButtonState
static int screenCount = 1;
int screens(CGRect *out) {
    layoutCount++;
    out[0] = CGRectMake(0, 0, 1000, 800);
    if (screenCount >= 2)
        out[1] = CGRectMake(-900, -200, 900, 1200);
    if (screenCount >= 3)
        out[2] = CGRectMake(1000, 50, 1440, 900);
    return screenCount;
}
const char *windowBundle(pid_t pid) {
    (void)pid;
    return NULL;
}
static CGRect overlay;
static bool isPreview;
void updateTileOverlay(CGRect bounds, bool preview) {
    overlay = bounds;
    isPreview = preview;
}
void indicator(const char *s) { strlcpy(shown, s, sizeof shown); }
void schedule(void) {
    if (missingWindow)
        scansAtSchedule = fullScans;
}
void reload(void) {}
void mode(const char *s) { (void)s; }
static void checkNumbers(const char *path) {
    assert(load(path, &cfg));
    unsigned keys[] = {kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4, kVK_ANSI_5,
                       kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8, kVK_ANSI_9};
    for (int i = 0; i < 9; i++) {
        for (int shift = 0; shift <= 1; shift++) {
            char expected[64];
            snprintf(expected, sizeof expected, "%s %d", shift ? "move-node-to-workspace" : "workspace", i + 1);
            int found = 0;
            for (int j = 0; j < cfg.count; j++) {
                Binding *b = &cfg.binds[j];
                if (!strcmp(b->mode, "main") && b->key == keys[i] &&
                    b->mods == (unsigned)(optionKey | (shift ? shiftKey : 0))) {
                    assert(b->count == 1 && !strcmp(expected, b->cmd[0]));
                    found++;
                }
            }
            assert(found == 1);
        }
    }
    puts("All 18 Option and Option+Shift number mappings verified");
}
static void addWindow(void) {
    int k = n++;
    CGRect r = CGRectMake(50, 30, 300, 250);
    wins[k] = (Window){.ax = AXUIElementCreateApplication(100000 + k),
                       .pid = 100000 + k,
                       .ws = current,
                       .original = r,
                       .floatingFrame = r};
    wins[k].application = CFRetain(wins[k].ax);
}
// Verify both linked-list directions and all indices after structural changes.
static int checkTree(Node *p, int ws) {
    int count = 0;
    Node *prev = NULL;
    for (Node *c = p->first; c; c = c->next) {
        assert(c->parent == p && c->prev == prev && c->weight > 0 && isfinite(c->weight));
        if (c->index < 0) {
            assert(c->first);
            if (cfg.opposite)
                assert(c->vertical != p->vertical);
            if (cfg.flatten && !c->pending)
                assert(c->first != c->last);
            count += checkTree(c, ws);
        } else {
            assert(c->index < n && wins[c->index].leaf == c && wins[c->index].ws == ws);
            count++;
        }
        prev = c;
    }
    assert(prev == p->last);
    return count;
}
#include "strip_cases.h"
static void masterTests(void) {
    cfg.n = cfg.persistent = 2;
    cfg.dragTiles = true;
    layout();
    setMasterLayout(0, MasterLeft);
    addWindow();
    layout();
    assert(wins[0].last.size.width == 1000);
    setWorkspaceLayout(0, LayoutTiling);
    while (n)
        drop(n - 1);
    for (int j = 0; j < 3; j++)
        addWindow();
    layout();
    recordFocus(1);
    CGRect original = wins[1].last;
    setMasterLayout(0, MasterLeft);
    assert(!scrollMode() && wins[1].masterRank == 1);
    CGRect left = CGRectMake(0, 0, 650, 800);
    assert(CGRectEqualToRect(wins[1].last, left));
    setWorkspaceLayout(0, LayoutTiling);
    assert(CGRectEqualToRect(wins[1].last, original));
    setWorkspaceLayout(0, LayoutMaster);
    addWindow();
    recordFocus(3);
    layout();
    assert(CGRectEqualToRect(wins[1].last, left) && wins[3].masterRank == 4);
    command("master rotate");
    assert(CGRectEqualToRect(wins[1].last, CGRectMake(350, 0, 650, 800)));
    command("master rotate");
    assert(CGRectEqualToRect(wins[1].last, CGRectMake(0, 0, 1000, 480)));
    command("master rotate");
    assert(CGRectEqualToRect(wins[1].last, CGRectMake(0, 320, 1000, 480)));
    command("master rotate");
    assert(CGRectEqualToRect(wins[1].last, CGRectMake(250, 0, 500, 800)));
    assert(wins[2].last.origin.x == 750 && wins[3].last.origin.y == 400);
    command("focus right");
    assert(selected() == 1);
    command("focus left");
    command("focus down");
    assert(selected() == 3);
    command("master promote");
    assert(wins[3].masterRank == 1 && wins[1].masterRank == 4);
    command("resize smart +50");
    assert(wins[3].last.size.width == 550);
    for (int side = 0; side < MasterCentered; side++) {
        command("master rotate");
        command("resize smart +20");
    }
    command("master rotate");
    assert(wins[3].last.size.width == 550);
    for (int side = 0; side < MasterCount; side++) {
        command("master rotate");
        assert(masterOrientation(0) == side);
        if (side == MasterTop || side == MasterBottom)
            assert(wins[3].last.size.height == 500);
        else
            assert(wins[3].last.size.width == (side == MasterCentered ? 550 : 670));
    }
    switchTo(1);
    setMasterLayout(1, MasterTop);
    assert(masterFraction(&spaces[1]) == .6);
    switchTo(0);
    assert(masterOrientation(0) == MasterCentered && wins[3].last.size.width == 550);
    sampleWindow = wins[3].ax;
    sampleFrame = wins[3].last;
    tilePointer(kCGEventLeftMouseDown, CGPointMake(500, 15));
    noteTileMotion(&wins[3]);
    sampleFrame.origin.x = 0;
    tilePointer(kCGEventLeftMouseUp, CGPointMake(100, 100));
    sampleWindow = NULL;
    assert(wins[0].masterRank == 1 && wins[3].masterRank == 2);
    drop(0);
    layout();
    assert(wins[2].masterRank == 1 && wins[2].last.size.width == 550);
    setWorkspaceLayout(0, LayoutTiling);
    assert(checkTree(&spaces[0].root, 0) == 3);
    setWorkspaceLayout(0, LayoutMaster);
    assert(wins[2].last.size.width == 550);
    setWorkspaceLayout(0, LayoutManual);
    sampleWindow = wins[2].ax;
    sampleFrame = CGRectMake(20, 30, 400, 500);
    setWorkspaceLayout(0, LayoutMaster);
    setWorkspaceLayout(0, LayoutManual);
    assert(CGRectEqualToRect(wins[2].last, sampleFrame));
    sampleWindow = NULL;
    setWorkspaceLayout(0, LayoutMaster);
    setWorkspaceLayout(0, LayoutSmart);
    int scrollRank = wins[2].rank;
    double scrollWidth = wins[2].stripWidth;
    setWorkspaceLayout(0, LayoutMaster);
    assert(!scrollMode() && wins[2].masterRank == 1);
    setWorkspaceLayout(0, LayoutSmart);
    assert(wins[2].rank == scrollRank && wins[2].stripWidth == scrollWidth);
    setWorkspaceLayout(0, LayoutMaster);
    screenCount = 2;
    layout();
    assert(!masterMode() && workspaceLayout(0) == LayoutMaster);
    screenCount = 1;
    layout();
    assert(masterMode() && wins[2].last.size.width == 550);
    wins[2].minimum.width = 800;
    wins[0].minimum.width = 400;
    layout();
    assert(wins[2].last.size.width >= 800 && wins[0].last.size.width >= 400);
    wins[2].minimized = true;
    layout();
    wins[2].minimized = false;
    layout();
    assert(wins[2].masterRank == 1);
    while (n)
        drop(n - 1);
    memset(spaces, 0, sizeof spaces);
    memset(&cfg, 0, sizeof cfg);
    previous = -1;
}
static void sessionTests(void) {
    cfg.n = cfg.persistent = 2;
    strcpy(cfg.names[0], "1");
    strcpy(cfg.names[1], "dev");
    cfg.flatten = cfg.opposite = true;
    current = 1;
    for (int i = 0; i < 6; i++) {
        addWindow();
        wins[i].id = 10 + i;
        watches[nw++] = (Watch){.pid = wins[i].pid, .started = 99};
    }
    wins[3].ws = wins[4].ws = wins[5].ws = 0;
    wins[3].floating = true;
    layout();
    Node *group = wrap(wins[0].leaf, true);
    detach(wins[1].leaf);
    insertNode(group, NULL, wins[1].leaf);
    group->weight = 3;
    wins[1].leaf->weight = 2;
    recordFocus(1);
    spaces[0].stripMode = LayoutManual;
    spaces[1].stripMode = 2;
    spaces[1].offset = 55;
    wins[1].stripWidth = 456;
    wins[1].rank = 2;
    spaces[1].orientation = MasterBottom;
    spaces[1].masterRatios[MasterBottom] = .56;
    wins[1].masterRank = 1;
    wins[2].masterRank = 2;
    CFDataRef data = saveSession();
    while (n)
        drop(n - 1);
    memset(spaces, 0, sizeof spaces);
    current = 0;
    // Window 5 closed, 4 belongs to a new process, discovery order reversed.
    watches[4].started++;
    for (int i = 4; i >= 0; i--) {
        addWindow();
        wins[n - 1].id = 10 + i;
        wins[n - 1].pid = 100000 + i;
    }
    CFDataRef shortData = CFDataCreate(NULL, CFDataGetBytePtr(data), CFDataGetLength(data) - 1);
    assert(!applySession(shortData) && !spaces[1].initialized);
    CFRelease(shortData);
    CFMutableDataRef broken = CFDataCreateMutableCopy(NULL, 0, data);
    unsigned depth = WINDOWS + 1;
    CFDataReplaceBytes(broken, CFRangeMake(offsetof(SessionEntry, depth), sizeof depth), (const UInt8 *)&depth,
                       sizeof depth);
    assert(!applySession(broken) && !spaces[1].initialized);
    CFRelease(broken);
    // A later duplicate must not overwrite the initialization of a populated tree.
    broken = CFDataCreateMutableCopy(NULL, 0, data);
    SessionEntry duplicate = {.name = "dev", .weight = 1};
    CFDataAppendBytes(broken, (const UInt8 *)&duplicate, sizeof duplicate);
    assert(!applySession(broken) && current == 0 && !spaces[0].initialized && !spaces[1].initialized);
    CFRelease(broken);
    // Reject corruption in the final record before applying any earlier workspace.
    const double invalidWeights[] = {0, -1, NAN, INFINITY, 1e101};
    CFIndex offset = CFDataGetLength(data) - sizeof(SessionEntry) + offsetof(SessionEntry, weight);
    for (size_t i = 0; i < sizeof invalidWeights / sizeof *invalidWeights; i++) {
        broken = CFDataCreateMutableCopy(NULL, 0, data);
        CFDataReplaceBytes(broken, CFRangeMake(offset, sizeof(double)), (const UInt8 *)&invalidWeights[i],
                           sizeof(double));
        loadSession(broken);
        assert(!consumeStartupSession() && !startupSession);
        assert(current == 0 && !spaces[0].initialized && !spaces[1].initialized);
    }
    addWindow();
    wins[5].routed = true;
    wins[5].ws = 0;
    loadSession(data);
    assert(consumeStartupSession() && !startupSession);
    assert(!consumeStartupSession());
    assert(current == 1 && selected() == 3 && wins[5].ws == 0);
    assert(wins[0].ws == 1 && !wins[0].leaf && wins[1].ws == 0 && wins[1].floating);
    assert(workspaceLayout(0) == LayoutManual && !manualPlacement());
    assert(masterOrientation(1) == MasterBottom && spaces[1].masterRatios[MasterBottom] == .56);
    assert(wins[3].masterRank == 1 && wins[2].masterRank == 2);
    assert(spaces[1].stripMode == 2 && spaces[1].offset == 55 && wins[3].stripWidth == 456 && wins[3].rank == 2);
    spaces[1].stripMode = 0;
    Node *root = &spaces[1].root;
    assert(checkTree(root, 1) == 3 && root->last == wins[2].leaf);
    assert(root->first->weight == 3 && root->first->vertical);
    assert(root->first->first == wins[4].leaf && wins[3].leaf->weight == 2);
    layout();
    assert(checkTree(root, 1) == 4);
    while (n)
        drop(n - 1);
    nw = current = 0;
    memset(spaces, 0, sizeof spaces);
    // An unvisited target can be configured through the picker before any app opens there.
    setWorkspaceLayout(1, LayoutManual);
    CFDataRef empty = saveSession();
    memset(spaces, 0, sizeof spaces);
    assert(!applySession(empty)); // No window identities or focus to replay.
    assert(workspaceLayout(1) == LayoutManual && !manualPlacement() && !spaces[1].initialized);
    CFRelease(empty);
    memset(spaces, 0, sizeof spaces);
    memset(&cfg, 0, sizeof cfg);
    puts("Workspace restart, identity and nested proportions verified");
}
static void historyTests(void) {
    cfg.n = SPACES;
    for (int i = 0; i < WINDOWS; i++) {
        addWindow();
        wins[i].ws = i % SPACES;
        wins[i].floating = true;
    }
    wins[0].desktop = 1;
    LayoutState snapshot = captureLayout(0);
    int pos = 0;
    for (int ws = 0; ws < SPACES; ws++) {
        assert(records[pos].ws == ws && !records[pos].depth);
        pos++;
        for (int i = ws ? ws : SPACES; i < WINDOWS; i += SPACES) {
            assert(records[pos].ws == ws && records[pos].token == wins[i].token && wins[i].token);
            pos++;
        }
    }
    assert(pos == snapshot.end && !wins[0].token);
    while (n)
        drop(n - 1);

    assert(load("tests/fixtures/example.toml", &cfg));
    for (int pass = 0; pass < 4; pass++) {
        cfg.flatten = pass & 1;
        cfg.opposite = pass & 2;
        current = cursor = editCount = 0;
        memset(spaces, 0, sizeof spaces);
        addWindow();
        addWindow();
        layout();
        recordFocus(0);
        command("layout vertical");
        command("undo");
        command("swap right");
        command("redo");
        assert(cursor == 1 && editCount == 1 && wins[0].last.origin.x > 0);
        command("undo");
        for (int i = 0; i < 11; i++) {
            command("resize width +10");
            endResize();
        }
        assert(cursor == 10 && wins[0].last.size.width == 610);
        for (int i = 0; i < 11; i++)
            command("undo");
        assert(!cursor && wins[0].last.size.width == 510);
        for (int i = 0; i < 11; i++)
            command("redo");
        assert(cursor == 10 && wins[0].last.size.width == 610);
        for (int i = 0; i < historyLimit; i++)
            command("undo");
        // A new grouped resize at the oldest retained state replaces the entire redo branch.
        command("resize width +50");
        command("resize width +50");
        command("redo");
        assert(cursor == 1 && editCount == 1 && wins[0].last.size.width == 610);
        command("undo");
        assert(!cursor && wins[0].last.size.width == 510);
        command("redo");
        assert(cursor == 1 && wins[0].last.size.width == 610);
        command("resize width -10");
        command("resize width -10");
        assert(wins[0].last.size.width == 590);
        command("focus right");
        command("workspace 2");
        command("undo");
        assert(!current && wins[0].last.size.width == 610 && selected() == 0);
        command("swap left"); // No-op keeps redo.
        command("redo");
        assert(wins[0].last.size.width == 590);
        command("undo");
        command("swap right");
        command("redo");
        assert(wins[0].last.origin.x > 0 && cursor == editCount);
        command("undo");
        assert(wins[0].last.origin.x == 0);
        command("split opposite");
        assert(wins[0].leaf->parent->pending);
        command("undo");
        assert(wins[0].leaf->parent == &spaces[0].root);
        command("redo");
        assert(wins[0].leaf->parent->pending);
        addWindow();
        layout();
        command("flatten-workspace-tree");
        command("undo");
        assert(wins[0].leaf->parent == wins[2].leaf->parent && wins[0].leaf->parent->parent);
        command("layout floating");
        command("fullscreen on");
        command("undo");
        assert(wins[0].floating && !wins[0].full);
        command("undo");
        assert(!wins[0].floating && wins[0].leaf);
        Binding follow = {.count = 2, .cmd = {"move-node-to-workspace 2", "workspace 2"}};
        runBinding(&follow);
        assert(current == 1 && wins[0].ws == 1);
        command("undo");
        assert(!current && !wins[0].ws && checkTree(&spaces[0].root, 0) == 3);
        command("redo");
        assert(current == 1 && wins[0].ws == 1);
        drop(0);
        addWindow();
        layout();
        command("undo");
        assert(wins[2].ws == 1 && checkTree(&spaces[1].root, 1) == 1);
        assert(checkTree(&spaces[0].root, 0) == 2);
        while (n)
            drop(n - 1);
    }
    current = cursor = editCount = 0;
    memset(spaces, 0, sizeof spaces);
    memset(&cfg, 0, sizeof cfg);
    puts("Ten-step undo/redo, repeats, branching, nested moves and window replacement passed");
}
static void gestureTests(void) {
    assert(load(NULL, &cfg));
    assert(!cfg.borderWidth);
    cfg.borderWidth = 2;
    cfg.x = cfg.y = 0;
    for (int i = 0; i < 3; i++)
        addWindow();
    layout();
    recordFocus(0);
    recordFocus(1);
    recordFocus(2);
    command("focus last");
    assert(selected() == 1 && !editCount && CGRectEqualToRect(overlay, wins[1].last));
    command("focus last");
    assert(selected() == 2);
    wins[1].minimized = true;
    command("focus last");
    assert(selected() == 0);
    wins[1].minimized = false;
    layout();
    CGRect a = wins[0].last, b = wins[1].last, c = wins[2].last;
    sampleWindow = wins[0].ax;
    sampleFrame = a;
    sampleFrame.size.width += 50;
    tilePointer(kCGEventLeftMouseDown, CGPointMake(CGRectGetMaxX(a), 150));
    noteTileMotion(&wins[0]);
    tilePointer(kCGEventLeftMouseUp, CGPointMake(CGRectGetMaxX(sampleFrame), 150));
    assert(wins[0].last.size.width == a.size.width + 50 && wins[1].last.size.width == b.size.width - 50);
    assert(CGRectEqualToRect(c, wins[2].last) && cursor == 1);
    command("undo");
    assert(CGRectEqualToRect(wins[0].last, a));
    sampleFrame = CGRectOffset(a, 340, 200);
    tilePointer(kCGEventLeftMouseDown, CGPointMake(60, 20));
    noteTileMotion(&wins[0]);
    tilePointer(kCGEventLeftMouseDragged, CGPointMake(500, 300));
    assert(isPreview && CGRectEqualToRect(overlay, b));
    tilePointer(kCGEventLeftMouseUp, CGPointMake(500, 300));
    assert(CGRectEqualToRect(wins[0].last, b) && CGRectEqualToRect(wins[1].last, a));
    command("undo");
    assert(CGRectEqualToRect(wins[0].last, a));
    tilePointer(kCGEventLeftMouseDown, CGPointMake(60, 20));
    noteTileMotion(&wins[0]);
    tilePointer(kCGEventLeftMouseDragged, CGPointMake(500, 790));
    assert(isPreview && overlay.size.height == 400 && overlay.origin.y == 400);
    tilePointer(kCGEventLeftMouseUp, CGPointMake(500, 790));
    assert(wins[0].last.origin.y == 400 && wins[1].last.size.height == 400 && checkTree(&spaces[0].root, 0) == 3);
    command("undo");
    command("redo");
    assert(wins[0].last.origin.y == 400);
    wins[1].minimum.height = 370;
    layout();
    CGRect resized = wins[0].last;
    resized.origin.y -= 100;
    resized.size.height += 100;
    commitTileDrag(&wins[0], resized, CGPointMake(180, 300));
    assert(wins[1].last.size.height == 370 && wins[0].last.size.height == 430);
    command("undo");
    assert(wins[1].last.size.height == 400);
    tilePointer(kCGEventLeftMouseDown, CGPointMake(60, 420));
    noteTileMotion(&wins[0]);
    suspendWindowChecks(true);
    assert(!drag.active && CGRectIsEmpty(overlay));
    suspendWindowChecks(false);
    cfg.dragTiles = false;
    tilePointer(kCGEventLeftMouseDown, CGPointMake(60, 420));
    assert(!drag.active);
    cfg.dragTiles = true;
    tilePointer(kCGEventLeftMouseDown, CGPointMake(60, 420));
    noteTileMotion(&wins[0]);
    sampleWindow = NULL;
    drop(0);
    tilePointer(kCGEventLeftMouseUp, CGPointMake(850, 300));
    assert(n == 2 && checkTree(&spaces[0].root, 0) == 2);
    while (n)
        drop(n - 1);
    cfg.ruleCount = 2;
    cfg.rules[0] = (WindowRule){.app = "com.test", .title = "notes", .workspace = "dev", .layout = "floating"};
    cfg.rules[1] = (WindowRule){.app = "com.test", .workspace = "2", .layout = "tiling"};
    addWindow();
    sampleWindow = wins[0].ax;
    applyWindowRule(&wins[0], "com.other");
    assert(!wins[0].routed && !wins[0].floating);
    applyWindowRule(&wins[0], "com.test");
    assert(wins[0].floating && wins[0].routed && wins[0].ws == space(&cfg, "dev"));
    cfg.rules[0].disabled = true;
    addWindow();
    sampleWindow = wins[1].ax;
    applyWindowRule(&wins[1], "com.test");
    assert(!wins[1].floating && wins[1].ws == 1);
    drop(1);
    cfg.rules[0].disabled = false;
    strcpy(cfg.rules[0].title, "missing");
    addWindow();
    sampleWindow = wins[1].ax;
    applyWindowRule(&wins[1], "com.test");
    assert(!wins[1].floating && wins[1].ws == 1);
    sampleWindow = NULL;
    while (n)
        drop(n - 1);
    managedFocus = false;
    cursor = editCount = 0;
    memset(spaces, 0, sizeof spaces);
    memset(&cfg, 0, sizeof cfg);
    puts("Window rules, last focus, border, drop previews, adjacent resize, swap, split and undo passed");
}
static void treeTests(void) {
    memset(spaces, 0, sizeof spaces);
    current = 0;
    previous = -1;
    for (int i = 0; i < 3; i++)
        addWindow();
    layout();
    raiseWindow(0);
    command("join-with right");
    Node *root = &spaces[0].root;
    assert(checkTree(root, 0) == 3 && wins[0].leaf->parent->vertical);
    assert(wins[0].last.size.height == 400 && wins[1].last.origin.y == 400);
    command("resize smart +50");
    assert(wins[0].last.size.height == 450 && wins[1].last.size.height == 350);
    command("resize smart-opposite -70");
    assert(wins[0].last.size.width == 430 && wins[2].last.size.width == 570);
    command("focus down");
    assert(selected() == 1);
    command("focus right");
    assert(selected() == 2);
    // Temporarily skipping a minimized window must preserve its focus history.
    wins[2].minimized = true;
    assert(selected() == 1 && spaces[current].focus == wins[2].ax);
    wins[2].minimized = false;
    assert(selected() == 2);
    command("focus left");
    assert(selected() == 1);
    command("swap up");
    assert(selected() == 1 && wins[1].last.origin.y == 0);
    command("split opposite");
    addWindow();
    layout();
    assert(checkTree(root, 0) == 4 && wins[1].leaf->parent == wins[3].leaf->parent);
    assert(wins[3].last.size.width == 215 && wins[3].last.origin.x == 215);
    command("focus right");
    assert(selected() == 3);
    command("focus right");
    assert(selected() == 2);
    drop(3);
    layout();
    assert(checkTree(root, 0) == 3 && wins[1].last.size.width == 430);
    command("flatten-workspace-tree");
    assert(root->first->index >= 0);
    command("layout h_accordion");
    raiseWindow(0);
    layout();
    assert(wins[1].last.origin.x == 0 && wins[2].last.origin.x == 30);
    command("focus right");
    assert(selected() == 2);
    assert(wins[0].last.origin.x == 0 && wins[0].last.size.width == 940);
    command("layout h_tiles");
    command("balance-sizes");
    cfg.left = 10;
    cfg.top = 15;
    command("fullscreen on");
    assert(wins[2].last.size.width == 990 && wins[2].last.origin.y == 15);
    command("focus left");
    assert(!wins[2].full && selected() == 0);
    command("fullscreen --no-outer-gaps");
    assert(wins[0].last.size.width == 1000);
    command("fullscreen off");
    cfg.left = cfg.top = 0;
    command("layout floating");
    assert(wins[0].floating && !wins[0].leaf);
    CGRect floating = wins[0].last;
    Node *spare = wins[0].spare;
    int beforeSplit = layoutCount;
    command("split opposite");
    assert(layoutCount == beforeSplit && checkTree(root, 0) == 2);
    assert(spare && wins[0].spare == spare && !wins[0].leaf);
    command("fullscreen");
    command("fullscreen");
    assert(CGRectEqualToRect(wins[0].last, floating));
    command("move-node-to-workspace dev");
    assert(wins[0].hidden);
    command("workspace dev");
    assert(current == 2 && !wins[0].hidden && CGRectEqualToRect(wins[0].last, floating));
    command("layout tiling");
    assert(wins[0].leaf && wins[0].last.size.width == 1000);
    command("workspace-back-and-forth");
    assert(current == 0);
    command("move-node-to-workspace dev");
    command("workspace dev");
    assert(checkTree(&spaces[current].root, current) == 2);
    command("move down");
    assert(spaces[current].root.vertical);
    command("move up");
    assert(wins[selected()].last.origin.y == 0);
    while (n)
        drop(n - 1);
    for (int i = 0; i < cfg.n; i++)
        assert(!spaces[i].root.first);
    puts("Passed recursive geometry, resize, focus, split, swap, accordion, floating, fullscreen and dynamic "
         "workspace checks");
}

static void forgetGroupTest(void) {
    for (int pass = 0; pass < 4; pass++) {
        cfg.flatten = pass & 1;
        cfg.opposite = pass & 2;
        memset(spaces, 0, sizeof spaces);
        current = 0;
        for (int i = 0; i < 3; i++)
            addWindow();
        layout();
        Node *root = &spaces[0].root;
        bool vertical = root->vertical;
        Node *group = wrap(wins[0].leaf, !vertical);
        detach(wins[1].leaf);
        insertNode(group, NULL, wins[1].leaf);
        wins[1].pid = wins[2].pid = 42;
        switchTo(1);
        spaces[0].focus = wins[1].ax;
        // Removing window 2 first promotes the group before window 1 disappears.
        forget(42);
        assert(n == 1 && !spaces[0].focus && checkTree(root, 0) == 1);
        assert(root->vertical == (cfg.flatten ? !vertical : vertical));
        assert(wins[0].leaf->parent == (cfg.flatten ? root : group));
        drop(0);
    }
}

static void inactiveCollapseTest(void) {
    memset(spaces, 0, sizeof spaces);
    current = 0;
    for (int i = 0; i < 4; i++)
        addWindow();
    layout();
    Node *root = &spaces[0].root;
    Node *outer = wrap(wins[0].leaf, !root->vertical);
    Node *inner = wrap(wins[0].leaf, root->vertical);
    detach(wins[1].leaf);
    insertNode(inner, NULL, wins[1].leaf);
    detach(wins[2].leaf);
    insertNode(outer, NULL, wins[2].leaf);
    switchTo(1);
    drop(2);
    assert(inner->parent == root && inner->vertical != root->vertical);
    assert(checkTree(root, 0) == 3);
    while (n)
        drop(n - 1);
}

static void flattenReloadTest(void) {
    for (int normalizeOnReload = 0; normalizeOnReload < 2; normalizeOnReload++) {
        cfg.flatten = false;
        cfg.opposite = true;
        memset(spaces, 0, sizeof spaces);
        current = 0;
        for (int i = 0; i < 3; i++)
            addWindow();
        layout();
        Node *root = &spaces[0].root;
        root->vertical = false;
        Node *group = wrap(wins[0].leaf, true);
        detach(wins[1].leaf);
        insertNode(group, NULL, wins[1].leaf);
        detach(wins[2].leaf);
        insertNode(group, NULL, wins[2].leaf);
        switchTo(1);
        cfg.flatten = true;
        if (normalizeOnReload) {
            normalizeAll();
            assert(root->vertical && wins[0].leaf->parent == root);
        }
        drop(2);
        drop(1);
        assert(n == 1 && root->vertical && wins[0].leaf->parent == root);
        drop(0);
    }
}

static void displayTests(void) {
    memset(spaces, 0, sizeof spaces);
    current = 0;
    screenCount = 3;
    addWindow();
    layout();
    const char *next = "move-workspace-to-monitor --wrap-around next";
    for (int i = 0; i < 300; i++) {
        command(next);
        assert(CGRectEqualToRect(wins[0].last, displays[(i + 1) % 3]));
        switchTo(1);
        assert(wins[0].hidden && CGPointEqualToPoint(wins[0].parked, CGPointMake(2439, 949)));
        switchTo(0);
        assert(!wins[0].hidden);
    }
    command(next);
    screenCount = 1;
    layout();
    assert(spaces[0].screen == 0 && CGRectEqualToRect(wins[0].last, displays[0]));
    command("layout floating tiling");
    assert(wins[0].floating);
    screenCount = 2;
    switchTo(1);
    CGRect saved = CGRectMake(-800, 100, 400, 300);
    wins[0].floatingFrame = saved;
    switchTo(0);
    assert(CGRectEqualToRect(wins[0].last, saved));
    switchTo(1);
    screenCount = 1;
    switchTo(0);
    assert(CGRectEqualToRect(wins[0].last, CGRectMake(0, 0, 400, 300)));
    tilingPaused = true;
    switchTo(1);
    wins[0].last = saved;
    switchTo(0);
    assert(CGRectEqualToRect(wins[0].last, CGRectMake(0, 0, 400, 300)));
    tilingPaused = false;
    drop(0);
}

// Exercise unlinking and freeing empty groups around a surviving child.
static void unlinkTests(void) {
    for (int pass = 0; pass < 2; pass++) {
        Node root = {.index = -1}, leaf = {.index = 0, .weight = 1};
        for (int i = 0; i < 5; i++) {
            Node *group = calloc(1, sizeof *group);
            assert(group);
            group->index = -1;
            group->weight = 1;
            insertNode(&root, NULL, group);
            if (i == 2)
                insertNode(group, NULL, &leaf);
        }
        if (pass)
            flatten(&root);
        else
            normalize(&root, cfg.flatten);
        assert(root.first == &leaf && root.last == &leaf && leaf.parent == &root);
        assert(!leaf.prev && !leaf.next);
        detach(&leaf);
        assert(!root.first && !root.last);
    }
}

static void attachmentTest(void) {
    memset(spaces, 0, sizeof spaces);
    current = 0;
    for (int i = 0; i < 2; i++)
        addWindow();
    layout();
    wins[0].leaf->weight = 2;
    wins[1].leaf->weight = 5;
    for (int i = 2; i < 7; i++)
        addWindow();
    // The anchor itself joins partway through the batch. Later insertions
    // go immediately after it, in reverse order.
    spaces[0].focus = wins[4].ax;
    layout();
    int order[] = {0, 1, 2, 3, 4, 6, 5};
    Node *root = &spaces[0].root;
    assert(checkTree(root, 0) == 7);
    Node *x = root->first;
    for (int i = 0; i < 7; i++, x = x->next) {
        assert(x == wins[order[i]].leaf);
        if (i >= 2)
            assert(x->weight == 3.5);
    }
    Node *group = wrap(wins[1].leaf, true);
    assert(group && wrap(wins[1].leaf, false));
    flatten(root);
    assert(checkTree(root, 0) == 7);
    x = root->first;
    for (int i = 0; i < 7; i++, x = x->next)
        assert(x == wins[order[i]].leaf && x->weight == 1);
    while (n)
        drop(n - 1);
}

static void resizeBurstTest(bool constrained, int count) {
    const char *commands[] = {"resize smart +10000", "resize smart -17", "resize smart-opposite -31",
                              "resize width +13",    "resize height -9", "resize smart +5",
                              "resize width -11",    "resize height +7"};
    assert(count > 0 && count <= (int)(sizeof commands / sizeof commands[0]));
    CGRect expected[3];
    for (int batch = 0; batch < 2; batch++) {
        current = 0;
        memset(spaces, 0, sizeof spaces);
        for (int i = 0; i < 3; i++)
            addWindow();
        layout();
        raiseWindow(0);
        command("join-with right");
        if (constrained) {
            wins[1].minimum = CGSizeMake(220, 170);
            wins[2].minimum = CGSizeMake(300, 200);
            layout();
        }
        if (!batch) {
            for (int i = 0; i < count; i++)
                command(commands[i]);
            for (int i = 0; i < 3; i++)
                expected[i] = wins[i].last;
        } else {
            int before = layoutCount;
            runResizes(commands, count);
            assert(layoutCount == before + 1 && selected() == 0);
            for (int i = 0; i < 3; i++)
                assert(CGRectEqualToRect(expected[i], wins[i].last));
            const char *undo[] = {"resize width +1", "resize width -1"};
            before = writes;
            runResizes(undo, 2);
            assert(writes == before);
        }
        while (n)
            drop(n - 1);
    }
}
static uint64_t mockActive, mockOwners[2];
static uint64_t activeMock(int connectionID) {
    (void)connectionID;
    return mockActive;
}
static CFArrayRef ownersMock(int connectionID, int mask, CFArrayRef ids) {
    (void)connectionID;
    assert(mask == 7 && CFArrayGetCount(ids) == 1);
    CFMutableArrayRef result = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (int i = 0; i < 2 && mockOwners[i]; i++) {
        CFNumberRef key = CFNumberCreate(NULL, kCFNumberSInt64Type, &mockOwners[i]);
        CFArrayAppendValue(result, key);
        CFRelease(key);
    }
    return result;
}
static CFArrayRef inventoryMock(int connectionID) {
    (void)connectionID;
    const char xml[] = "<plist version=\"1.0\"><array><dict><key>Spaces</key><array>"
                       "<dict><key>ManagedSpaceID</key><integer>4</integer></dict>"
                       "<dict><key>ManagedSpaceID</key><integer>20</integer></dict>"
                       "</array></dict></array></plist>";
    CFDataRef data = CFDataCreate(NULL, (const UInt8 *)xml, sizeof xml - 1);
    CFArrayRef list = CFPropertyListCreateWithData(NULL, data, 0, NULL, NULL);
    CFRelease(data);
    assert(list);
    return list;
}
static CFArrayRef incompleteInventoryMock(int connectionID) {
    CFArrayRef valid = inventoryMock(connectionID);
    CFMutableArrayRef list = CFArrayCreateMutableCopy(NULL, 0, valid);
    CFRelease(valid);
    // A second display with no Spaces list makes the whole inventory unreliable.
    CFDictionaryRef missing = CFDictionaryCreate(NULL, NULL, NULL, 0, NULL, NULL);
    CFArrayAppendValue(list, missing);
    CFRelease(missing);
    return list;
}
static void membershipTests(void) {
    memset(desktops, 0, sizeof desktops);
    current = 0;
    previous = -1;
    assert(load("tests/fixtures/latency.toml", &cfg));
    activeSpace = activeMock;
    windowSpaces = ownersMock;
    assert(desktopSlot(4) == 0);
    assert(ownerDesktop(123, -1) == -1 && ownerDesktop(123, 0) == 0);
    mockOwners[0] = 20;
    mockOwners[1] = 4;
    assert(ownerDesktop(123, -1) == 0);
    addWindow();
    wins[0].id = 123;
    layout();
    mockActive = 20;
    desktopChanged();
    assert(activeDesktop == 1 && wins[0].desktop == 1 && !wins[0].leaf);
    layout();
    mockActive = 29;
    desktopChanged();
    assert(activeDesktop == 2 && selected() == -1 && wins[0].desktop == 1);
    mockActive = 4;
    desktopChanged();
    assert(activeDesktop == 0 && selected() == 0);
    layout();
    mockOwners[1] = 0;
    // The mock application has no AX list. A known window can still move.
    scan(wins[0].pid, NULL);
    assert(activeDesktop == 0 && selected() == -1 && wins[0].desktop == 1 && !wins[0].leaf);
    mockOwners[0] = 0;
    assert(ownerDesktop(123, -1) == -1 && ownerDesktop(123, 1) == 1);
    drop(0);
    for (int i = 2; i < SPACES; i++) {
        char name[32];
        snprintf(name, sizeof name, "extra%d", i);
        assert(resolveSpace(name) == i);
    }
    desktops[1].active = 2;
    desktops[2].back = 3;
    assert(resolveSpace("next") == 4);
    assert(!strcmp(cfg.names[2], "extra2") && !strcmp(cfg.names[3], "extra3"));
    for (int i = 3; i < SPACES; i++)
        assert(desktopSlot(100 + i) == i);
    assert(desktopSlot(200) == -1);
    managedDisplays = incompleteInventoryMock;
    assert(desktopSlot(200) == -1 && desktops[2].id == 29 && desktops[2].back == 3);
    managedDisplays = inventoryMock;
    addWindow();
    wins[0].desktop = 2;
    // Slots 0 and 1 are live. Slot 2 still has an unreconciled window.
    assert(desktopSlot(200) == 3 && desktops[2].id == 29);
    drop(0);
    for (int i = 0; i < 2 * SPACES; i++) {
        mockActive = 300 + i;
        desktopChanged();
        assert(desktops[activeDesktop].id == mockActive);
        assert(desktops[0].id == 4 && desktops[1].id == 20);
        assert(current == 0 && previous == -1);
    }
    selectDesktop(0);
    managedDisplays = NULL;
    activeSpace = NULL;
    windowSpaces = NULL;
    puts("Three desktops, unavailable ownership, rediscovery and desktop slot reuse passed");
    memset(desktops, 0, sizeof desktops);
}

static void desktopTests(void) {
    current = 0;
    previous = -1;
    memset(desktops, 0, sizeof desktops);
    assert(load("tests/fixtures/latency.toml", &cfg));
    assert(desktopSlot(4) == 0 && desktopSlot(20) == 1);
    addWindow();
    addWindow();
    wins[1].desktop = 1;
    wins[1].recent = UINT64_MAX;
    layout();
    assert(selected() == 0 && wins[0].leaf && !wins[1].leaf);
    command("move-node-to-workspace 2");
    assert(wins[0].hidden && !wins[1].hidden && wins[1].ws == 0);
    command("workspace 2");
    assert(selected() == 0 && !wins[0].hidden);
    Node *first = wins[0].leaf;
    selectDesktop(1);
    layout();
    assert(current == 0 && previous == -1 && selected() == 1 && wins[1].leaf);
    assert(!wins[0].hidden && wins[0].leaf == first && !editCount);
    recordFocus(1);
    selectDesktop(0);
    assert(current == 1 && previous == 0 && selected() == 0);
    for (int i = 0; i < 2; i++) {
        wins[i].id = 10 + i;
        watches[nw++] = (Watch){.pid = wins[i].pid, .started = 99};
    }
    spaces[1].masterRatios[MasterRight] = .71;
    spaces[1].masterRatios[MasterBottom] = .44;
    desktops[1].workspaces[1].masterRatios[MasterRight] = .32;
    CFDictionaryRef saved = saveDesktops();
    assert(CFDictionaryGetCount(saved) == 4);
    while (n)
        drop(n - 1);
    memset(desktops, 0, sizeof desktops);
    current = 0;
    assert(desktopSlot(20) == 0 && desktopSlot(4) == 1);
    for (int i = 0; i < 2; i++) {
        addWindow();
        wins[i].id = 10 + i;
        wins[i].desktop = 1 - i;
    }
    assert(resumeDesktops(saved) && current == 0 && selected() == 1);
    assert(spaces[1].masterRatios[MasterRight] == .32);
    assert(desktops[1].workspaces[1].masterRatios[MasterRight] == .71);
    assert(desktops[1].workspaces[1].masterRatios[MasterBottom] == .44);
    CFRelease(saved);
    nw = 0;
    selectDesktop(1);
    assert(current == 1 && selected() == 0 && wins[0].leaf);
    drop(0);
    assert(wins[0].leaf->index == 0 && selected() == -1);
    transferDesktop(&wins[0], 1);
    assert(!desktops[0].workspaces[0].focus && !wins[0].leaf);
    layout();
    assert(selected() == 0 && wins[0].ws == 1 && wins[0].leaf);
    drop(0);
    selectDesktop(0);
    memset(desktops, 0, sizeof desktops);
    puts("Independent native desktop selection, movement and compaction passed");
}

static void latencyTests(void) {
    current = 0;
    memset(spaces, 0, sizeof spaces);
    addWindow();
    addWindow();
    layout();
    Window *right = &wins[1];
    CGRect original = right->last;
    CGRect wider = original;
    wider.origin.x -= 12;
    wider.size.width += 12;
    assert(place(right, wider));
    assert(CFEqual(previousWrite, kAXPositionAttribute) && CFEqual(lastWrite, kAXSizeAttribute));
    assert(place(right, original));
    assert(CFEqual(previousWrite, kAXSizeAttribute) && CFEqual(lastWrite, kAXPositionAttribute));
    CGRect shorter = original;
    shorter.origin.y += 12;
    shorter.size.height -= 12;
    assert(place(right, shorter));
    assert(CFEqual(previousWrite, kAXSizeAttribute) && CFEqual(lastWrite, kAXPositionAttribute));
    assert(place(right, original));
    assert(CFEqual(previousWrite, kAXPositionAttribute) && CFEqual(lastWrite, kAXSizeAttribute));
    int before = writes;
    assert(place(right, original) && writes == before);
    raiseWindow(0);
    Binding follow = {.count = 2, .cmd = {"move-node-to-workspace 2", "workspace 2"}};
    Node *tile = wins[0].leaf;
    tile->weight = 9;
    int layouts = layoutCount;
    runBinding(&follow);
    assert(wins[0].leaf == tile && !wins[0].spare && tile->weight == 1);
    assert(layoutCount == layouts + 1 && current == 1 && selected() == 0);
    assert(!wins[0].hidden && right->hidden && CGRectEqualToRect(right->last, original));
    assert(spaces[0].focus == right->ax);
    // Repeating the binding at its destination must preserve the return target.
    runBinding(&follow);
    assert(layoutCount == layouts + 1 && current == 1 && previous == 0);
    assert(selected() == 0 && wins[0].leaf == tile && spaces[0].focus == right->ax);
    command("workspace-back-and-forth");
    assert(current == 0 && selected() == 1 && !right->hidden && wins[0].hidden);
    assert(CGRectEqualToRect(right->last, displays[0]));
    command("layout floating");
    CGRect floating = right->floatingFrame;
    runBinding(&follow);
    assert(current == 1 && selected() == 1 && !right->hidden);
    assert(CGRectEqualToRect(right->last, floating));
    while (n)
        drop(n - 1);
}

// Drive the delayed verifier without sleeping or talking to a real process.
static void observeSize(double width, double height) {
    for (int i = 0; i < n; i++)
        wins[i].checkFrame = i == 0;
    sampleFrame = wins[0].last;
    sampleFrame.size = CGSizeMake(width, height);
    sampleWindow = wins[0].ax;
    verifyFrames();
    sampleWindow = NULL;
}
static void manualTests(void) {
    CGRect screen = CGRectMake(-1001, 21, 1001, 801);
    CGRect original = CGRectMake(-700, 100, 400, 300);
    CGRect expected[] = {CGRectMake(-1001, 21, 500, 801),
                         CGRectMake(-501, 21, 501, 801),
                         CGRectMake(-1001, 21, 1001, 400),
                         CGRectMake(-1001, 421, 1001, 401),
                         CGRectMake(-1001, 21, 500, 400),
                         CGRectMake(-501, 21, 501, 400),
                         CGRectMake(-1001, 421, 500, 401),
                         CGRectMake(-501, 421, 501, 401),
                         screen,
                         CGRectMake(-701, 272, 400, 300),
                         CGRectZero,
                         CGRectMake(-750, 60, 500, 380),
                         CGRectMake(-650, 140, 300, 220)};
    for (int k = 0; k <= ManualShrink; k++)
        if (k != ManualRestore)
            assert(CGRectEqualToRect(manualTarget(k, original, screen), expected[k]));
    assert(CGRectEqualToRect(manualTarget(ManualGrow, screen, screen), screen));
    CGRect a = manualTarget(ManualLeftThird, original, screen);
    CGRect b = manualTarget(ManualMiddleThird, original, screen);
    CGRect c = manualTarget(ManualRightThird, original, screen);
    assert(a.size.width == 333 && b.size.width == 334 && c.size.width == 334);
    assert(CGRectGetMaxX(a) == b.origin.x && CGRectGetMaxX(b) == c.origin.x && CGRectGetMaxX(c) == 0);
    for (int i = 0; i < 8; i++) {
        double a = i * M_PI / 4;
        CGPoint step = CGPointMake(13 * cos(a), 13 * sin(a));
        assert(throwDirection(step, 12, true) == i);
        assert(throwDirection(step, 24, true) == -1);
        step.x *= 6;
        step.y *= 6;
        assert(throwDirection(step, 12, true) == i + 8);
        assert(throwDirection(step, 12, false) == i);
    }
    assert(throwDirection(CGPointZero, 6, true) == -1);
    assert(throwDirection(CGPointMake(12, 0), 12, true) == 0);
    assert(throwDirection(CGPointMake(-60, 0), 12, true) == 12);
    assert(snapZoneAt(CGPointMake(-1000, 23), screen, 12) == SnapTopLeft &&
           snapAreas.actions[SnapTopLeft] == SnapActTopLeft);
    assert(snapZoneAt(CGPointMake(-1, 821), screen, 12) == SnapBottomRight &&
           snapAreas.actions[SnapBottomRight] == SnapActBottomRight);
    assert(snapZoneAt(CGPointMake(-500, 22), screen, 12) == SnapTop && snapAreas.actions[SnapTop] == SnapActMaximize);
    assert(snapZoneAt(CGPointMake(-600, 140), screen, 12) == SnapZoneCount);
    assert(snapZoneAt(CGPointMake(-1, 500), screen, 12) == SnapRight &&
           snapAreas.actions[SnapRight] == SnapActRightHalf);
    CGRect small = CGRectMake(0, -200, 300, 200);
    assert(CGRectEqualToRect(displayTarget(original, screen, small), small));
}
static void activationFollowTest(void) {
    assert(load("tests/fixtures/latency.toml", &cfg));
    current = previous = 0;
    memset(spaces, 0, sizeof spaces);
    addWindow();
    addWindow();
    wins[1].ws = 1;
    wins[0].minimized = false;
    wins[1].minimized = false;
    layout();
    manualFocus = wins[1].ax;
    followActivation(wins[1].pid);
    assert(current == 1 && previous == 0 && spaces[1].focus == wins[1].ax);
    // Minimized or foreign-desktop windows must not steal the active workspace.
    wins[0].minimized = true;
    manualFocus = wins[0].ax;
    followActivation(wins[0].pid);
    assert(current == 1);
    wins[0].minimized = false;
    wins[0].desktop = activeDesktop + 1;
    followActivation(wins[0].pid);
    assert(current == 1);
    manualFocus = NULL;
    while (n)
        drop(n - 1);
}
static void pauseTests(void) {
    manualTests();
    assert(load("tests/fixtures/latency.toml", &cfg));
    current = 0;
    memset(spaces, 0, sizeof spaces);
    addWindow();
    addWindow();
    layout();
    recordFocus(0);
    Node *preserved = wins[0].leaf;
    CGRect initial = wins[0].last;
    setWorkspaceLayout(0, LayoutManual);
    assert(manualPlacement() && !tilingPaused && !scrollMode());
    int freeWrites = writes;
    command("resize width +50");
    layout();
    assert(writes == freeWrites && wins[0].leaf == preserved);
    sampleWindow = manualFocus = wins[0].ax;
    sampleFrame = CGRectMake(65, 45, 320, 240);
    manualTile(ManualLeft);
    assert(writes > freeWrites);
    manualFocus = sampleWindow = NULL;
    switchTo(1);
    assert(!manualPlacement());
    switchTo(0);
    setTilingPaused(true);
    setTilingPaused(false);
    assert(manualPlacement() && !tilingPaused);
    setWorkspaceLayout(0, LayoutTiling);
    assert(!manualPlacement() && wins[0].leaf == preserved && CGRectEqualToRect(initial, wins[0].last));
    recordFocus(0);
    command("resize width +30");
    CGRect tiled = wins[0].last;
    suspendWindowChecks(true);
    int priorWrites = writes;
    observeSize(tiled.size.width, 100);
    assert(!checkPending && writes == priorWrites);
    wins[0].checkFrame = false;
    checkLater(&wins[0]);
    assert(!wins[0].checkFrame && !checkPending);
    suspendWindowChecks(false);
    environmentChanged();
    assert(wins[0].checkFrame && checkPending);
    observeSize(tiled.size.width, tiled.size.height);
    assert(!checkPending && writes == priorWrites);
    int observer;
    watches[nw++] = (Watch){.pid = wins[0].pid, .observer = (AXObserverRef)&observer};
    CFStringRef moves[] = {kAXMovedNotification, kAXWindowMovedNotification};
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < n; i++)
            wins[i].checkFrame = false;
        sampleWindow = wins[0].ax;
        sampleFrame = CGRectOffset(tiled, 40, 0);
        int prior = writes;
        event((AXObserverRef)&observer, sampleWindow, moves[k], NULL);
        assert(wins[0].checkFrame);
        verifyFrames();
        assert(writes == prior + 1 && CFEqual(lastWrite, kAXPositionAttribute));
        sampleFrame = tiled;
        verifyFrames();
        sampleWindow = NULL;
    }
    watches[--nw] = (Watch){0};
    Node *leaf = wins[0].leaf;
    double weight = leaf->weight;
    int before = writes;
    setTilingPaused(true);
    observeSize(320, 240);
    command("resize width +50");
    command("layout floating");
    command("undo");
    layout();
    assert(writes == before && !wins[0].floating && leaf->weight == weight);
    sampleWindow = wins[0].ax;
    screenCount = 2;
    // Straddle both displays, with more of the window on the second.
    sampleFrame = CGRectMake(-200, 60, 320, 240);
    CGRect other = wins[1].last;
    recordFocus(1);
    manualFocus = wins[0].ax;
    sampleFrame = CGRectMake(-800, 100, 320, 240);
    assert(manualTile(ManualNextDisplay));
    assert(CGRectContainsRect(CGRectMake(0, 0, 1000, 800), wins[0].last));
    sampleFrame = wins[0].last;
    assert(manualTile(ManualPreviousDisplay));
    assert(CGRectContainsRect(CGRectMake(-900, -200, 900, 1200), wins[0].last));
    sampleFrame = CGRectMake(-200, 60, 320, 240);
    manualTile(ManualBottomRight);
    assert(CGRectEqualToRect(wins[0].last, CGRectMake(-450, 400, 450, 600)));
    assert(CGRectEqualToRect(wins[1].last, other) && leaf->weight == weight);
    CGRect dragged = sampleFrame;
    // No visible intersection must preserve the previous restore target.
    sampleFrame = CGRectMake(-1800, 60, 320, 240);
    before = writes;
    manualTile(ManualCenter);
    assert(writes == before && CGRectEqualToRect(wins[0].manualPrevious, dragged));
    sampleFrame = wins[0].last;
    manualTile(ManualBottomRight);
    manualTile(ManualRestore);
    manualFocus = NULL;
    assert(CGRectEqualToRect(wins[0].last, dragged));
    assert(CGRectIsEmpty(wins[0].manualPrevious));
    screenCount = 1;
    sampleFrame = CGRectMake(40, 60, 320, 240);
    command("workspace 2");
    assert(current == 1 && wins[0].hidden && wins[1].hidden);
    // Resume and pause elsewhere before revisiting the manually positioned window.
    setTilingPaused(false);
    setTilingPaused(true);
    command("workspace 1");
    assert(!current && !wins[0].hidden && CGRectEqualToRect(wins[0].last, sampleFrame));
    sampleWindow = NULL;
    setTilingPaused(false);
    assert(wins[0].leaf == leaf && leaf->weight == weight && CGRectEqualToRect(wins[0].last, tiled));
    setTilingPaused(true);
    addWindow();
    before = writes;
    layout();
    assert(writes == before && !wins[2].touched);
    setTilingPaused(false);
    assert(wins[2].leaf && wins[2].touched);
    while (n)
        drop(n - 1);
}
static void minimumTests(void) {
    // A smaller observation releases only the affected axis.
    Window probe = {.leaf = &(Node){0}, .last = CGRectMake(0, 0, 100, 100), .candidate = CGSizeMake(200, 300)};
    assert(learnMinimum(&probe, probe.candidate));
    assert(CGSizeEqualToSize(probe.minimum, CGSizeMake(200, 300)));
    probe.settled = true;
    probe.last.size = probe.minimum;
    probe.candidate = CGSizeZero;
    Window other = probe;
    assert(learnMinimum(&probe, CGSizeMake(150, 300)));
    assert(CGSizeEqualToSize(probe.minimum, CGSizeMake(0, 300)));
    assert(learnMinimum(&other, CGSizeMake(200, 250)));
    assert(CGSizeEqualToSize(other.minimum, CGSizeMake(200, 0)));

    current = 0;
    screenCount = 3;
    memset(spaces, 0, sizeof spaces);
    assert(load("tests/fixtures/latency.toml", &cfg));
    for (int i = 0; i < 3; i++)
        addWindow();
    layout();
    Window *w = wins;
    recordFocus(0);
    failKey = kAXSizeAttribute;
    observeSize(w->last.size.width, 799);
    failKey = NULL;
    observeSize(w->last.size.width, 799);
    assert(!w->clampedHeight);
    observeSize(w->last.size.width, 800);
    observeSize(w->last.size.width, 453);
    observeSize(w->last.size.width, 799);
    assert(!w->clampedHeight && w->last.size.height == 800);
    observeSize(w->last.size.width, 799);
    int settledWrites = writes;
    layout();
    assert(w->last.size.height == 799 && writes == settledWrites);
    environmentChanged();
    layout();
    assert(w->last.size.height == 800 && !w->clampedHeight);
    command("resize width -2000");
    assert(w->last.size.width == 1);
    int before = writes;
    primaryDown = true;
    observeSize(200, 800);
    observeSize(230, 800);
    assert(writes == before && w->checkFrame && !w->corrected && !w->minimum.width);
    primaryDown = false;
    observeSize(240, 800);
    assert(!w->minimum.width && writes == before + 1);
    observeSize(241, 800); // Unstable evidence must not become a floor.
    assert(!w->minimum.width && writes == before + 1);
    observeSize(1, 800);
    failKey = kAXSizeAttribute;
    observeSize(240, 800);
    failKey = NULL;
    observeSize(240, 800);
    assert(!w->minimum.width);
    observeSize(1, 800);
    observeSize(240, 800);
    observeSize(240, 800);
    assert(w->minimum.width == 240 && w->last.size.width == 240);
    assert(wins[1].last.origin.x == 240 && CGRectGetMaxX(wins[2].last) == 1000);
    before = writes;
    command("resize width -12");
    layout();
    assert(before == writes);
    observeSize(260, 800);
    observeSize(260, 800);
    assert(w->minimum.width == 260 && wins[1].last.origin.x == 260);
    observeSize(180, 800);
    assert(!w->minimum.width && w->last.size.width == 1);
    observeSize(180, 800);
    observeSize(180, 800);
    assert(w->minimum.width == 180 && w->last.size.width == 180);
    const char *batch[] = {"resize width -2000", "resize width +30", "resize width -30"};
    before = writes;
    runResizes(batch, 3);
    assert(w->last.size.width == 180 && writes == before);
    assert(!learnMinimum(w, CGSizeMake(NAN, 350)));
    assert(!learnMinimum(w, CGSizeMake(INFINITY, 350)));

    // A provider reporting a fractional excess after every write cannot
    // ratchet the entire workspace upward indefinitely.
    for (int i = 0; i < 6; i++)
        observeSize(w->last.size.width + 0.5, 800);
    before = writes;
    for (int i = 0; i < 10; i++)
        observeSize(w->last.size.width + 0.5, 800);
    assert(writes == before && w->last.size.width == 182);
    observeSize(182, 800);

    // A floor consumes only its deficit. Other siblings retain their 1:2 ratio.
    w->leaf->weight = 1;
    wins[1].leaf->weight = 2;
    wins[2].leaf->weight = 4;
    w->minimum.width = 400;
    layout();
    assert(w->last.size.width == 400 && wins[1].last.size.width == 200 && wins[2].last.size.width == 400 &&
           w->leaf->weight == 1);
    wins[1].minimum.width = 300;
    layout();
    assert(wins[1].last.size.width == 300 && wins[2].last.size.width == 300);
    wins[2].minimum.width = 290;
    cfg.x = 20;
    cfg.left = cfg.right = 30;
    layout();
    assert(w->last.origin.x == 10 && wins[1].last.origin.x == 410 && CGRectGetMaxX(wins[2].last) == 1000);
    cfg.x = cfg.left = cfg.right = 0;
    spaces[0].screen = 1;
    layout();
    assert(w->last.origin.x == -900 && CGRectGetMaxX(wins[2].last) == 0);
    assert(wins[1].last.size.width == 300 && wins[2].last.size.width == 290);
    before = writes;
    layout();
    assert(writes == before);
    spaces[0].screen = 2;
    layout();
    assert(w->last.origin.x == 1000 && !CGRectIntersectsRect(w->last, wins[1].last));
    assert(CGRectGetMaxX(wins[2].last) == 2440);
    wins[1].minimized = true;
    layout();
    assert(CGRectGetMinX(wins[2].last) == CGRectGetMaxX(w->last));
    wins[1].minimized = false;
    spaces[0].screen = 0;

    // A vertical group needs the maximum width and the sum of the heights.
    Node *group = wrap(w->leaf, true);
    assert(group);
    detach(wins[1].leaf);
    insertNode(group, NULL, wins[1].leaf);
    wins[1].minimum = CGSizeMake(570, 350);
    w->minimum.height = 450;
    layout();
    assert(w->last.size.width == 570 && wins[1].last.size.width == 570);
    assert(w->last.size.height == 450 && wins[1].last.origin.y == 450);
    assert(wins[2].last.size.width == 430);
    group->accordion = true;
    layout();
    assert(group->minimum.height == 450);
    // Minimizing the widest child must release its floor through both levels.
    wins[1].minimized = true;
    layout();
    assert(group->minimum.width == 400 && spaces[0].root.minimum.width == 690);
    assert(w->last.size.width == 400 && wins[2].last.size.width == 600);
    wins[1].minimized = false;
    layout();
    assert(group->minimum.width == 570 && spaces[0].root.minimum.width == 860);
    assert(w->last.size.width == 570 && wins[2].last.size.width == 430);
    group->accordion = false;
    w->minimum.height = 950;
    layout();
    assert(w->last.size.height == 950);
    before = writes;
    layout();
    assert(writes == before);
    while (n)
        drop(n - 1);
    screenCount = 1;
    puts("Passed constraint learning, redistribution, nesting and impossible display fits");
}

static void subscribeRetryTest(void) {
    pid_t self = getpid();
    mockSubscribe = true;
    subscribeError = kAXErrorCannotComplete;
    assert(!subscribeApp(NULL, 1));
    observe(self);
    assert(nw == 1 && watches[0].pid == self && !watches[0].appSubscribed);
    subscribeError = kAXErrorNotificationAlreadyRegistered;
    assert(subscribeApp(NULL, 1));
    subscribeError = kAXErrorSuccess;
    observe(self);
    assert(nw == 1 && watches[0].appSubscribed);
    forget(self);
    assert(nw == 0);
    mockSubscribe = false;
}
static void faultTests(void) {
    current = 0;
    memset(spaces, 0, sizeof spaces);
    addWindow();
    Window *w = wins;
    CGRect target = CGRectMake(10, 10, 600, 500);
    failKey = kAXPositionAttribute;
    assert(!place(w, target));
    failKey = NULL;
    int before = writes;
    restore();
    assert(writes == before + 2);
    denied = true;
    assert(!place(w, target));
    restore();
    assert(w->touched);
    denied = false;
    restore();
    assert(!w->touched && CGRectEqualToRect(w->last, w->original));
    failKey = kAXSizeAttribute;
    assert(!place(w, target));
    failKey = NULL;
    before = writes;
    assert(place(w, target) && writes > before);
    layout();
    switchTo(1);
    screenCount = 0;
    environmentChanged();
    layout();
    screenCount = 1;
    before = writes;
    layout();
    assert(writes == before + 1 && w->hidden);
    switchTo(0);
    cfg.flatten = false;
    addWindow();
    addWindow();
    layout();
    raiseWindow(1);
    command("join-with right");
    wins[2].minimized = true;
    layout();
    drop(1); // A hotkey can arrive before the scheduled layout.
    raiseWindow(0);
    command("move right");
    wins[1].minimized = false;
    command("flatten-workspace-tree");
    for (int i = 0; i < WINDOWS * 2; i++)
        command(spaces[0].root.vertical ? "move right" : "move down");
    int depth = 0;
    for (Node *x = wins[1].leaf; x->parent; x = x->parent)
        depth++;
    assert(depth == WINDOWS && !wrap(wins[1].leaf, true));
    while (n)
        drop(n - 1);
}

static void stress(void) {
    const char *commands[] = {"undo",
                              "redo",
                              "join-with left",
                              "join-with up",
                              "join-with right",
                              "join-with down",
                              "split horizontal",
                              "split opposite",
                              "focus left",
                              "focus right",
                              "focus up",
                              "focus down",
                              "swap dfs-next",
                              "swap --swap-focus --wrap-around dfs-prev",
                              "move left",
                              "move down",
                              "move right",
                              "move up",
                              "layout h_tiles",
                              "layout v_accordion",
                              "layout floating tiling",
                              "resize smart +50",
                              "resize width -31",
                              "resize smart-opposite -80",
                              "fullscreen",
                              "balance-sizes",
                              "flatten-workspace-tree",
                              "workspace 1",
                              "workspace 2",
                              "move-node-to-workspace 2",
                              "move-node-to-workspace 1"};
    const char *seed = getenv("ORBIT_SOAK");
    int steps = seed ? 500000 : 2500;
    srand(seed ? (unsigned)strtoul(seed, NULL, 10) : 418);
    for (int pass = 0; pass < 4; pass++) {
        cursor = editCount = 0;
        cfg.opposite = pass & 1;
        cfg.flatten = pass & 2;
        for (int i = 0; i < 12; i++)
            addWindow();
        layout();
        for (int step = 0; step < steps; step++) {
            const char *cmd = commands[rand() % (sizeof commands / sizeof *commands)];
            assert(valid(&cfg, cmd));
            command(cmd);
            if (step % 25 == 0) {
                drop(rand() % n);
                addWindow();
                layout();
            }
            int total = 0;
            for (int j = 0; j < cfg.n; j++)
                total += checkTree(&spaces[j].root, j);
            for (int j = 0; j < n; j++)
                if (wins[j].leaf)
                    total--;
            assert(total == 0);
        }
        while (n)
            drop(n - 1);
    }
    printf("Passed %d randomized tree operations across four normalization settings\n", steps * 4);
}
static void checkFullDiscovery(void) {
    assert(!n && !nw);
    tilingPaused = true;
    while (n < WINDOWS)
        addWindow();
    missingWindow = CFRetain(wins[0].ax);
    for (int i = 0; i < 2; i++)
        watches[nw++] = (Watch){.pid = wins[i].pid, .dirty = true};
    refresh();
    // Re-observing a reused PID may swap the last watch into the first slot.
    // Both watches must have completed discovery before that can happen.
    assert(n == WINDOWS - 1 && fullScans == 2 && scansAtSchedule == 2);
    assert(watches[0].dirty && !watches[1].dirty && watches[1].pid == wins[0].pid);
    CFRelease(missingWindow);
    missingWindow = NULL;
    while (n)
        drop(n - 1);
    nw = 0;
    tilingPaused = false;
}
static void checkObserverReplacement(void) {
    // Stand-ins are compared by identity only. Simulate a PID reused before delivery.
    assert(!n && !nw);
    int old, currentObserver;
    watches[nw++] = (Watch){.pid = 42, .observer = (AXObserverRef)&currentObserver, .started = 200};
    event((AXObserverRef)&old, NULL, kAXWindowCreatedNotification, NULL);
    assert(!watches[0].dirty && watchedStart(42) == 200);
    event(watches[0].observer, NULL, kAXWindowCreatedNotification, NULL);
    assert(watches[0].dirty);
    watches[--nw] = (Watch){0};
}
static void checkDiscovery(void) {
    CGRect target = CGRectMake(1, 2, 3, 4), actual;
    bool mini;
    singles = 0;
    AXValueRef rect = AXValueCreate(kAXValueCGRectType, &target);
    AXError timeout = kAXErrorCannotComplete;
    AXValueRef failure = AXValueCreate(kAXValueAXErrorType, &timeout);
    const void *slots[] = {kAXStandardWindowSubrole, kCFBooleanFalse, rect, kCFBooleanTrue};
    CFMutableArrayRef array = CFArrayCreateMutable(NULL, 4, NULL);
    for (int i = 0; i < 4; i++)
        CFArrayAppendValue(array, slots[i]);
    reply = array;
    assert(discover(NULL, &actual, &mini) && mini && CGRectEqualToRect(actual, target) && !singles);
    CGRect placeholder = CGRectMake(NAN, 2, 0, 4);
    AXValueRef broken = AXValueCreate(kAXValueCGRectType, &placeholder);
    CFArraySetValueAtIndex(array, 2, broken);
    assert(discover(NULL, &actual, &mini) && mini && CGRectEqualToRect(actual, CGRectMake(-300, 80, 200, 400)));
    CFArraySetValueAtIndex(array, 2, rect);
    CFRelease(broken);
    assert(!usableFrame(CGRectZero) && !usableFrame(CGRectMake(0, 0, INFINITY, 4)));
    singles = 0;
    CFArraySetValueAtIndex(array, 1, kCFBooleanTrue);
    assert(!discover(NULL, &actual, &mini) && !singles);
    // A timeout in any slot rules out immediate individual reads.
    for (int i = 0; i < 4; i++) {
        CFArraySetValueAtIndex(array, i, failure);
        assert(!discover(NULL, &actual, &mini) && !singles);
        CFArraySetValueAtIndex(array, i, slots[i]);
    }
    CFArraySetValueAtIndex(array, 1, kCFNull);
    assert(discover(NULL, &actual, &mini) && mini && singles == 1 && CGRectEqualToRect(actual, target));
    CFArraySetValueAtIndex(array, 1, kCFBooleanFalse);
    CFArraySetValueAtIndex(array, 3, kCFNull);
    singles = 0;
    assert(discover(NULL, &actual, &mini) && !mini && singles == 1);
    CFRelease(reply);
    reply = NULL;
    CFRelease(rect);
    CFRelease(failure);
    singles = 0;
    batchError = kAXErrorAPIDisabled;
    assert(!discover(NULL, &actual, &mini) && !singles);
    batchError = kAXErrorNotImplemented;
    assert(discover(NULL, &actual, &mini) && !mini && singles);
}
int main(int argc, char **argv) {
    if (argc == 2)
        checkNumbers(argv[1]);

    checkObserverReplacement();
    addWindow();
    sampleWindow = wins[0].ax;
    wins[0].touched = true;
    screenCount = 3;
    sampleFrame = wins[0].original = CGRectMake(-800, -120, 300, 220);
    sampleFullscreen = true;
    assert(restoreForDisable() && !writes);
    sampleFullscreen = false;
    sampleMinimized = true;
    assert(restoreForDisable() && !writes);
    sampleMinimized = false;
    wins[0].hidden = true;
    denied = true;
    assert(!restoreForDisable() && wins[0].touched);
    denied = false;
    assert(restoreForDisable());
    screenCount = 1;
    assert(!restoreForDisable()); // Provider acknowledged a move but stayed on the disconnected screen.
    sampleFrame.origin = CGPointZero;
    assert(restoreForDisable());
    sampleWindow = NULL;
    releaseTracking();
    suspendWindowChecks(false);
    writes = 0;
    checkFullDiscovery();
    if (getenv("ORBIT_SCROLL_SCALE")) {
        stripScale();
        return 0;
    }
    stripTests();
    masterTests();
    sessionTests();
    historyTests();
    gestureTests();
    checkDiscovery();
    CGRect fallback;
    assert(frame(NULL, &fallback) && CGRectEqualToRect(fallback, CGRectMake(-300, 80, 200, 400)));
    sampleWindow = AXUIElementCreateApplication(getpid());
    sampleFrame = CGRectZero;
    assert(!frame(sampleWindow, &fallback) && CGRectEqualToRect(fallback, CGRectMake(-300, 80, 200, 400)));
    CFRelease(sampleWindow);
    sampleWindow = NULL;
    CGRect a = CGRectMake(0, 0, 100, 80);
    assert(layoutSlice(a, false, 10, 40).size.width == 40);
    assert(layoutSlice(a, true, 20, 30).origin.y == 20);
    memset(&cfg, 0xff, sizeof cfg); // Loading must reset all active fields.
    assert(load("tests/fixtures/example.toml", &cfg));
    assert(cfg.binds[0].key == kVK_ANSI_1 && cfg.binds[0].mods == optionKey);
    assert(cfg.binds[1].mods == (shiftKey | optionKey) && cfg.binds[3].count == 2);
    assert(space(&cfg, "2") == 1 && space(&cfg, "3") == -1);

    n = 3;
    for (int i = 0; i < n; i++)
        wins[i] = (Window){.ax = AXUIElementCreateApplication(i + 1), .pid = i + 1, .original = a};
    for (int i = 0; i < n; i++)
        wins[i].application = CFRetain(wins[i].ax);
    assert(find(wins[1].ax, 2) == 1 && find(wins[1].ax, 0) == 1);
    assert(find(wins[1].ax, 1) == -1);
    wins[2].minimized = true;
    layout();
    assert(wins[0].last.size.width == 500);
    int initial = writes;
    layout();
    assert(writes == initial);
    command("focus right");
    assert(selected() == 1);
    command("move-node-to-workspace 2");
    assert(!wins[1].leaf && wins[1].spare);
    assert(wins[1].hidden && wins[0].last.size.width == 1000);
    command("workspace 2");
    assert(!strcmp(shown, "2") && wins[0].hidden && !wins[1].hidden && selected() == 1);
    command("workspace-back-and-forth");
    assert(!strcmp(shown, "1") && current == 0 && !wins[0].hidden && wins[1].hidden);
    command("workspace --wrap-around prev");
    assert(current == 1);
    command("workspace --wrap-around next");
    assert(current == 0);
    // Skip empty middle and minimized-only workspaces when cycling.
    cfg.n = 4;
    wins[1].ws = 2;
    wins[2].ws = 3;
    wins[2].minimized = true;
    assert(adjacentOccupied(1) == 2 && adjacentOccupied(-1) == 2);
    current = 2;
    assert(adjacentOccupied(1) == 0 && adjacentOccupied(-1) == 0);
    wins[0].minimized = true;
    assert(adjacentOccupied(1) == 2 && adjacentOccupied(-1) == 2);
    wins[0].minimized = false;
    current = 0;
    wins[1].ws = 1;
    wins[2].ws = 0;
    cfg.n = 2;
    for (int k = 0; k < 1000; k++) {
        switchTo(1);
        switchTo(0);
    }
    assert(selected() == 0 && !wins[0].hidden && wins[1].hidden);
    restore();
    assert(!wins[1].hidden && wins[2].minimized);
    wins[1].ws = 0;
    wins[2].minimized = false;
    raiseWindow(0);
    raiseWindow(2);
    raiseWindow(1);
    drop(1);
    assert(selected() == 1);
    forget(wins[1].pid);
    assert(n == 1 && selected() == 0);
    while (n)
        drop(n - 1);
    for (int i = 0; i < 6; i++)
        addWindow();
    layout();
    for (int i = 0; i < n; i += 2)
        wins[i].pid = 42;
    spaces[current].focus = wins[3].ax;
    forget(42);
    assert(n == 3 && selected() == 1 && checkTree(&spaces[current].root, current) == 3);
    for (int i = 0; i < n; i++)
        assert(wins[i].pid == 100001 + 2 * i && wins[i].leaf->index == i);
    while (n)
        drop(n - 1);
    treeTests();
    forgetGroupTest();
    inactiveCollapseTest();
    flattenReloadTest();
    displayTests();
    unlinkTests();
    attachmentTest();
    for (int count = 6; count <= 8; count++) {
        resizeBurstTest(false, count);
        resizeBurstTest(true, count);
    }
    membershipTests();
    desktopTests();
    latencyTests();
    activationFollowTest();
    pauseTests();
    minimumTests();
    faultTests();
    subscribeRetryTest();
    stress();
    puts("Passed shortcut, geometry, focus, switching, movement, write suppression and restore tests");
    return 0;
}
