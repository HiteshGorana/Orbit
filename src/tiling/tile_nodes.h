#pragma once

static void prepare(Node *x, int focused);
static void removeLeaf(Window *w) {
    if (!w->leaf)
        return;
    Node *parent = w->leaf->parent;
    bool nested = parent->parent != NULL;
    detach(w->leaf);
    assert(!w->spare);
    w->spare = w->leaf;
    w->leaf = NULL;
    Node *root = &desktops[w->desktop].root;
    prune(parent, root, cfg.flatten);
    // Flattening can promote a group by one level. Inactive desktops
    // won't get the usual orientation pass during the next layout.
    if (nested && w->desktop != activeDesktop && cfg.flatten && cfg.opposite)
        prepare(root, -1);
}
void normalizeAll(void) {
    for (int d = 0; d < SPACES; d++) {
        Desktop *s = &desktops[d];
        if (!s->initialized)
            continue;
        normalize(&s->root, cfg.flatten);
        if (d != activeDesktop && cfg.opposite)
            prepare(&s->root, -1);
    }
}

// Local to one append-only registration or layout pass on the active desktop.
typedef struct {
    bool resolved;
    Node *anchor;
    double sum;
    int count;
} AttachBatch;
static void attach(int i, AttachBatch *batch) {
    Window *w = &wins[i];
    Desktop *s = currentDesktop();
    Node *leaf = w->spare ? w->spare : malloc(sizeof *leaf);
    if (!leaf)
        return;
    w->spare = NULL;
    *leaf = (Node){.index = i, .weight = 1};
    w->leaf = leaf;
    if (!batch->resolved) {
        batch->resolved = true;
        if (s->focus)
            for (int j = 0; j < n; j++)
                if (j != i && wins[j].desktop == activeDesktop && wins[j].ax == s->focus) {
                    batch->anchor = wins[j].leaf;
                    break;
                }
    }
    Node *anchor = batch->anchor;
    Node *p = anchor ? anchor->parent : &s->root;
    // Inserting in the middle changes floating-point summation order.
    // Only reuse the running total for unanchored root appends.
    if (anchor || !batch->count) {
        batch->sum = 0;
        batch->count = 0;
        for (Node *c = p->first; c; c = c->next) {
            batch->sum += c->weight;
            batch->count++;
        }
    }
    if (batch->count)
        leaf->weight = batch->sum / batch->count;
    insertNode(p, anchor ? anchor->next : NULL, leaf);
    batch->sum += leaf->weight;
    batch->count++;
    if (w->ax == s->focus)
        batch->anchor = leaf;
}
