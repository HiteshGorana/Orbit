#pragma once
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SPACES 32
#define WINDOWS 512
#define KEYS 256
#define ACTIONS 12
typedef struct {
    char mode[32], cmd[ACTIONS][160];
    unsigned key, mods;
    int count;
} Binding;
typedef struct {
    char app[256], title[128], workspace[32], layout[16];
    bool disabled;
} WindowRule;
typedef struct {
    int ruleCount, borderWidth;
    bool dragTiles;
    WindowRule rules[64];
    int persistent, count, n, left, right, top, bottom, x, y, pad;
    char names[SPACES][32];
    bool vertical, accordion, automatic, flatten, opposite;
    // Only the first count bindings are initialized and copied on reload.
    Binding binds[KEYS];
} Config;
extern Config cfg;
const char *bindingKeyName(unsigned key);
const char *starterConfig(void);
bool load(const char *path, Config *out);
const char *saveWindowRules(const char *file, Config *active, const WindowRule *rules, int count);
bool focusedRule(WindowRule *rule, char *suggestion, size_t size);
int space(const Config *c, const char *name);
bool valid(const Config *c, const char *cmd);
void runBinding(const Binding *binding);
void endResize(void);
void runResizes(const char **commands, int count);
void command(const char *cmd);
CFDataRef saveSession(void);
CFPropertyListRef saveDesktops(void);
void loadSession(CFPropertyListRef data);
void refresh(void);
typedef enum {
    ManualLeft,
    ManualRight,
    ManualTop,
    ManualBottom,
    ManualTopLeft,
    ManualTopRight,
    ManualBottomLeft,
    ManualBottomRight,
    ManualMaximize,
    ManualCenter,
    ManualRestore,
    ManualGrow,
    ManualShrink,
    ManualLeftThird,
    ManualMiddleThird,
    ManualRightThird,
    ManualPreviousDisplay,
    ManualNextDisplay,
    ManualCount
} ManualAction;
typedef enum {
    SnapTopLeft,
    SnapTop,
    SnapTopRight,
    SnapLeft,
    SnapRight,
    SnapBottomLeft,
    SnapBottom,
    SnapBottomRight,
    SnapZoneCount
} SnapZone;
typedef enum {
    SnapActNone,
    SnapActLeftHalf,
    SnapActRightHalf,
    SnapActTopHalf,
    SnapActBottomHalf,
    SnapActTopLeft,
    SnapActTopRight,
    SnapActBottomLeft,
    SnapActBottomRight,
    SnapActLeftThird,
    SnapActCenterThird,
    SnapActRightThird,
    SnapActLeftTwoThirds,
    SnapActRightTwoThirds,
    SnapActMaximize,
    SnapActCenter,
    SnapActCustom,
    SnapActCount
} SnapAction;
typedef struct {
    bool enabled, haptics, animate, assist;
    int distance;
    unsigned modifier;
    uint8_t actions[SnapZoneCount];
    CGRect custom[SnapZoneCount];
} SnapAreasConfig;
typedef struct {
    CGWindowID wid;
    CGRect target;
    CGRect display;
    SnapAction action;
} SnapEvent;
extern SnapAreasConfig snapAreas;
extern void (*snapFeedback)(bool show, bool haptic);
extern void (*snapAssistNotify)(SnapEvent event);
void snapAreasDefaults(SnapAreasConfig *out);
CGRect snapActionRatio(SnapAction action, CGRect custom);
CGRect snapActionFrame(SnapAction action, CGRect actual, CGRect screen, CGRect custom);
SnapZone snapZoneAt(CGPoint point, CGRect screen, int distance);
bool snapshotFrame(AXUIElementRef ax, CGRect *actual, CGWindowID *wid, CFStringRef *title, bool *minimized);
bool applySnapshotFrame(AXUIElementRef ax, CGRect before, CGRect target, CGRect area);
int displayForFrame(CGRect actual, const CGRect *list, int count);
CGRect manualTarget(ManualAction action, CGRect r, CGRect screen);
int throwDirection(CGPoint delta, double threshold, bool secondary);
AXUIElementRef copyThrowWindow(CGPoint point, CGRect *actual, CGRect *previous, pid_t *pid);
bool applyThrow(AXUIElementRef ax, CGRect target, bool restore, SnapAction assistAction, CGRect display);
bool snapWindowToRect(AXUIElementRef ax, CGRect target, CGRect display);
bool manualTile(ManualAction action);
CGPoint parkingCorner(const CGRect *list, int count);
AXUIElementRef copyFocusedWindow(void);
bool readWindowFrame(AXUIElementRef ax, CGRect *out);
typedef bool (*StashDragHandler)(AXUIElementRef, CGRect, CGPoint, unsigned, bool, CGRect *, const CGRect *, int);
extern StashDragHandler stashDrag;
bool snapPointerWithMods(CGEventType type, CGPoint point, unsigned mods);
bool snapPointer(CGEventType type, CGPoint point);
void cancelSnapDrag(void);
void resetSnapping(void);
extern bool tilingPaused;
void setTilingPaused(bool paused);
void suspendWindowChecks(bool suspended);
void environmentChanged(void);
void startDesktops(void);
const char *windowBundle(pid_t pid);
void updateTileOverlay(CGRect frame, bool preview);
void tilePointer(CGEventType type, CGPoint point);
void desktopChanged(void);
void restore(void);
extern uint64_t windowGeneration;
bool restoreForDisable(void);
void releaseTracking(void);
bool stopRecovery(void);
void indicator(const char *s);
typedef struct {
    int ws, appCount, windowCount;
    pid_t pids[8];
} WorkspaceEntry;
typedef struct {
    int ws, previous;
    pid_t pid;
    CGWindowID winID;
} WorkspaceOrigin;
int workspaceSnapshot(WorkspaceEntry *out, int capacity);
WorkspaceOrigin workspaceCaptureOrigin(void);
bool workspacePreviewTo(int target);
void workspaceRestoreOrigin(WorkspaceOrigin origin);
void workspaceFinishSwitch(int target, WorkspaceOrigin origin, bool raise);
bool workspaceMoveOriginAndFollow(int target, WorkspaceOrigin origin);
void mode(const char *name);
void reload(void);
void normalizeAll(void);

extern int current;
int screens(CGRect *rects);
void schedule(void);
void observe(pid_t pid);
void followActivation(pid_t pid);
void forget(pid_t pid);
bool startRecovery(void (*failed)(void));
void discardProcess(pid_t pid);
int recoveryWorker(void);
bool remember(pid_t pid, CGWindowID id, CGRect frame);
void discard(pid_t pid, CGWindowID id);
extern AXError _AXUIElementGetWindow(AXUIElementRef element, CGWindowID *identifier);

typedef struct {
    uint32_t token;
    pid_t pid;
    bool visible, focused;
} ScrollItem;
extern void (*scrollMap)(const ScrollItem *, int);
extern bool (*scrollMotion)(void);
CFStringRef copyScrollTitle(uint32_t token);
void scrollSelect(uint32_t source, uint32_t target);
void scrollPan(double delta);
int scrollRepeatLimit(const char *cmd);
void scrollRepeat(const char *cmd, int repeat);
int scrollMode(void);
// Stored workspace layout values. Keep the original three session IDs stable.
enum { LayoutTiling, LayoutSmart, LayoutCenter, LayoutManual, LayoutMaster, LayoutCount };
enum { MasterLeft, MasterRight, MasterTop, MasterBottom, MasterCentered, MasterCount };
int masterOrientation(int ws);
void setMasterLayout(int ws, int orientation);
bool manualPlacement(void);
int workspaceLayout(int ws);
void setWorkspaceLayout(int ws, int mode);
