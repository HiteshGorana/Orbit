#pragma once
#include "tasks/todo.h"
#include <sys/stat.h>
#include <sys/param.h>

enum { TaskWidth = 560, TaskRows = 10, TaskRow = 32, TaskChips = 3 };
enum TaskAction {
    TaskNew = 1,
    TaskEdit,
    TaskCheck,
    TaskDuplicate,
    TaskDelete,
    TaskUndo,
    TaskShow,
    TaskPriority,
    TaskDue,
    TaskFocus,
    TaskArchive,
    TaskOpen,
    TaskReveal,
    TaskChoose,
    TaskMore,
    TaskPick,
    TaskClearDate,
    TaskReload,
    TaskKeep,
    TaskSounds,
    TaskAnimations,
    TaskFilter = 100,
    TaskRank = 200,
    TaskDate = 300
};
static struct {
    OrbitPanel ui;
    id target, editor, scroll, placeholder, reload, keep, title, plus, more, chip[TaskChips], monitor, outside, picker,
        previous;
    char path[PATH_MAX], drafts[PATH_MAX], *undo, *filters[TaskChips], *choices[26];
    const char *error;
    TodoFile file;
    Todo *editing;
    dispatch_source_t watch[2];
    int selected, top, hover, rows, chips, choice, count;
    bool visible, edit, expanded, byDate, show, picking, busy, loaded;
    double anchor, editorHeight;
    bool conflict, recovered, muted, animationsOff;
    unsigned animation;
    int closingRow, destination, checkStep;
    double gap;
    char *closingText;
} tasks;
static void taskLayout(void);
static void taskDo(int action);
static void taskMenu(CGPoint point, bool more);
static void taskSuggest(void);
static const char *taskValue(id field) {
    return MSG(const char *, GET(field, field == tasks.editor ? "string" : "stringValue"), "UTF8String");
}
static int taskTotal(void) {
    return (int)tasks.file.active + (tasks.file.completed ? 1 : 0) + (tasks.show ? (int)tasks.file.completed : 0);
}
static Todo *taskAt(int index) {
    int active = (int)tasks.file.active;
    if (index < 0 || index >= taskTotal() || index == active)
        return NULL;
    return tasks.file.results[index - (index > active)];
}
static void taskStopAnimation(void) {
    tasks.animation++;
    free(tasks.closingText);
    tasks.closingText = NULL;
    tasks.gap = 0;
}
static void taskFilter(void) {
    // A refreshed result set invalidates the transient row's destination.
    if (tasks.closingText)
        taskStopAnimation();
    id query = GET(GET(tasks.ui.searchField, "stringValue"), "mutableCopy");
    for (int i = 0; i < tasks.chips; i++) {
        ONE(void, query, "appendString:", id, STR(" "));
        ONE(void, query, "appendString:", id, STR(tasks.filters[i]));
    }
    const char *q = MSG(const char *, query, "UTF8String");
    todoFilter(&tasks.file, q, tasks.byDate);
    tasks.show = tasks.expanded || (*q && tasks.file.completed && !tasks.file.active);
    MSG(void, query, "release");
    int n = taskTotal();
    tasks.selected = MAX(0, MIN(tasks.selected, n - 1));
    if (tasks.show && !tasks.file.active && tasks.file.completed && !tasks.selected && *taskValue(tasks.ui.searchField))
        tasks.selected = 1;
    tasks.top = MAX(0, MIN(tasks.top, n - TaskRows));
    taskLayout();
}
static void taskStopWatching(void) {
    for (int i = 0; i < 2; i++)
        if (tasks.watch[i]) {
            dispatch_source_cancel(tasks.watch[i]);
            dispatch_release(tasks.watch[i]);
            tasks.watch[i] = NULL;
        }
}
// Conflict drafts are private to this channel and keyed by the selected file.
static id taskDrafts(void) {
    if (access(tasks.drafts, F_OK) && errno == ENOENT)
        return GET(CLS("NSMutableDictionary"), "dictionary");
    return ONE(id, CLS("NSMutableDictionary"), "dictionaryWithContentsOfFile:", id, STR(tasks.drafts));
}
static id taskDraftList(id drafts) {
    id list = ONE(id, drafts, "objectForKey:", id, STR(tasks.path));
    if (!list)
        return GET(CLS("NSMutableArray"), "array");
    if (!ONE(BOOL, list, "isKindOfClass:", Class, CLS("NSArray")))
        return NULL;
    for (long i = 0; i < MSG(long, list, "count"); i++)
        if (!ONE(BOOL, ONE(id, list, "objectAtIndex:", long, i), "isKindOfClass:", Class, CLS("NSString")))
            return NULL;
    return GET(GET(list, "mutableCopy"), "autorelease");
}
static id taskDraft(void) { return GET(taskDraftList(taskDrafts()), "lastObject"); }
static bool taskStoreDraft(id text) {
    id drafts = taskDrafts(), list = taskDraftList(drafts);
    if (!drafts || !list)
        return false;
    // Replace only this editor's draft. A second conflict after Reload must preserve the first.
    if (tasks.recovered && MSG(long, list, "count")) {
        if (text && ONE(BOOL, text, "isEqualToString:", id, GET(list, "lastObject")))
            return true;
        MSG(void, list, "removeLastObject");
    }
    if (text)
        ONE(void, list, "addObject:", id, text);
    if (MSG(long, list, "count"))
        ((void (*)(id, SEL, id, id))objc_msgSend)(drafts, sel_registerName("setObject:forKey:"), list, STR(tasks.path));
    else
        ONE(void, drafts, "removeObjectForKey:", id, STR(tasks.path));
    bool saved = ((BOOL (*)(id, SEL, id, BOOL))objc_msgSend)(drafts, sel_registerName("writeToFile:atomically:"),
                                                             STR(tasks.drafts), YES);
    if (saved)
        tasks.recovered = text != NULL;
    return saved;
}
static bool taskPreserve(void) {
    if (!tasks.edit || (!tasks.conflict && !tasks.recovered))
        return true;
    if (taskStoreDraft(GET(tasks.editor, "string")))
        return true;
    tasks.error = "Couldn’t back up draft. Copy before closing.";
    taskLayout();
    return false;
}
static void taskConflict(void) {
    tasks.conflict = true;
    tasks.error = "File changed. Draft saved.";
    taskPreserve();
    taskLayout();
}
static void taskLoad(bool external);
static void taskWatch(void) {
    taskStopWatching();
    for (int i = 0; i < 2; i++) {
        id path = STR(tasks.path);
        if (i)
            path = GET(path, "stringByDeletingLastPathComponent");
        int fd = open(MSG(const char *, path, "fileSystemRepresentation"), O_EVTONLY | O_CLOEXEC);
        if (fd < 0)
            continue;
        dispatch_source_t source = dispatch_source_create(DISPATCH_SOURCE_TYPE_VNODE, fd,
                                                          DISPATCH_VNODE_WRITE | DISPATCH_VNODE_DELETE |
                                                              DISPATCH_VNODE_RENAME | DISPATCH_VNODE_REVOKE,
                                                          dispatch_get_main_queue());
        if (!source) {
            close(fd);
            continue;
        }
        tasks.watch[i] = source;
        dispatch_source_set_cancel_handler(source, ^{
          close(fd);
        });
        dispatch_source_set_event_handler(source, ^{
          if (tasks.visible && tasks.watch[i] == source && !tasks.busy)
              taskLoad(true);
        });
        dispatch_resume(source);
    }
}
static void taskLoad(bool external) {
    TodoFile next = {0};
    taskWatch();
    if (!todoRead(tasks.path, &next) || (!next.exists && tasks.file.exists)) {
        todoFree(&next);
        tasks.loaded = false;
        if (tasks.edit) {
            taskConflict();
            return;
        }
        tasks.error = "Cannot read todo.txt. Check access or choose another file.";
        taskLayout();
        return;
    }
    if (!tasks.loaded)
        tasks.error = NULL;
    tasks.loaded = true;
    bool identical = tasks.file.raw && next.exists == tasks.file.exists && !strcmp(next.raw, tasks.file.raw);
    if (!identical) {
        free(tasks.undo);
        tasks.undo = NULL;
    }
    if (external && identical) {
        todoFree(&next);
        return;
    }
    if (external) {
        if (tasks.conflict) {
            todoFree(&next);
            return;
        }
        if (tasks.edit || tasks.picking) {
            todoFree(&next);
            if (tasks.edit)
                taskConflict();
            else {
                tasks.picking = false;
                taskLoad(false);
            }
            return;
        }
    }
    todoFree(&tasks.file);
    tasks.file = next;
    tasks.error = NULL;
    taskFilter();
}
static void taskClearChoices(void) {
    while (tasks.count)
        free(tasks.choices[--tasks.count]);
    tasks.choice = 0;
}
static void taskRemoveChip(int i) {
    free(tasks.filters[i]);
    tasks.chips--;
    for (; i < tasks.chips; i++)
        tasks.filters[i] = tasks.filters[i + 1];
}
static void taskClose(void) {
    if (!tasks.visible)
        return;
    if (!taskPreserve() && !sessionLocked && !quitting)
        return;
    tasks.conflict = tasks.recovered = false;
    taskStopAnimation();
    tasks.visible = false;
    tasks.rows = 0;
    ONE(void, tasks.ui.listView, "setAccessibilityChildren:", id, NULL);
    ONE(void, tasks.ui.listView, "setAccessibilityLabel:", id, NULL);
    taskStopWatching();
    ONE(void, CLS("NSEvent"), "removeMonitor:", id, tasks.monitor);
    ONE(void, CLS("NSEvent"), "removeMonitor:", id, tasks.outside);
    ONE(void, tasks.ui.panel, "orderOut:", id, NULL);
    if (taskKeysSuspended) {
        taskKeysSuspended = false;
        if (!quitting && !captureRunning()) {
            char restore[sizeof boundMode];
            strlcpy(restore, boundMode, sizeof restore);
            mode(restore);
        }
    }
    if (!sessionLocked && !quitting && MSG(BOOL, app, "isActive"))
        ONE(BOOL, tasks.previous, "activateWithOptions:", unsigned long, 0);
    MSG(void, tasks.previous, "release");
    tasks.previous = NULL;
    ONE(void, tasks.editor, "setString:", id, STR(""));
    todoFree(&tasks.file);
    free(tasks.undo);
    tasks.undo = NULL;
    taskClearChoices();
    while (tasks.chips)
        taskRemoveChip(0);
    tasks.edit = false;
    tasks.editing = NULL;
}
static void taskBack(void) {
    if (!taskPreserve())
        return;
    tasks.conflict = tasks.recovered = false;
    ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, NULL);
    tasks.edit = false;
    tasks.editing = NULL;
    tasks.picking = false;
    taskClearChoices();
    taskLoad(false);
    ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, tasks.ui.searchField);
}
static void taskCommit(char *next, bool undo) {
    if (!tasks.loaded || !todoWrite(tasks.path, &tasks.file, next)) {
        if (tasks.edit) {
            TodoFile latest = {0};
            bool stale = !todoRead(tasks.path, &latest) || !tasks.file.raw || strcmp(latest.raw, tasks.file.raw) ||
                         latest.exists != tasks.file.exists;
            todoFree(&latest);
            if (stale) {
                taskConflict();
                free(next);
                return;
            }
        }
        tasks.error = "Save failed. Check file permissions.";
        taskLayout();
    } else {
        free(tasks.undo);
        tasks.undo = NULL;
        bool backupLeft = tasks.recovered && !taskStoreDraft(NULL);
        tasks.conflict = tasks.recovered = false;
        char *previous = undo ? NULL : strdup(tasks.file.raw);
        taskBack();
        if (backupLeft) {
            tasks.error = "Task saved. Couldn’t remove local draft.";
            taskLayout();
        }
        if (tasks.loaded && !strcmp(next, tasks.file.raw))
            tasks.undo = previous;
        else
            free(previous);
    }
    free(next);
}
static void taskBegin(Todo *row, const char *text) {
    ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, NULL);
    taskStopAnimation();
    tasks.edit = true;
    tasks.editing = row;
    tasks.hover = -1;
    tasks.picking = false;
    MSG(void, GET(tasks.editor, "undoManager"), "removeAllActions");
    ONE(void, tasks.editor, "setString:", id, STR(text));
    ONE(void, tasks.title, "setStringValue:", id, STR(row ? "Edit Task" : "New Task"));
    taskLayout();
    MSG(void, tasks.ui.panel, "makeKeyWindow");
    ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, tasks.editor);
    CFRange end = CFRangeMake(MSG(long, GET(tasks.editor, "string"), "length"), 0);
    ONE(void, tasks.editor, "setSelectedRange:", CFRange, end);
    ONE(void, tasks.editor, "scrollRangeToVisible:", CFRange, end);
    taskSuggest();
    ONE(void, tasks.editor, "setNeedsDisplay:", BOOL, YES);
}
static void taskSave(const char *value, bool another) {
    if (tasks.conflict)
        return;
    if (value && strpbrk(value, "\r\n")) {
        tasks.error = "Use one task per line.";
        taskLayout();
        return;
    }
    if (!value || !value[strspn(value, " \t\r\n")]) {
        tasks.error = "Enter a task.";
        taskLayout();
        return;
    }
    taskCommit(todoChange(&tasks.file, tasks.editing, value, false), false);
    if (another && !tasks.edit)
        taskBegin(NULL, "");
}
static id taskColor(const char *word) {
    const char *name = *word == '+'                ? "systemPurpleColor"
                       : *word == '@'              ? "systemTealColor"
                       : !strncmp(word, "due:", 4) ? "systemBlueColor"
                       : *word == '('              ? (word[1] == 'A'   ? "systemRedColor"
                                                      : word[1] == 'B' ? "systemOrangeColor"
                                                                       : "systemIndigoColor")
                                                   : NULL;
    if (!name)
        return NULL;
    id color = GET(CLS("NSColor"), name);
    return ((id (*)(id, SEL, double, id))objc_msgSend)(color, sel_registerName("blendedColorWithFraction:ofColor:"),
                                                       .28, GET(CLS("NSColor"), "labelColor"));
}
static void taskUpdateSuggestions(void);
static void taskSuggest(void) {
    ONE(void, GET(tasks.ui.panel, "effectiveAppearance"), "performAsCurrentDrawingAppearance:", void (^)(void), ^{
      taskUpdateSuggestions();
    });
}
static void taskUpdateSuggestions(void) {
    taskClearChoices();
    id editor = tasks.editor, layout = GET(editor, "layoutManager");
    if (MSG(BOOL, editor, "hasMarkedText")) {
        taskLayout();
        return;
    }
    const char *text = taskValue(tasks.editor), *last = text;
    CFIndex pos = 0;
    ((void (*)(id, SEL, id, CFRange))objc_msgSend)(
        layout, sel_registerName("removeTemporaryAttribute:forCharacterRange:"), NSForegroundColorAttributeName,
        CFRangeMake(0, MSG(long, GET(editor, "string"), "length")));
    for (const char *p = text; *p;) {
        size_t n = strcspn(p, " \t");
        char *word = strndup(p, n);
        CFIndex len = MSG(long, STR(word), "length");
        id color = taskColor(word);
        if (color)
            ((void (*)(id, SEL, id, id, CFRange))objc_msgSend)(
                layout, sel_registerName("addTemporaryAttribute:value:forCharacterRange:"),
                NSForegroundColorAttributeName, color, CFRangeMake(pos, len));
        free(word);
        p += n;
        pos += len;
        if (*p) {
            p++;
            pos++;
            last = p;
        }
    }
    size_t len = strlen(last);
    if (*last == '(' && last == text) {
        for (char c = 'A'; c <= 'Z'; c++) {
            char rank[] = "(A)";
            rank[1] = c;
            if (!strncasecmp(rank, last, len))
                tasks.choices[tasks.count++] = strdup(rank);
        }
    } else if (*last == '+' || *last == '@') {
        for (size_t i = 0; i < tasks.file.count && tasks.count < 5; i++) {
            for (const char *p = tasks.file.rows[i].text; *p && tasks.count < 5;) {
                size_t n = strcspn(p, " \t");
                if (n >= len && !strncasecmp(p, last, len)) {
                    char *word = strndup(p, n);
                    bool seen = false;
                    for (int j = 0; j < tasks.count; j++)
                        seen |= !strcmp(word, tasks.choices[j]);
                    if (seen)
                        free(word);
                    else
                        tasks.choices[tasks.count++] = word;
                }
                p += n;
                p += strspn(p, " \t");
            }
        }
    } else if (len >= 2 && len < 14 && (!strncasecmp(last, "due:", MIN(len, 4)))) {
        const char *labels[] = {"Today", "Tomorrow", "Next Week", "Pick Date…"};
        for (int i = 0; i < 4; i++)
            tasks.choices[tasks.count++] = strdup(labels[i]);
    }
    taskLayout();
    ONE(void, editor, "setNeedsDisplay:", BOOL, YES);
}
static void taskReplace(const char *word) {
    const char *s = taskValue(tasks.editor), *p = s + strlen(s);
    while (p > s && p[-1] != ' ' && p[-1] != '\t')
        p--;
    char *out = NULL;
    if (asprintf(&out, "%.*s%s ", (int)(p - s), s, word) < 0)
        return;
    ONE(void, tasks.editor, "setString:", id, STR(out));
    taskPreserve();
    free(out);
    ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, tasks.editor);
    CFRange end = CFRangeMake(MSG(long, GET(tasks.editor, "string"), "length"), 0);
    ONE(void, tasks.editor, "setSelectedRange:", CFRange, end);
    ONE(void, tasks.editor, "scrollRangeToVisible:", CFRange, end);
    taskSuggest();
    ONE(void, tasks.editor, "setNeedsDisplay:", BOOL, YES);
}
static void taskAccept(void) {
    if (!tasks.count)
        return;
    const char *word = tasks.choices[tasks.choice];
    if (strchr("(@+", *word))
        taskReplace(word);
    else if (tasks.choice == 3)
        taskDo(TaskPick);
    else {
        char date[15] = "due:";
        todoDay(date + 4, tasks.choice == 2 ? 7 : tasks.choice);
        taskReplace(date);
    }
}
static void taskText(const char *text, double x, double y, double width, double size, id color) {
    id attrs = clipAttrsRetained(size, -.05, color, false);
    double h = ceil(ONE(CGSize, STR(text), "sizeWithAttributes:", id, attrs).height);
    clipDrawText(text, CGRectMake(x, y + floor((TaskRow - h) / 2), width, h + 1), attrs, false);
    MSG(void, attrs, "release");
}
static const char *taskDisplay(const Todo *t) {
    if (!t->done)
        return t->text;
    char *label = todoCompletedLabel(t);
    if (!label)
        return "Completed";
    id value = STR(label);
    free(label);
    return MSG(const char *, value, "UTF8String");
}
static void taskLine(Todo *t, double y, double hit) {
    char today[11], tomorrow[11];
    todoDay(today, 0);
    todoDay(tomorrow, 1);
    double right = TaskWidth - 18;
    const char *stamp = t->done ? t->completed : t->due;
    char yesterday[11], relative[48];
    if (*stamp) {
        todoDay(yesterday, -1);
        const char *date = !strcmp(stamp, today)       ? "Today"
                           : !strcmp(stamp, tomorrow)  ? "Tomorrow"
                           : !strcmp(stamp, yesterday) ? "Yesterday"
                                                       : stamp;
        if (t->done && date == stamp) {
            struct tm tm = {.tm_isdst = -1, .tm_hour = 12};
            if (strptime(stamp, "%Y-%m-%d", &tm)) {
                time_t then = mktime(&tm);
                long days = lround(difftime(time(NULL), then) / 86400.);
                if (days > 1) {
                    snprintf(relative, sizeof relative, "%ld days ago", days);
                    date = relative;
                }
            }
        }
        id a = clipAttrsRetained(12, -.05, uiInkColor(.7), false);
        double width = ceil(ONE(CGSize, STR(date), "sizeWithAttributes:", id, a).width) + 3;
        MSG(void, a, "release");
        right -= width;
        if (hit < 0)
            taskText(date, right, y, width, 12,
                     strcmp(t->due, today) < 0 && !t->done ? GET(CLS("NSColor"), "systemRedColor") : uiInkColor(.74));
        right -= 10;
    }
    if (hit < 0) {
        id ring = ONE(id, CLS("NSBezierPath"), "bezierPathWithOvalInRect:", CGRect, CGRectMake(20, y + 9, 14, 14));
        ONE(void, ring, "setLineWidth:", double, 1.3);
        MSG(void, uiInkColor(.65), "setStroke");
        MSG(void, ring, "stroke");
        if (t->done) {
            double size = t->text == tasks.closingText ? MIN(11., 4. + tasks.checkStep * 1.4) : 11.;
            taskText("✓", 22, y, 13, size, uiInkColor(.8));
        }
    }
    const char *s = taskDisplay(t);
    double x = 48;
    for (; *s && x < right;) {
        s += strspn(s, " \t");
        if (!*s)
            break;
        size_t n = strcspn(s, " \t");
        char *word = strndup(s, n);
        s += n;
        if (!strncmp(word, "due:", 4) && todoDate(word + 4)) {
            free(word);
            continue;
        }
        id color = t->done ? NULL : taskColor(word);
        id attrs = clipAttrsRetained(13, -.05, color ? color : uiInkColor(t->done ? .56 : .95), false);
        double w = ceil(ONE(CGSize, STR(word), "sizeWithAttributes:", id, attrs).width);
        if (hit < 0)
            clipDrawText(word, CGRectMake(x, y + 8, MIN(right - x, w + 2), 18), attrs, false);
        else if (hit >= x && hit < MIN(right, x + w) && (*word == '+' || *word == '@') && strlen(word) < 75 &&
                 tasks.chips < TaskChips) {
            tasks.filters[tasks.chips++] = strdup(word);
            tasks.top = tasks.selected = 0;
            taskFilter();
        }
        MSG(void, attrs, "release");
        free(word);
        x += w + 4;
    }
    if (hit < 0 && t->done && x > 48)
        orbitPanelFill(CGRectMake(48, y + 15.5, MIN(x - 4, right) - 48, .7), uiInkColor(.32), .3);
}
static void taskDraw(id self, SEL cmd, CGRect dirty) {
    (void)cmd;
    (void)dirty;
    if (!tasks.visible || tasks.picking)
        return;
    if (tasks.closingText && tasks.gap == TaskRow) {
        double y = rect(self, "bounds").size.height - 4 - (tasks.closingRow + 1) * TaskRow;
        Todo transient = {.text = tasks.closingText, .done = true};
        todoDay(transient.completed, 0);
        taskLine(&transient, y, -1);
    }
    if (!tasks.edit && !taskTotal() && !tasks.closingText)
        taskText(*taskValue(tasks.ui.searchField) || tasks.chips ? "No matching tasks"
                                                                 : "No tasks yet. Press ⌘N to add one.",
                 18, 4, 510, 13, uiInkColor(.66));
    for (int i = 0; i < tasks.rows; i++) {
        int index = tasks.edit ? tasks.choice / 5 * 5 + i : tasks.top + i;
        double y = rect(self, "bounds").size.height - 4 - (i + 1) * TaskRow - (tasks.edit ? tasks.editorHeight : 0);
        if (tasks.closingText) {
            if (i == tasks.destination)
                continue;
            if (i >= tasks.closingRow && i < tasks.destination)
                y -= tasks.gap;
        }
        bool selected = index == (tasks.edit ? tasks.choice : tasks.selected);
        if (selected || tasks.hover == i)
            orbitPanelFill(CGRectMake(8, y + 1, 544, 30),
                           selected ? orbitPanelBlue(MSG(BOOL, GET(CLS("NSWorkspace"), "sharedWorkspace"),
                                                         "accessibilityDisplayShouldIncreaseContrast")
                                                         ? .32
                                                         : .18)
                                    : uiInkColor(.045),
                           8);
        if (tasks.edit) {
            const char *choice = tasks.choices[index];
            id color = taskColor(choice);
            taskText(choice, 20, y, 406, 15, color ? color : uiInkColor(.95));
            if (selected)
                taskText("Tab to complete", 438, y, 110, 12, uiInkColor(.64));
        } else if (taskAt(index))
            taskLine(taskAt(index), y, -1);
        else {
            char label[64];
            snprintf(label, sizeof label, "%s   Completed  %zu", tasks.show ? "⌄" : "›", tasks.file.completed);
            taskText(label, 20, y, 500, 13, uiInkColor(.68));
        }
    }
}
static void taskAccessibility(void) {
    id view = tasks.ui.listView;
    id children = GET(CLS("NSMutableArray"), "array");
    for (int i = 0; i < tasks.rows; i++) {
        int index = tasks.edit ? tasks.choice / 5 * 5 + i : tasks.top + i;
        Todo *row = tasks.edit ? NULL : taskAt(index);
        char section[80];
        snprintf(section, sizeof section, "Completed, %zu, %s", tasks.file.completed,
                 tasks.show ? "expanded" : "collapsed");
        const char *label = tasks.edit ? tasks.choices[index] : row ? taskDisplay(row) : section;
        double y = rect(view, "bounds").size.height - 4 - (i + 1) * TaskRow - (tasks.edit ? tasks.editorHeight : 0);
        if (tasks.closingText) {
            if (i == tasks.destination)
                continue;
            if (i >= tasks.closingRow && i < tasks.destination)
                y -= tasks.gap;
        }
        CGRect frame = CGRectMake(8, y + SwFootH, 544, TaskRow);
        CGPoint origin = ONE(CGPoint, tasks.ui.panel, "convertPointToScreen:", CGPoint, frame.origin);
        frame.origin = origin;
        id child = ((id (*)(id, SEL, id, CGRect, id, id))objc_msgSend)(
            (id)CLS("NSAccessibilityElement"), sel_registerName("accessibilityElementWithRole:frame:label:parent:"),
            STR("AXStaticText"), frame, STR(label), view);
        ONE(void, child, "setAccessibilitySelected:", BOOL, index == (tasks.edit ? tasks.choice : tasks.selected));
        ONE(void, children, "addObject:", id, child);
    }
    ONE(void, view, "setAccessibilityChildren:", id, children);
}
static void taskLayout(void) {
    OrbitPanel p = tasks.ui;
    if (!p.panel)
        return;
    bool edit = tasks.edit || tasks.picking;
    tasks.rows = tasks.picking ? 0 : edit ? MIN(5, tasks.count - tasks.choice / 5 * 5) : MIN(TaskRows, taskTotal());
    if (tasks.edit) {
        id lm = GET(tasks.editor, "layoutManager"), tc = GET(tasks.editor, "textContainer");
        ONE(void, lm, "ensureLayoutForTextContainer:", id, tc);
        double line = ceil(ONE(double, lm, "defaultLineHeightForFont:", id, GET(tasks.editor, "font")));
        double used = ceil(ONE(CGRect, lm, "usedRectForTextContainer:", id, tc).size.height);
        tasks.editorHeight = 18 + fmax(26, fmin(4 * line, used));
    }
    double list = 8 + TaskRow * (edit ? tasks.rows : MAX(1, tasks.rows)) + (tasks.edit ? tasks.editorHeight : 0) +
                  (tasks.picking ? 36 : 0);
    if (tasks.closingText && tasks.rows < TaskRows && tasks.destination == TaskRows && tasks.rows)
        list += tasks.gap;
    double h = list + SwHeaderH + SwFootH;
    CGRect frame = rect(p.panel, "frame"), screen = rect(GET(p.panel, "screen"), "visibleFrame");
    frame.size = CGSizeMake(TaskWidth, h);
    frame.origin.y = MAX(screen.origin.y + 8, tasks.anchor - h);
    if (!CGRectEqualToRect(frame, rect(p.panel, "frame")))
        ((void (*)(id, SEL, CGRect, BOOL))objc_msgSend)(p.panel, sel_registerName("setFrame:display:"), frame, NO);
    layoutOrbitWidth(p, list, TaskWidth);
    ONE(void, p.searchField, "setHidden:", BOOL, edit);
    ONE(void, tasks.plus, "setHidden:", BOOL, edit);
    ONE(void, tasks.more, "setHidden:", BOOL, edit);
    ONE(void, tasks.scroll, "setHidden:", BOOL, !tasks.edit);
    ONE(void, tasks.placeholder, "setHidden:", BOOL, !tasks.edit || *taskValue(tasks.editor));
    ONE(void, tasks.reload, "setHidden:", BOOL, !tasks.conflict);
    ONE(void, tasks.keep, "setHidden:", BOOL, !tasks.conflict);
    ONE(void, tasks.title, "setHidden:", BOOL, !edit);
    ONE(void, tasks.picker, "setHidden:", BOOL, !tasks.picking);
    ONE(void, tasks.plus, "setFrame:", CGRect, CGRectMake(496, h - 32, 22, 22));
    ONE(void, tasks.title, "setFrame:", CGRect, CGRectMake(48, h - 31, 440, 20));
    if (tasks.edit) {
        CGRect area = CGRectMake(19, h - 34 - tasks.editorHeight, 522, tasks.editorHeight - 18);
        ONE(void, tasks.scroll, "setFrame:", CGRect, area);
        ONE(void, tasks.placeholder, "setFrame:", CGRect, CGRectMake(18, h - 78, 496, 26));
        if (GET(p.panel, "firstResponder") == tasks.editor)
            ONE(void, tasks.editor, "scrollRangeToVisible:", CFRange, MSG(CFRange, tasks.editor, "selectedRange"));
    }
    double x = 48;
    for (int i = 0; i < TaskChips; i++) {
        ONE(void, tasks.chip[i], "setHidden:", BOOL, edit || i >= tasks.chips);
        if (!edit && i < tasks.chips) {
            x = orbitLayoutFilter(tasks.chip[i], tasks.filters[i], x, h - 32);
            ONE(void, GET(tasks.chip[i], "layer"), "setBackgroundColor:", CGColorRef,
                MSG(CGColorRef, orbitPanelBlue(.16), "CGColor"));
        }
    }
    if (!edit)
        orbitLayoutSearch(p.searchField, x, h - 32, 492);
    const char *hint = edit ? (tasks.picking   ? "↩  Apply Date       Esc  Cancel"
                               : tasks.editing ? "↩  Save       ⇧↩  Save and Add Another       Esc  Cancel"
                                               : "↩  Add Task       ⇧↩  Add Another       Esc  Cancel")
                       : taskAt(tasks.selected)
                           ? (taskAt(tasks.selected)->done ? "↩  Edit       ⌘↩  Reopen       ⌘N  New Task"
                                                           : "↩  Edit       ⌘↩  Complete       ⌘N  New Task")
                           : "⌘N  New Task       Esc  Close";
    ONE(void, p.hintLabel, "setStringValue:", id, STR(tasks.error ? tasks.error : hint));
    ONE(void, p.hintLabel, "setTextColor:", id,
        tasks.conflict ? uiInkColor(1.)
        : tasks.error  ? GET(CLS("NSColor"), "systemOrangeColor")
                       : uiInkColor(.66));
    ONE(void, p.hintLabel, "setFrame:", CGRect, CGRectMake(18, 6, tasks.conflict ? 320 : 506, 16));
    ONE(void, p.hintLabel, "setAlignment:", long, 0);
    Todo *row = taskAt(tasks.selected);
    ONE(void, p.listView, "setAccessibilityLabel:", id,
        STR(edit && tasks.count ? tasks.choices[tasks.choice]
            : row               ? taskDisplay(row)
            : taskTotal()       ? "Completed"
                                : "No tasks"));
    taskAccessibility();
    ONE(void, p.listView, "setNeedsDisplay:", BOOL, YES);
}
static void taskSetDate(const char *date) {
    Todo *row = taskAt(tasks.selected);
    if (tasks.edit) {
        tasks.picking = false;
        char token[16];
        snprintf(token, sizeof token, "due:%s", date);
        taskReplace(token);
        return;
    }
    if (!row)
        return;
    const char *p = row->text;
    while (*p) {
        if (!strncmp(p, "due:", 4) && todoDate(p + 4))
            break;
        p += strcspn(p, " \t");
        p += strspn(p, " \t");
    }
    char *line = NULL;
    if (asprintf(&line, "%.*s%s%s%s%s", (int)(p - row->text), row->text, !*p && date ? " " : "", date ? "due:" : "",
                 date ? date : "", *p ? p + 14 : "") >= 0) {
        tasks.picking = false;
        taskCommit(todoChange(&tasks.file, row, line, false), false);
        free(line);
    }
}
static void taskApplyDate(void) {
    time_t sec = (time_t)MSG(double, GET(tasks.picker, "dateValue"), "timeIntervalSince1970");
    struct tm t;
    localtime_r(&sec, &t);
    char day[11];
    strftime(day, sizeof day, "%Y-%m-%d", &t);
    taskSetDate(day);
}
static void taskChoose(void) {
    id panel = GET(CLS("NSOpenPanel"), "openPanel");
    ONE(void, panel, "setCanChooseDirectories:", BOOL, YES);
    ONE(void, panel, "setAllowsMultipleSelection:", BOOL, NO);
    ONE(void, panel, "setTitle:", id, STR("Choose a task file or folder for todo.txt"));
    tasks.busy = true;
    if (MSG(long, panel, "runModal") == 1) {
        id url = GET(panel, "URL");
        if (MSG(BOOL, url, "hasDirectoryPath"))
            url = ONE(id, url, "URLByAppendingPathComponent:", id, STR("todo.txt"));
        id path = GET(GET(url, "URLByResolvingSymlinksInPath"), "path");
        TodoFile check = {0};
        if (MSG(unsigned long, path, "length") && strlen(MSG(const char *, path, "UTF8String")) < PATH_MAX &&
            todoRead(MSG(const char *, path, "UTF8String"), &check)) {
            todoFree(&tasks.file);
            todoFree(&check);
            free(tasks.undo);
            tasks.undo = NULL;
            strlcpy(tasks.path, MSG(const char *, path, "UTF8String"), sizeof tasks.path);
            ((void (*)(id, SEL, id, id))objc_msgSend)(GET(CLS("NSUserDefaults"), "standardUserDefaults"),
                                                      sel_registerName("setObject:forKey:"), path, STR("TasksFile"));
            tasks.selected = tasks.top = 0;
            taskLoad(false);
        } else {
            tasks.error = "Choose a readable UTF-8 file.";
            taskLayout();
        }
    }
    tasks.busy = false;
    ONE(void, tasks.ui.panel, "makeKeyAndOrderFront:", id, NULL);
}
// The file and undo state are committed before the transient row is drawn.
static void taskAnimate(unsigned generation, uint64_t start) {
    if (generation != tasks.animation)
        return;
    int step = (int)((timerNow() - start) / (16 * NSEC_PER_MSEC));
    if (step >= 14 || !uiMotionEnabled()) {
        taskStopAnimation();
        taskLayout();
        return;
    }
    tasks.checkStep = step;
    tasks.gap = TaskRow * fmin(1., (14 - step) / 7.);
    taskLayout();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 16 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      taskAnimate(generation, start);
    });
}
static void taskToggle(Todo *row) {
    char *s = todoToggle(row);
    if (!s)
        return;
    bool completing = !row->done;
    bool firstCompleted = !tasks.file.completed;
    size_t offset = row->start;
    int index = tasks.selected - tasks.top;
    char *next = todoChange(&tasks.file, row, s, false);
    taskCommit(next, false);
    if (completing && !tasks.error) {
        bool final = true;
        for (size_t i = 0; i < tasks.file.count; i++)
            if (!tasks.file.rows[i].done) {
                final = false;
                break;
            }
        if (!tasks.muted) {
            id sound = ONE(id, CLS("NSSound"), "soundNamed:", id, STR(final ? "Glass" : "Tink"));
            MSG(BOOL, sound, "stop");
            ONE(void, sound, "setVolume:", float, .45f);
            MSG(BOOL, sound, "play");
        }
        if (!tasks.animationsOff && uiMotionEnabled() && index >= 0 && index < TaskRows) {
            tasks.closingText = s;
            tasks.closingRow = index;
            // A newly visible section or completed row occupies the vacated space.
            tasks.destination = TaskRows;
            for (int i = index; i < tasks.rows; i++) {
                Todo *target = taskAt(tasks.top + i);
                if ((target && target->done && target->start == offset) || (!target && firstCompleted && !tasks.show)) {
                    tasks.destination = i;
                    break;
                }
            }
            taskAnimate(++tasks.animation, timerNow());
            return;
        }
    }
    free(s);
}
static void taskDo(int action) {
    if (tasks.closingText) {
        taskStopAnimation();
        taskLayout();
    }
    Todo *row = taskAt(tasks.selected);
    id url = ONE(id, CLS("NSURL"), "fileURLWithPath:", id, STR(tasks.path)),
       ws = GET(CLS("NSWorkspace"), "sharedWorkspace");
    switch (action) {
    case TaskReload:
        taskBack();
        break;
    case TaskKeep:
        if (!taskPreserve())
            break;
        taskBack();
        if (tasks.edit || !tasks.loaded)
            break;
        // The file may have changed identities. Never reuse the old row index.
        // fall through
    case TaskNew: {
        id draft = taskDraft();
        tasks.recovered = draft != NULL;
        taskBegin(NULL, draft ? MSG(const char *, draft, "UTF8String") : "");
        if (draft) {
            tasks.error = "Recovered draft. Return saves as a new task.";
            taskLayout();
        }
        break;
    }
    case TaskEdit:
        if (row)
            taskBegin(row, row->text);
        else if (tasks.file.completed)
            taskDo(TaskShow);
        break;
    case TaskCheck:
        if (row)
            taskToggle(row);
        break;
    case TaskDuplicate:
        if (row)
            taskCommit(todoChange(&tasks.file, NULL, row->text, false), false);
        break;
    case TaskDelete:
        if (row)
            taskCommit(todoChange(&tasks.file, row, NULL, false), false);
        break;
    case TaskUndo:
        if (tasks.undo)
            taskCommit(strdup(tasks.undo), true);
        break;
    case TaskSounds:
    case TaskAnimations: {
        bool *off = action == TaskSounds ? &tasks.muted : &tasks.animationsOff;
        *off = !*off;
        ((void (*)(id, SEL, BOOL, id))objc_msgSend)(GET(CLS("NSUserDefaults"), "standardUserDefaults"),
                                                    sel_registerName("setBool:forKey:"), *off,
                                                    STR(action == TaskSounds ? "TasksMuted" : "TasksAnimationsOff"));
        break;
    }
    case TaskShow:
        tasks.expanded = !tasks.show;
        tasks.show = tasks.expanded;
        tasks.selected = MIN(tasks.selected, (int)tasks.file.active);
        tasks.top = MIN(tasks.top, tasks.selected);
        taskLayout();
        break;
    case TaskPriority:
    case TaskDue:
        tasks.byDate = action == TaskDue;
        tasks.selected = tasks.top = 0;
        taskFilter();
        break;
    case TaskFocus:
        if (!pomo.source) {
            resetPomodoro(FocusTime);
            playPomodoro();
        }
        taskClose();
        break;
    case TaskArchive:
        if (tasks.loaded && todoArchive(tasks.path, &tasks.file)) {
            free(tasks.undo);
            tasks.undo = NULL;
            taskLoad(false);
        } else {
            tasks.error = "Archive incomplete. Check todo.txt and done.txt before retrying.";
            taskLayout();
        }
        break;
    case TaskOpen:
        if (!tasks.file.exists && tasks.loaded && todoWrite(tasks.path, &tasks.file, ""))
            taskLoad(false);
        if (!ONE(BOOL, ws, "openURL:", id, url)) {
            tasks.error = "Could not open task file.";
            taskLayout();
        }
        break;
    case TaskReveal:
        ONE(void, ws, "activateFileViewerSelectingURLs:", id, ONE(id, CLS("NSArray"), "arrayWithObject:", id, url));
        break;
    case TaskChoose:
        taskChoose();
        break;
    case TaskMore:
        taskMenu(CGPointMake(500, 0), true);
        break;
    case TaskPick:
        if (!tasks.edit)
            ONE(void, tasks.title, "setStringValue:", id, STR("Change Due Date"));
        tasks.picking = true;
        ONE(void, tasks.picker, "setDateValue:", id, GET(CLS("NSDate"), "date"));
        taskLayout();
        ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, tasks.picker);
        break;
    case TaskClearDate:
        if (row && *row->due)
            taskSetDate(NULL);
        break;
    default:
        if (action >= TaskDate) {
            char day[11];
            todoDay(day, action - TaskDate);
            taskSetDate(day);
        } else if (action >= TaskRank && row) {
            char rank[] = "(A) ";
            rank[1] = action - TaskRank;
            char *line = NULL;
            if (asprintf(&line, "%s%s", action == TaskRank ? "" : rank, row->text + (row->priority ? 4 : 0)) >= 0) {
                taskCommit(todoChange(&tasks.file, row, line, false), false);
                free(line);
            }
        } else if (action >= TaskFilter && action < TaskFilter + tasks.chips) {
            taskRemoveChip(action - TaskFilter);
            taskFilter();
        }
    }
}
static void taskAction(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    taskDo((int)MSG(long, sender, "tag"));
}
static void taskItem(id menu, const char *title, int action) {
    id entry = menuEntry(menu, tasks.target, title, "taskAction:");
    ONE(void, entry, "setTag:", long, action);
    if ((action == TaskSounds && !tasks.muted) || (action == TaskAnimations && !tasks.animationsOff) ||
        (action == TaskShow && tasks.show) || (action == TaskPriority && !tasks.byDate) ||
        (action == TaskDue && tasks.byDate))
        ONE(void, entry, "setState:", long, 1);
}
static id taskSubmenu(id menu, const char *title) {
    id sub = GET(GET(CLS("NSMenu"), "new"), "autorelease");
    ONE(void, menuEntry(menu, NULL, title, NULL), "setSubmenu:", id, sub);
    return sub;
}
static void taskMenu(CGPoint point, bool more) {
    id menu = GET(CLS("NSMenu"), "new");
    Todo *row = taskAt(tasks.selected);
    if (!more && !row) {
        MSG(void, menu, "release");
        return;
    }
    if (!more) {
        taskItem(menu, "Edit", TaskEdit);
        taskItem(menu, row->done ? "Reopen" : "Complete", TaskCheck);
        taskItem(menu, "Duplicate", TaskDuplicate);
        if (!row->done) {
            id rank = taskSubmenu(menu, "Change Priority");
            taskItem(rank, "None", TaskRank);
            for (int i = 'A'; i <= 'Z'; i++) {
                char label[] = "(A)";
                label[1] = i;
                taskItem(rank, label, TaskRank + i);
            }
        }
        id due = taskSubmenu(menu, "Change Due Date");
        taskItem(due, "Today", TaskDate);
        taskItem(due, "Tomorrow", TaskDate + 1);
        taskItem(due, "Next Week", TaskDate + 7);
        taskItem(due, "Pick Date…", TaskPick);
        taskItem(due, "Clear Date", TaskClearDate);
        if (!pomo.source)
            taskItem(menu, "Start Focus Session", TaskFocus);
        taskItem(menu, "Delete", TaskDelete);
    } else {
        if (tasks.undo)
            taskItem(menu, "Undo", TaskUndo);
        taskItem(menu, "Show Completed", TaskShow);
        taskItem(menu, "Completion Sounds", TaskSounds);
        taskItem(menu, "Completion Animations", TaskAnimations);
        id sort = taskSubmenu(menu, "Sort By");
        taskItem(sort, "Priority", TaskPriority);
        taskItem(sort, "Due Date", TaskDue);
        for (size_t i = 0; i < tasks.file.count; i++)
            if (tasks.file.rows[i].done) {
                taskItem(menu, "Archive Completed Tasks", TaskArchive);
                break;
            }
        ONE(void, menu, "addItem:", id, GET(CLS("NSMenuItem"), "separatorItem"));
        taskItem(menu, "Open todo.txt", TaskOpen);
        taskItem(menu, "Reveal in Finder", TaskReveal);
        taskItem(menu, "Choose File…", TaskChoose);
    }
    tasks.busy = true;
    ((BOOL (*)(id, SEL, id, CGPoint, id))objc_msgSend)(
        menu, sel_registerName("popUpMenuPositioningItem:atLocation:inView:"), NULL, point, tasks.ui.listView);
    tasks.busy = false;
    MSG(void, menu, "release");
    if (tasks.visible) {
        taskLoad(true);
        if (MSG(BOOL, app, "isActive"))
            MSG(void, tasks.ui.panel, "makeKeyWindow");
    }
}
static void taskChanged(id self, SEL cmd, id note) {
    (void)self;
    (void)cmd;
    (void)note;
    taskStopAnimation();
    if (tasks.edit) {
        taskPreserve();
        taskSuggest();
    } else {
        tasks.selected = tasks.top = 0;
        taskFilter();
    }
}
static void taskDismiss(id self, SEL cmd, id sender) {
    (void)self;
    (void)cmd;
    (void)sender;
    if (tasks.edit || tasks.picking)
        taskBack();
    else
        taskClose();
}
static void taskMove(int step) {
    taskStopAnimation();
    if (tasks.edit) {
        if (tasks.count)
            tasks.choice = (tasks.choice + step + tasks.count) % tasks.count;
    } else {
        tasks.selected = MAX(0, MIN(tasks.selected + step, taskTotal() - 1));
        tasks.top = MAX(0, MAX(tasks.selected - TaskRows + 1, MIN(tasks.top, tasks.selected)));
    }
    taskLayout();
}
static bool taskKey(unsigned key, unsigned long mods) {
    bool command = mods & (1UL << 20), shift = mods & (1UL << 17);
    id search = tasks.ui.searchField;
    if (key == kVK_Escape) {
        if (tasks.picking) {
            tasks.picking = false;
            taskLayout();
            ONE(BOOL, tasks.ui.panel, "makeFirstResponder:", id, tasks.edit ? tasks.editor : search);
        } else if (tasks.edit)
            taskBack();
        else if (*taskValue(search) || tasks.chips) {
            ONE(void, search, "setStringValue:", id, STR(""));
            while (tasks.chips)
                taskRemoveChip(0);
            taskFilter();
        } else
            taskClose();
    } else if (key == kVK_Return || key == kVK_ANSI_KeypadEnter) {
        if (tasks.picking)
            taskApplyDate();
        else if (tasks.edit)
            taskSave(taskValue(tasks.editor), shift);
        else
            taskDo(command ? TaskCheck : TaskEdit);
    } else if (tasks.picking)
        return false;
    else if (key == kVK_Tab && tasks.edit && tasks.count)
        taskAccept();
    else if ((key == kVK_UpArrow || key == kVK_DownArrow) && (!tasks.edit || tasks.count))
        taskMove(key == kVK_UpArrow ? -1 : 1);
    else if (tasks.edit)
        return false;
    else if (command && key == kVK_ANSI_N)
        taskDo(TaskNew);
    else if (command && key == kVK_ANSI_D)
        taskDo(TaskDuplicate);
    else if (command && key == kVK_Delete)
        taskDo(TaskDelete);
    else if (command && key == kVK_ANSI_Z && tasks.undo)
        taskDo(TaskUndo);
    else if (key == kVK_Delete && !*taskValue(search) && tasks.chips)
        taskDo(TaskFilter + tasks.chips - 1);
    else
        return false;
    return true;
}
static void taskPointer(id self, SEL cmd, id ev) {
    (void)cmd;
    if (tasks.picking)
        return;
    CGPoint pt = ((CGPoint (*)(id, SEL, CGPoint, id))objc_msgSend)(self, sel_registerName("convertPoint:fromView:"),
                                                                   MSG(CGPoint, ev, "locationInWindow"), NULL);
    double offset = rect(self, "bounds").size.height - pt.y - 4 - (tasks.edit ? tasks.editorHeight : 0);
    if (tasks.closingText && offset >= tasks.closingRow * TaskRow && offset < (tasks.destination + 1) * TaskRow) {
        if (offset < tasks.closingRow * TaskRow + tasks.gap)
            return;
        offset -= tasks.gap;
        if (offset >= tasks.destination * TaskRow)
            return;
    }
    int i = (int)floor(offset / TaskRow);
    if (i < 0 || i >= tasks.rows)
        return;
    if (tasks.edit) {
        tasks.choice = tasks.choice / 5 * 5 + i;
        taskAccept();
        return;
    }
    tasks.selected = tasks.top + i;
    taskLayout();
    if (MSG(long, ev, "type") == 3 || (MSG(unsigned long, ev, "modifierFlags") & (1UL << 18)))
        taskMenu(pt, false);
    else if (!taskAt(tasks.selected))
        taskDo(TaskShow);
    else if (pt.x < 44)
        taskDo(TaskCheck);
    else if (MSG(long, ev, "clickCount") > 1)
        taskDo(TaskEdit);
    else
        taskLine(taskAt(tasks.selected), 0, pt.x);
}
static void taskScroll(id self, SEL cmd, id ev) {
    (void)self;
    (void)cmd;
    double delta = MSG(double, ev, "scrollingDeltaY");
    if (delta && !tasks.edit) {
        taskStopAnimation();
        tasks.top = MAX(0, MIN(tasks.top + (delta > 0 ? -1 : 1), taskTotal() - TaskRows));
        taskLayout();
    }
}
static id taskButton(const char *name, const char *title, int tag) {
    id b = ((id (*)(id, SEL, id, id, SEL))objc_msgSend)(
        (id)CLS("NSButton"), sel_registerName("buttonWithImage:target:action:"), clipSymbol(name, title, 13, .25),
        tasks.target, sel_registerName("taskAction:"));
    ONE(void, b, "setTag:", long, tag);
    ONE(void, b, "setBordered:", BOOL, NO);
    ONE(void, b, "setAccessibilityLabel:", id, STR(title));
    ONE(void, b, "setToolTip:", id, STR(title));
    ONE(void, b, "setContentTintColor:", id, uiInkColor(.7));
    ONE(void, tasks.ui.fxView, "addSubview:", id, b);
    return b;
}
static void taskAppearanceChanged(id self, SEL cmd) {
    struct objc_super sup = {self, CLS("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&sup, cmd);
    refreshOrbitPanel(tasks.ui);
    if (tasks.edit)
        taskSuggest();
    ONE(void, self, "setNeedsDisplay:", BOOL, YES);
}
static void taskEnsure(void) {
    if (tasks.ui.panel)
        return;
    Class cls = objc_allocateClassPair(CLS("NSObject"), "OrbitTaskController", 0);
    class_addMethod(cls, sel_registerName("taskAction:"), (IMP)taskAction, "v@:@");
    class_addMethod(cls, sel_registerName("taskDismiss:"), (IMP)taskDismiss, "v@:@");
    class_addMethod(cls, sel_registerName("textDidChange:"), (IMP)taskChanged, "v@:@");
    class_addMethod(cls, sel_registerName("controlTextDidChange:"), (IMP)taskChanged, "v@:@");
    objc_registerClassPair(cls);
    tasks.target = GET(cls, "new");
    Class list = objc_allocateClassPair(CLS("NSView"), "OrbitTaskList", 0);
    class_addMethod(list, sel_registerName("drawRect:"), (IMP)taskDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(list, sel_registerName("mouseDown:"), (IMP)taskPointer, "v@:@");
    class_addMethod(list, sel_registerName("rightMouseDown:"), (IMP)taskPointer, "v@:@");
    class_addMethod(list, sel_registerName("scrollWheel:"), (IMP)taskScroll, "v@:@");
    class_addMethod(list, sel_registerName("viewDidChangeEffectiveAppearance"), (IMP)taskAppearanceChanged, "v@:");
    objc_registerClassPair(list);
    tasks.ui = makeOrbitPanel(list, tasks.target, sel_registerName("taskDismiss:"), "Search tasks…", "");
    OrbitPanel p = tasks.ui;
    styleOrbitSearch(p);
    ONE(void, p.listView, "setAccessibilityElement:", BOOL, YES);
    ONE(void, p.listView, "setAccessibilityRole:", id, STR("AXGroup"));
    ONE(void, p.searchField, "setAccessibilityLabel:", id, STR("Search tasks"));
    tasks.plus = taskButton("plus", "New Task", TaskNew);
    tasks.more = taskButton("ellipsis", "Task actions", TaskMore);
    ONE(void, tasks.more, "setFrame:", CGRect, CGRectMake(520, 3, 26, 22));
    for (int i = 0; i < TaskChips; i++) {
        tasks.chip[i] = orbitFilterButton(p.fxView, tasks.target, sel_registerName("taskAction:"));
        ONE(void, tasks.chip[i], "setTag:", long, TaskFilter + i);
    }
    tasks.title = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR("New Task"));
    ONE(void, tasks.title, "setFont:", id, GET(p.searchField, "font"));
    ONE(void, tasks.title, "setTextColor:", id, uiInkColor(.72));
    ONE(void, p.fxView, "addSubview:", id, tasks.title);
    uiInstallEditMenu();
    tasks.editor = pmMakeTextViewInScroll(p.fxView, CGRectMake(19, 38, 522, 26), true, 19, &tasks.scroll);
    ONE(void, tasks.editor, "setRichText:", BOOL, NO);
    ONE(void, tasks.editor, "setTextContainerInset:", CGSize, CGSizeZero);
    ONE(void, GET(tasks.editor, "textContainer"), "setLineFragmentPadding:", double, 0);
    ONE(void, tasks.editor, "setAccessibilityLabel:", id, STR("Task text"));
    ONE(void, tasks.editor, "setDelegate:", id, tasks.target);
    tasks.placeholder = ONE(id, CLS("NSTextField"), "labelWithString:", id, STR("What needs doing?"));
    ONE(void, tasks.placeholder, "setFont:", id, GET(tasks.editor, "font"));
    ONE(void, tasks.placeholder, "setTextColor:", id, uiInkColor(.56));
    ONE(void, p.fxView, "addSubview:", id, tasks.placeholder);
    tasks.reload = pmMakeFlatButton(CGRectMake(346, 3, 74, 22), "Reload", "taskAction:", 11, uiInkColor(1.));
    tasks.keep = pmMakeFlatButton(CGRectMake(423, 3, 121, 22), "Keep My Draft", "taskAction:", 11, uiInkColor(1.));
    id buttons[] = {tasks.reload, tasks.keep};
    for (int i = 0; i < 2; i++) {
        ONE(void, buttons[i], "setTarget:", id, tasks.target);
        ONE(void, buttons[i], "setTag:", long, i ? TaskKeep : TaskReload);
        ONE(void, p.fxView, "addSubview:", id, buttons[i]);
    }
    tasks.animationsOff =
        ONE(BOOL, GET(CLS("NSUserDefaults"), "standardUserDefaults"), "boolForKey:", id, STR("TasksAnimationsOff"));
    tasks.muted = ONE(BOOL, GET(CLS("NSUserDefaults"), "standardUserDefaults"), "boolForKey:", id, STR("TasksMuted"));
    tasks.picker = GET(CLS("NSDatePicker"), "new");
    ONE(void, tasks.picker, "setDatePickerElements:", unsigned long, 0xe0);
    ONE(void, tasks.picker, "setFrame:", CGRect, CGRectMake(18, 34, 180, 26));
    ONE(void, p.fxView, "addSubview:", id, tasks.picker);
}
static bool taskPaste(void) {
    id value = ONE(id, clipCurrentPasteboard(), "stringForType:", id, STR("public.utf8-plain-text"));
    const char *s = MSG(const char *, value, "UTF8String");
    if (s && strpbrk(s, "\r\n")) {
        char *copy = strdup(s), *out = copy;
        for (char *c = copy; *c; c++) {
            if (*c == '\r' && c[1] == '\n')
                continue;
            *out++ = *c == '\r' ? '\n' : *c;
        }
        while (out > copy && out[-1] == '\n')
            out--;
        *out = 0;
        if (!tasks.conflict && *copy && (!tasks.edit || (!tasks.editing && !*taskValue(tasks.editor))))
            taskCommit(todoChange(&tasks.file, NULL, copy, false), false);
        else
            tasks.error = "Paste multiple tasks into an empty new task.";
        free(copy);
        taskLayout();
        return true;
    }
    return false;
}
static bool taskVoiceInsert(id value) {
    if (!tasks.visible || !tasks.edit || tasks.picking || !MSG(BOOL, tasks.ui.panel, "isKeyWindow"))
        return false;
    id editor = tasks.editor;
    if (!editor)
        return false;
    ((void (*)(id, SEL, id, CFRange))objc_msgSend)(editor, sel_registerName("insertText:replacementRange:"), value,
                                                   MSG(CFRange, editor, "selectedRange"));
    return true;
}
static void taskOpen(id self, SEL action, id sender) {
    (void)action;
    (void)self;
    (void)sender;
    if (sessionLocked || quitting)
        return;
    if (tasks.visible) {
        taskClose();
        return;
    }
    switcherClosePanel(false);
    clipClosePanel(false);
    pmClosePanel(false);
    if (boundMode[0]) {
        clearKeysFrom(0);
        taskKeysSuspended = true;
    }
    taskEnsure();
    tasks.previous = GET(GET(GET(CLS("NSWorkspace"), "sharedWorkspace"), "frontmostApplication"), "retain");
    if (!tasks.drafts[0]) {
        snprintf(tasks.drafts, sizeof tasks.drafts, "%s/Library/Application Support/" ORBIT_NAME, getenv("HOME"));
        mkdir(tasks.drafts, 0700);
        strlcat(tasks.drafts, "/task-drafts.plist", sizeof tasks.drafts);
    }
    if (!tasks.path[0]) {
        id saved = ONE(id, GET(CLS("NSUserDefaults"), "standardUserDefaults"), "stringForKey:", id, STR("TasksFile"));
        if (saved)
            strlcpy(tasks.path, MSG(const char *, saved, "UTF8String"), sizeof tasks.path);
        else {
            snprintf(tasks.path, sizeof tasks.path, "%s/Library/Application Support/" ORBIT_NAME, getenv("HOME"));
            mkdir(tasks.path, 0700);
            strlcat(tasks.path, "/todo.txt", sizeof tasks.path);
        }
    }
    tasks.selected = tasks.top = 0;
    tasks.hover = -1;
    tasks.picking = false;
    tasks.visible = true;
    OrbitPanel p = tasks.ui;
    ONE(void, p.searchField, "setStringValue:", id, STR(""));
    CGRect screen = clipVisibleFrameFor(MSG(CGPoint, CLS("NSEvent"), "mouseLocation"));
    tasks.anchor = CGRectGetMidY(screen) + MIN(190, screen.size.height * .4);
    ONE(void, p.panel, "setFrameTopLeftPoint:", CGPoint,
        CGPointMake(CGRectGetMidX(screen) - TaskWidth / 2, tasks.anchor));
    refreshOrbitPanel(p);
    taskLoad(false);
    ONE(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    ONE(void, p.panel, "makeKeyAndOrderFront:", id, NULL);
    ONE(BOOL, p.panel, "makeFirstResponder:", id, p.searchField);
    tasks.monitor = ((id (*)(id, SEL, unsigned long long, id (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addLocalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 10) | (1ULL << 5), ^id(id ev) {
          if (tasks.busy || GET(ev, "window") != p.panel || !MSG(BOOL, p.panel, "isKeyWindow"))
              return ev;
          if (MSG(long, ev, "type") == 5) {
              CGPoint pt = MSG(CGPoint, ev, "locationInWindow");
              int i = (int)floor(
                  (CGRectGetMaxY(rect(p.listView, "frame")) - pt.y - 4 - (tasks.edit ? tasks.editorHeight : 0)) /
                  TaskRow);
              if (i != tasks.hover) {
                  tasks.hover = i;
                  taskAccessibility();
                  ONE(void, p.listView, "setNeedsDisplay:", BOOL, YES);
              }
              return ev;
          }
          if (MSG(BOOL, (tasks.edit ? tasks.editor : GET(p.searchField, "currentEditor")), "hasMarkedText"))
              return ev;
          unsigned key = MSG(unsigned short, ev, "keyCode");
          unsigned long mods = MSG(unsigned long, ev, "modifierFlags");
          if (key == kVK_ANSI_V && (mods & (1UL << 20)) && !tasks.picking) {
              if (taskPaste())
                  return NULL;
          }
          return taskKey(key, mods) ? NULL : ev;
        });
    tasks.outside = ((id (*)(id, SEL, unsigned long long, void (^)(id)))objc_msgSend)(
        (id)CLS("NSEvent"), sel_registerName("addGlobalMonitorForEventsMatchingMask:handler:"),
        (1ULL << 1) | (1ULL << 3), ^(id ev) {
          (void)ev;
          if (!tasks.busy && !tasks.edit && !tasks.picking)
              taskClose();
        });
}
