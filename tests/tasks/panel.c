// Isolated foreground AppKit fixture. No manager startup, hotkeys or shared pasteboard.
#include <assert.h>
#include <sys/resource.h>
#include "orbit.h"
static OSStatus taskRegister(UInt32 key, UInt32 mods, EventHotKeyID token, EventTargetRef target, OptionBits flags,
                             EventHotKeyRef *ref) {
    (void)mods;
    (void)target;
    (void)flags;
    (void)token;
    *ref = (EventHotKeyRef)(uintptr_t)(key + 1);
    return noErr;
}
#define RegisterEventHotKey taskRegister
#define UnregisterEventHotKey(ref) ((void)(ref))
#define main managerMain
#include "main.c"
#undef main
#include "tiling/windows.c"

static id taskBoard, backdrop;
// Show system desktop pictures behind the live panel without changing the user's wallpaper.
static bool taskDark;
static id taskWallpapers[2];
static void taskWallpaper(void) {
    if (!taskWallpapers[taskDark])
        taskWallpapers[taskDark] = ONE(id, GET(CLS("NSImage"), "alloc"), "initWithContentsOfFile:", id,
                                       STR(taskDark ? "/System/Library/Desktop Pictures/Sonoma.heic"
                                                    : "/System/Library/Desktop Pictures/Mac Blue.heic"));
    id image = taskWallpapers[taskDark];
    assert(image);
    id view = ONE(id, CLS("NSImageView"), "imageViewWithImage:", id, image);
    ONE(void, view, "setImageScaling:", long, 1);
    ONE(void, backdrop, "setContentView:", id, view);
}
static void taskBackdrop(void) {
    CGRect frame = rect(tasks.ui.panel, "frame");
    frame.origin.y = CGRectGetMaxY(frame) - 430;
    frame.size.height = 430;
    backdrop = ((id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        GET(CLS("NSWindow"), "alloc"), sel_registerName("initWithContentRect:styleMask:backing:defer:"),
        CGRectInset(frame, -65, -50), 0, 2, NO);
    ONE(void, backdrop, "setHasShadow:", BOOL, NO);
    ONE(void, backdrop, "setLevel:", long, MSG(long, tasks.ui.panel, "level") - 1);
    taskWallpaper();
    ONE(void, backdrop, "orderFront:", id, NULL);
}

static id taskTestBoard(void) { return taskBoard; }
static void taskPump(double seconds) {
    uint64_t end = timerNow() + (uint64_t)(seconds * NSEC_PER_SEC), now;
    while ((now = timerNow()) < end)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (end - now) / 1e9, false);
}
static void taskShotOne(const char *name) {
    ONE(void, tasks.ui.fxView, "setNeedsDisplay:", BOOL, YES);
    ONE(void, tasks.editor, "setNeedsDisplay:", BOOL, YES);
    taskPump(.18);
    char cmd[512];
    CGRect frame = CGRectInset(rect(tasks.ui.panel, "frame"), -22, -20);
    assert(MSG(BOOL, tasks.ui.panel, "isVisible"));
    snprintf(cmd, sizeof cmd, "/usr/sbin/screencapture -x -R%.0f,%.0f,%.0f,%.0f build/tasks-review/%s-%s.png",
             frame.origin.x, CGDisplayBounds(CGMainDisplayID()).size.height - CGRectGetMaxY(frame), frame.size.width,
             frame.size.height, taskDark ? "dark" : "light", name);
    assert(!system(cmd));
}
static void taskAppearance(bool dark) {
    id appearance = ONE(id, CLS("NSAppearance"), "appearanceNamed:", id,
                        STR(dark ? "NSAppearanceNameDarkAqua" : "NSAppearanceNameAqua"));
    taskDark = dark;
    if (backdrop)
        taskWallpaper();
    ONE(void, tasks.ui.panel, "setAppearance:", id, appearance);
    refreshOrbitPanel(tasks.ui);
    taskLayout();
}
static void taskShot(const char *name) {
    taskAppearance(false);
    taskShotOne(name);
    taskAppearance(true);
    taskShotOne(name);
}
static void taskMenuShot(bool more) {
    CFRunLoopTimerRef timer =
        CFRunLoopTimerCreateWithHandler(NULL, CFAbsoluteTimeGetCurrent() + .35, 0, 0, 0, ^(CFRunLoopTimerRef t) {
          (void)t;
          id windows = GET(app, "windows");
          for (long i = 0; i < MSG(long, windows, "count"); i++) {
              id w = ONE(id, windows, "objectAtIndex:", long, i);
              if (w == backdrop || w == tasks.ui.panel || !MSG(BOOL, w, "isVisible") ||
                  rect(w, "frame").size.height < 110)
                  continue;
              char cmd[512];
              CGRect frame = rect(w, "frame");
              snprintf(cmd, sizeof cmd, "/usr/sbin/screencapture -x -R%.0f,%.0f,%.0f,%.0f build/tasks-review/%s-%s.png",
                       frame.origin.x, CGDisplayBounds(CGMainDisplayID()).size.height - CGRectGetMaxY(frame),
                       frame.size.width, frame.size.height, taskDark ? "dark" : "light",
                       more ? "more-menu" : "context-menu");
              assert(!system(cmd));
              break;
          }
          id ev = ((id (*)(id, SEL, long, CGPoint, unsigned long, double, long, id, id, id, BOOL,
                           unsigned short))objc_msgSend)(
              (id)CLS("NSEvent"),
              sel_registerName("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:"
                               "charactersIgnoringModifiers:isARepeat:keyCode:"),
              10, CGPointZero, 0, 0, MSG(long, tasks.ui.panel, "windowNumber"), NULL, STR("\033"), STR("\033"), NO,
              kVK_Escape);
          ((void (*)(id, SEL, id, BOOL))objc_msgSend)(app, sel_registerName("postEvent:atStart:"), ev, YES);
        });
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, (CFStringRef)NSEventTrackingRunLoopMode);
    taskMenu(CGPointMake(170, 120), more);
    CFRelease(timer);
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, tasks.ui.panel, "makeKeyAndOrderFront:", id, NULL);
    taskPump(.2);
}
static double taskNow(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e6; }
static void taskBench(int count) {
    FILE *file = fopen(tasks.path, "w");
    assert(file);
    for (int i = 0; i < count; i++)
        fprintf(file, "(%c) Release %d +Orbit @desk due:2026-12-25\n", 'A' + i % 26, i);
    assert(!fclose(file));
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    double start = taskNow();
    taskOpen(NULL, NULL, NULL);
    MSG(void, tasks.ui.panel, "displayIfNeeded");
    double openMS = taskNow() - start;
    assert((int)tasks.file.count == count);
    for (int i = 0; i < 15; i++)
        taskMove(1);
    assert(tasks.top == 6 && tasks.selected == 15);
    tasks.selected = tasks.top = 0;
    start = taskNow();
    for (int i = 0; i < 20; i++) {
        ONE(void, tasks.ui.searchField, "setStringValue:", id, STR(i % 2 ? "+Orbit release" : "@desk 99"));
        taskFilter();
        MSG(void, tasks.ui.panel, "displayIfNeeded");
    }
    double search = (taskNow() - start) / 20;
    taskPump(.15);
    clock_t cpu = clock();
    taskPump(1);
    double idle = 100. * (clock() - cpu) / CLOCKS_PER_SEC;
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    printf("%d rows, warm open %.2f ms, mean search %.2f ms, peak RSS %.1f MiB, idle CPU %.2f%%\n", count, openMS,
           search, usage.ru_maxrss / 1048576., idle);
    taskClose();
    MSG(void, pool, "drain");
}
int main(void) {
    char dir[] = "/tmp/orbit-tasks-XXXXXX";
    assert(mkdtemp(dir));
    snprintf(tasks.path, sizeof tasks.path, "%s/todo.txt", dir);
    snprintf(tasks.drafts, sizeof tasks.drafts, "%s/conflict.plist", dir);
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    app = GET(CLS("NSApplication"), "sharedApplication");
    ONE(BOOL, app, "setActivationPolicy:", long, 1);
    MSG(void, app, "finishLaunching");
    assert(load(NULL, &cfg));
    taskBoard = GET(CLS("NSPasteboard"), "pasteboardWithUniqueName");
    clip.pasteboardFn = taskTestBoard;
    ((BOOL (*)(id, SEL, id, id))objc_msgSend)(taskBoard, sel_registerName("setString:forType:"),
                                              STR("First +Orbit @mac\r\nSecond @home\n"),
                                              STR("public.utf8-plain-text"));
    assert(todoDate("2024-02-29") && !todoDate("2026-02-29") && !todoDate("2026-13-01"));
    taskOpen(NULL, NULL, NULL);
    taskAppearance(true);
    assert(!tasks.file.count && MSG(BOOL, tasks.ui.listView, "isAccessibilityElement"));
    taskBackdrop();
    tasks.animationsOff = false;
    taskShot("empty");
    char today[11], tomorrow[11], data[1024];
    todoDay(today, 0);
    todoDay(tomorrow, 1);
    snprintf(data, sizeof data,
             "# preserved\r\n\r\n(A) Ship Orbit 1.0 +Orbit @desk due:%s\r\n(B) Review pull request +Orbit "
             "@desk\r\nRecord demo +Orbit @home due:%s\r\nCall the dentist @phone\r\nPick up coffee +Home "
             "@errands\r\nx 2026-04-03 2026-04-01 Test export pri:Z extra:yes\r\nx Fix typo\r\nx Prepare notes\r\n",
             today, tomorrow);
    assert(todoWrite(tasks.path, &tasks.file, data));
    taskPump(.4);
    assert(tasks.file.active == 5 && tasks.file.completed == 3);
    todoFilter(&tasks.file, "(A) today +Orbit @desk ship", false);
    assert(tasks.file.active == 1);
    todoFilter(&tasks.file, "tomorrow", true);
    assert(tasks.file.active == 1);
    todoFilter(&tasks.file, "done", false);
    assert(!tasks.file.active && tasks.file.completed == 3);
    taskFilter();
    assert(MSG(long, GET(tasks.ui.listView, "accessibilityChildren"), "count") == 6);
    assert(ONE(BOOL, GET(tasks.plus, "accessibilityLabel"), "isEqualToString:", id, STR("New Task")));
    taskShot("populated");
    for (int i = 0; i < 2; i++) {
        taskAppearance(i);
        taskPump(.25);
        taskMenuShot(false);
        taskMenuShot(true);
    }
    taskKey(kVK_DownArrow, 0);
    assert(tasks.selected == 1);
    taskKey(kVK_UpArrow, 0);
    taskKey(kVK_ANSI_N, 1 << 20);
    taskShot("new-task");
    assert(MSG(BOOL, tasks.ui.panel, "isKeyWindow"));
    assert(GET(tasks.ui.panel, "firstResponder") == tasks.editor);
    assert(taskVoiceInsert(STR("(A) Ship Orbit 1.0 +Orbit @de")));
    assert(tasks.count == 1);
    assert(MSG(CFRange, tasks.editor, "selectedRange").length == 0);
    taskShot("autocomplete");
    taskKey(kVK_Tab, 0);
    assert(strstr(taskValue(tasks.editor), "@desk "));
    taskKey(kVK_Return, 1 << 17);
    assert(tasks.edit && tasks.file.count == 9);
    taskBack();
    taskKey(kVK_ANSI_Z, 1 << 20);
    assert(!strcmp(tasks.file.raw, data));
    taskBegin(NULL, "Schedule due:");
    assert(tasks.count == 4);
    taskShot("due-dates");
    taskBack();
    taskKey(kVK_Return, 0);
    assert(tasks.edit);
    taskShot("editing");
    taskKey(kVK_Escape, 0);
    assert(!strcmp(tasks.file.rows[5].completed, "2026-04-03"));
    assert(!strcmp(tasks.file.rows[5].created, "2026-04-01"));
    taskBegin(NULL, "(");
    assert(tasks.count == 26);
    taskMove(-1);
    taskAccept();
    assert(!strcmp(taskValue(tasks.editor), "(Z) "));
    taskBack();
    taskBegin(NULL, "+Or");
    assert(tasks.count == 1);
    taskAccept();
    taskBack();
    taskBegin(NULL, "");
    assert(taskVoiceInsert(STR("Voice input")));
    assert(!strcmp(taskValue(tasks.editor), "Voice input"));
    taskBack();
    taskDo(TaskRank + 'Z');
    assert(strstr(tasks.file.raw, "(Z) Ship Orbit"));
    taskDo(TaskUndo);
    taskDo(TaskDate + 7);
    char week[11];
    todoDay(week, 7);
    assert(strstr(tasks.file.raw, week));
    taskDo(TaskUndo);
    taskDo(TaskPick);
    assert(tasks.picking);
    taskKey(kVK_Escape, 0);
    taskLine(taskAt(0), 0, 172);
    assert(tasks.chips == 1 && !strcmp(tasks.filters[0], "+Orbit"));
    ONE(void, tasks.ui.searchField, "setStringValue:", id, STR("@desk"));
    taskFilter();
    assert(tasks.file.active == 2);
    taskShot("filtered");
    ONE(void, tasks.ui.searchField, "setStringValue:", id, STR(""));
    taskKey(kVK_Delete, 0);
    assert(!tasks.chips);
    taskKey(kVK_Return, 1 << 20);
    assert(tasks.file.completed == 4 && strstr(tasks.file.raw, "pri:A"));
    if (uiMotionEnabled())
        assert(tasks.closingText && tasks.gap == TaskRow);
    taskKey(kVK_ANSI_Z, 1 << 20);
    assert(!tasks.closingText && !strcmp(tasks.file.raw, data));
    taskKey(kVK_Return, 1 << 20);
    taskPump(.4);
    assert(!tasks.closingText && !tasks.gap);
    taskDo(TaskShow);
    taskShot("completed");
    Todo *finished = taskAt((int)tasks.file.active + 2);
    assert(finished && !strcmp(taskDisplay(finished), "Test export"));
    taskBegin(finished, finished->text);
    assert(strstr(taskValue(tasks.editor), "2026-04-01 Test export pri:Z extra:yes"));
    taskShot("completed-edit");
    taskBack();
    tasks.selected = (int)tasks.file.active + 1;
    taskDo(TaskCheck);
    assert(!strcmp(tasks.file.raw, data));
    tasks.selected = 0;
    double height = rect(tasks.ui.panel, "frame").size.height;
    taskDo(TaskCheck);
    if (uiMotionEnabled()) {
        assert(tasks.destination == (int)tasks.file.active + 1);
        assert(rect(tasks.ui.panel, "frame").size.height == height);
        assert(!strcmp(taskAt(tasks.top + tasks.destination)->text, tasks.closingText));
        assert(MSG(long, GET(tasks.ui.listView, "accessibilityChildren"), "count") == tasks.rows - 1);
        taskFilter();
        assert(!tasks.closingText && !tasks.gap);
    }
    taskDo(TaskUndo);
    taskDo(TaskAnimations);
    assert(tasks.animationsOff);
    tasks.selected = 0;
    taskDo(TaskCheck);
    assert(!tasks.closingText && tasks.file.completed == 4);
    taskDo(TaskAnimations);
    assert(!tasks.animationsOff);
    if (uiMotionEnabled()) {
        taskPump(.25);
        assert(!tasks.closingText);
    }
    taskDo(TaskUndo);
    assert(!tasks.closingText && !strcmp(tasks.file.raw, data));
    tasks.selected = 0;
    taskDo(TaskDelete);
    assert(tasks.file.count == 7);
    taskDo(TaskUndo);
    assert(!strcmp(tasks.file.raw, data));
    taskDo(TaskEdit);
    assert(taskVoiceInsert(STR(" draft")));
    FILE *other = fopen(tasks.path, "a");
    assert(other);
    fputs("External change\n", other);
    fclose(other);
    taskPump(.4);
    assert(tasks.error);
    assert(tasks.conflict && taskDraft());
    taskShot("conflict");
    taskSave("Stale", false);
    assert(tasks.edit);
    taskDo(TaskReload);
    assert(!tasks.edit && strstr(tasks.file.raw, "External change"));
    taskDo(TaskNew);
    assert(tasks.recovered && strstr(taskValue(tasks.editor), " draft"));
    other = fopen(tasks.path, "a");
    assert(other);
    fputs("Second change\n", other);
    fclose(other);
    taskPump(.35);
    assert(tasks.conflict);
    taskDo(TaskKeep);
    assert(tasks.recovered && !tasks.editing && tasks.edit && !tasks.conflict);
    taskKey(kVK_Return, 0);
    assert(!taskDraft() && strstr(tasks.file.raw, "Second change") && strstr(tasks.file.raw, " draft"));
    taskBegin(NULL, "First backup");
    taskConflict();
    taskDo(TaskReload);
    taskBegin(NULL, "Second backup");
    taskConflict();
    taskDo(TaskReload);
    taskDo(TaskNew);
    assert(!strcmp(taskValue(tasks.editor), "Second backup"));
    taskKey(kVK_Return, 0);
    taskDo(TaskNew);
    assert(!strcmp(taskValue(tasks.editor), "First backup"));
    taskKey(kVK_Return, 0);
    assert(!taskDraft());
    taskDo(TaskDuplicate);
    assert(tasks.undo);
    other = fopen(tasks.path, "a");
    assert(other);
    fputs("New external change\n", other);
    fclose(other);
    taskPump(.35);
    assert(!tasks.undo && strstr(tasks.file.raw, "New external change"));
    taskDo(TaskArchive);
    assert(!tasks.file.completed && strstr(tasks.file.raw, "# preserved\r\n\r\n"));
    char done[512];
    snprintf(done, sizeof done, "%s/done.txt", dir);
    TodoFile archive = {0};
    assert(todoRead(done, &archive) && archive.count == 3 && strstr(archive.raw, "extra:yes"));
    todoFree(&archive);
    assert(taskPaste());
    assert(strstr(tasks.file.raw, "First +Orbit @mac\nSecond @home"));
    taskDo(TaskUndo);
    assert(!strstr(tasks.file.raw, "First +Orbit"));
    taskBegin(NULL, "A very long task with several projects +Orbit +Personal @desk @home and a long description to "
                    "check clipping and horizontal scrolling");
    assert(tasks.editorHeight > 44);
    taskShot("wrapped");
    for (int i = 0; i < 5; i++)
        assert(taskVoiceInsert(STR(" Keep one task per file line and wrap longer descriptions. ")));
    assert(tasks.editorHeight > 86 && tasks.editorHeight <= 118);
    assert(rect(tasks.editor, "frame").size.height > rect(tasks.scroll, "frame").size.height);
    taskShot("long-task");
    size_t before = tasks.file.count;
    taskKey(kVK_Return, 0);
    assert(tasks.file.count == before + 1);
    ONE(void, backdrop, "orderOut:", id, NULL);
    MSG(void, backdrop, "release");
    for (int i = 0; i < 2; i++)
        MSG(void, taskWallpapers[i], "release");
    MSG(void, taskBoard, "releaseGlobally");
    taskClose();
    for (int n = 100; n <= 10000; n *= 10)
        taskBench(n);
    assert(bindMode(&cfg, "main") && taskKeyRef);
    taskOpen(NULL, NULL, NULL);
    assert(taskKeysSuspended && !refs[0]);
    taskClose();
    assert(!taskKeysSuspended && taskKeyRef && refs[0]);
    managementDisabled = true;
    assert(bindMode(&cfg, "main") && taskKeyRef && !refs[0]);
    taskOpen(NULL, NULL, NULL);
    taskClose();
    assert(!taskKeysSuspended && taskKeyRef && !refs[0]);
    unlink(tasks.drafts);
    unlink(tasks.path);
    unlink(done);
    rmdir(dir);
    MSG(void, pool, "drain");
    return 0;
}
