// Use the same AX mocks and invariant checks as the sanitizer model.
#define main modelMain
#include "../tiling/model.c"
#undef main
#include <sys/resource.h>
#include <time.h>

enum { Samples = 300 };
static int compareNs(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static void branch(Node *parent, int first, int end, bool deep) {
    if (end - first == 1) {
        Node *leaf = wins[first].leaf;
        detach(leaf);
        insertNode(parent, NULL, leaf);
        return;
    }
    Node *group = calloc(1, sizeof *group);
    assert(group);
    group->index = -1;
    group->weight = 1;
    group->vertical = !parent->vertical;
    insertNode(parent, NULL, group);
    int mid = deep ? first + 1 : (first + end) / 2;
    branch(group, first, mid, deep);
    branch(group, mid, end, deep);
}

static void shape(int count, bool deep) {
    Node *root = &spaces[0].root;
    int mid = deep ? 1 : count / 2;
    branch(root, 0, mid, deep);
    branch(root, mid, count, deep);
    assert(checkTree(root, 0) == count);
}

static void measure(const char *op, int count, bool deep) {
    uint64_t ns[Samples], cpu = 0;
    int totalWrites = 0, totalLayouts = 0;
    Node *root = &spaces[0].root;
    bool rebuild = !strcmp(op, "flatten"), batch = !strcmp(op, "attach");
    bool exitBatch = !strcmp(op, "forget");
    Window saved[WINDOWS];
    if (exitBatch)
        for (int k = 0; k < count; k++) {
            wins[k].pid = 42;
            saved[k] = wins[k];
            saved[k].leaf = NULL;
            CFRetain(saved[k].ax);
        }
    for (int j = 0; j < Samples; j++) {
        if (rebuild && j)
            shape(count, deep);
        if (batch) {
            for (int k = 0; k < count; k++) {
                detach(wins[k].leaf);
                wins[k].spare = wins[k].leaf;
                wins[k].leaf = NULL;
            }
        }
        int start = writes, layouts = layoutCount;
        uint64_t c = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
        uint64_t t = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        if (exitBatch)
            forget(42);
        else if (!strcmp(op, "snapshot")) {
            LayoutState snapshot = captureLayout(0);
            assert(snapshot.end == cfg.n + n && records[1].token == wins[0].token);
        } else if (rebuild)
            flatten(root);
        else if (!strcmp(op, "lookup"))
            assert(find(wins[n - 1].ax, wins[n - 1].pid) == n - 1);
        else if (!strcmp(op, "swap"))
            command(j % 2 ? "swap --wrap-around dfs-prev" : "swap --wrap-around dfs-next");
        else if (!strcmp(op, "monitor"))
            command("move-workspace-to-monitor --wrap-around next");
        else if (batch || !strcmp(op, "layout"))
            layout();
        else if (!strcmp(op, "switch"))
            switchTo((current + 1) % cfg.n);
        else if (!strcmp(op, "resize"))
            command(j % 2 ? "resize smart -1" : "resize smart +1");
        else if (!strcmp(op, "focus"))
            command(j % 2 ? "focus left" : "focus right");
        else
            command(op);
        ns[j] = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - t;
        cpu += clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - c;
        totalWrites += writes - start;
        totalLayouts += layoutCount - layouts;
        if (exitBatch) {
            assert(!n && !root->first && !root->last);
            while (n < count) {
                wins[n] = saved[n];
                CFRetain(wins[n].ax);
                CFRetain(wins[n].application);
                n++;
            }
            layout();
            shape(count, deep);
        }
        assert(checkTree(root, 0) == count);
        if (rebuild || batch) {
            int i = 0;
            for (Node *x = root->first; x; x = x->next)
                assert(x->index == i++ && x->weight == 1);
            assert(i == count);
        }
    }
    if (exitBatch)
        for (int k = 0; k < count; k++)
            CFRelease(saved[k].ax);
    struct rusage usage;
    assert(!getrusage(RUSAGE_SELF, &usage));
    qsort(ns, Samples, sizeof *ns, compareNs);
    printf("%d,%d,%d,%s,%s,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%ld\n", n, cfg.n, count,
           batch || !strcmp(op, "snapshot") ? "flat"
           : deep                           ? "deep"
                                            : "balanced",
           op, Samples, totalLayouts, totalWrites, cpu / 1e6, ns[149] / 1e3, ns[284] / 1e3, ns[296] / 1e3,
           usage.ru_maxrss);
}

int main(void) {
    puts("windows,spaces,active,shape,op,samples,layouts,writes,cpu_ms,p50_us,p95_us,p99_us,peak_bytes");
    int sizes[] = {10, 50, 100, 250, 500};
    for (int i = 0; i < 5; i++)
        for (int multi = 0; multi <= 1; multi++)
            for (int deep = 0; deep <= 1; deep++) {
                memset(spaces, 0, sizeof spaces);
                cfg.n = screenCount = multi ? 3 : 1;
                cfg.flatten = cfg.opposite = true;
                int count = sizes[i] / cfg.n;
                for (current = 0; current < cfg.n; current++) {
                    spaces[current].screen = current;
                    while (n < sizes[i] * (current + 1) / cfg.n)
                        addWindow();
                    layout();
                }
                current = 0;
                shape(count, deep);
                layout();
                measure("layout", count, deep);
                measure("focus", count, deep);
                measure("resize", count, deep);
                measure("balance-sizes", count, deep);
                measure("lookup", count, deep);
                measure("swap", count, deep);
                if (multi) {
                    measure("monitor", count, deep);
                    measure("switch", count, deep);
                } else
                    measure("forget", count, deep);
                measure("flatten", count, deep);
                spaces[0].focus = NULL;
                if (!deep)
                    measure("attach", count, deep);
                while (n)
                    drop(n - 1);
            }
    for (int i = 0; i < 5; i++) {
        memset(spaces, 0, sizeof spaces);
        cfg.n = SPACES;
        current = 0;
        while (n < sizes[i]) {
            addWindow();
            wins[n - 1].ws = (n - 1) % SPACES;
            wins[n - 1].floating = (n - 1) % 4 == 3;
        }
        for (current = 0; current < cfg.n; current++)
            layout();
        current = 0;
        measure("snapshot", (n + SPACES - 1) / SPACES, false);
        while (n)
            drop(n - 1);
    }
    return 0;
}
