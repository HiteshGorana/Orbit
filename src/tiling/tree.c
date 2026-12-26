#include "tiling/tree.h"
#include <assert.h>
#include <math.h>
void insertNode(Node *p, Node *before, Node *node) {
    assert(!node->parent && (!before || before->parent == p));
    node->parent = p;
    node->next = before;
    node->prev = before ? before->prev : p->last;
    if (node->prev)
        node->prev->next = node;
    else
        p->first = node;
    if (before)
        before->prev = node;
    else
        p->last = node;
    if (p->first != p->last)
        p->pending = false;
}
void detach(Node *node) {
    Node *p = node->parent;
    if (!p)
        return;
    if (node->prev)
        node->prev->next = node->next;
    else
        p->first = node->next;
    if (node->next)
        node->next->prev = node->prev;
    else
        p->last = node->prev;
    node->prev = node->next = node->parent = NULL;
}
Node *wrap(Node *child, bool vertical) {
    int depth = 0;
    for (Node *x = child; x->parent; x = x->parent)
        if (++depth >= WINDOWS)
            return NULL;
    Node *p = calloc(1, sizeof *p);
    if (!p)
        return NULL;
    p->vertical = vertical;
    p->index = -1;
    p->weight = child->weight;
    insertNode(child->parent, child, p);
    detach(child);
    child->weight = 1;
    insertNode(p, NULL, child);
    return p;
}
static void promoteRoot(Node *p, bool flattenContainers) {
    // Keep the root container stable while promoting its only group.
    while (!p->parent && flattenContainers && p->first && p->first == p->last && p->first->index < 0 &&
           !p->first->pending) {
        Node *child = p->first;
        detach(child);
        p->vertical = child->vertical;
        p->accordion = child->accordion;
        while (child->first) {
            Node *x = child->first;
            detach(x);
            insertNode(p, NULL, x);
        }
        free(child);
    }
}
void normalize(Node *p, bool flattenContainers) {
    for (Node *c = p->first, *next; c; c = next) {
        next = c->next;
        if (c->index >= 0)
            continue;
        normalize(c, flattenContainers);
        if (!c->first) {
            detach(c);
            free(c);
            continue;
        }
        if (flattenContainers && !c->pending && c->first == c->last) {
            Node *only = c->first;
            detach(only);
            only->weight = c->weight;
            insertNode(p, c, only);
            detach(c);
            free(c);
        }
    }
    promoteRoot(p, flattenContainers);
}
// Walk only the ancestors of a detached leaf instead of rescanning the whole tree.
void prune(Node *p, Node *root, bool flattenContainers) {
    while (p && p->parent) {
        Node *parent = p->parent;
        if (!p->first) {
            detach(p);
            free(p);
            p = parent;
        } else if (flattenContainers && !p->pending && p->first == p->last) {
            Node *only = p->first;
            detach(only);
            only->weight = p->weight;
            insertNode(parent, p, only);
            detach(p);
            free(p);
            p = parent;
        } else
            break;
    }
    promoteRoot(root, flattenContainers);
}
void balance(Node *root) {
    for (Node *c = root->first; c; c = c->next) {
        c->weight = 1;
        balance(c);
    }
}
// Emit leaves in depth-first order directly before their top-level group.
// Each node is unlinked once, even in a chain of nested splits.
static void promoteLeaves(Node *group, Node *root, Node *before) {
    while (group->first) {
        Node *child = group->first;
        detach(child);
        if (child->index < 0)
            promoteLeaves(child, root, before);
        else {
            child->weight = 1;
            insertNode(root, before, child);
        }
    }
    detach(group);
    free(group);
}
void flatten(Node *root) {
    for (Node *c = root->first, *next; c; c = next) {
        next = c->next;
        if (c->index < 0)
            promoteLeaves(c, root, c);
        else
            c->weight = 1;
    }
}
// Walk outward until a sibling is available on the requested axis.
Node *adjacent(Node *leaf, bool vertical, bool positive) {
    for (Node *x = leaf; x && x->parent; x = x->parent) {
        if (x->parent->vertical != vertical)
            continue;
        for (Node *c = positive ? x->next : x->prev; c; c = positive ? c->next : c->prev)
            if (c->visible)
                return c;
    }
    return NULL;
}
Node *edgeLeaf(Node *x, bool vertical, bool positive) {
    while (x && x->index < 0) {
        Node *best = NULL;
        for (Node *c = x->first; c; c = c->next) {
            if (!c->visible)
                continue;
            if (x->vertical == vertical) {
                best = c;
                if (positive)
                    break;
            } else if (!best || c->recent > best->recent)
                best = c;
        }
        x = best;
    }
    return x;
}
// Rebase on the actual allocated point spans. Distribute the requested
// difference evenly, skipping siblings that reach their minimum.
void resizeNode(Node *x, const char *dim, int delta) {
    bool opposite = !strcmp(dim, "smart-opposite");
    for (; x && x->parent; x = x->parent) {
        Node *p = x->parent;
        if (p->accordion)
            continue;
        if (!strcmp(dim, "width") && p->vertical)
            continue;
        if (!strcmp(dim, "height") && !p->vertical)
            continue;
        // A newly attached leaf may still be waiting for its first layout.
        if (!x->span)
            return;
        int others = 0;
        double available = 0;
        for (Node *c = p->first; c; c = c->next)
            if (c->visible && c != x) {
                if (!c->span)
                    return;
                others++;
                available += c->span - c->limit;
            }
        if (!others)
            continue;
        if (opposite) {
            dim = p->vertical ? "width" : "height";
            opposite = false;
            continue;
        }
        // Keep hidden siblings in the same weight units when they reappear.
        double prior = 0, extent = 0;
        for (Node *c = p->first; c; c = c->next) {
            if (!c->visible)
                continue;
            prior += c->weight;
            extent += c->span;
        }
        double diff = fmax(x->limit - x->span, fmin(delta, available));
        if (!diff)
            return;
        for (Node *c = p->first; c; c = c->next)
            c->weight = c->visible ? c->span : c->weight * extent / prior;
        x->weight += diff;
        while (others && fabs(diff) > 1e-7) {
            double share = diff / others;
            int remaining = 0;
            for (Node *c = p->first; c; c = c->next) {
                if (!c->visible || c == x || (share > 0 && c->weight <= c->limit))
                    continue;
                double take = fmin(share, c->weight - c->limit);
                c->weight -= take;
                diff -= take;
                if (c->weight > c->limit)
                    remaining++;
            }
            others = remaining;
        }
        return;
    }
}

bool resizeDivider(Node *leaf, bool vertical, bool trailing, double delta) {
    for (Node *a = leaf; a && a->parent; a = a->parent) {
        Node *p = a->parent;
        if (p->vertical != vertical || p->accordion)
            continue;
        Node *b = trailing ? a->next : a->prev;
        while (b && !b->visible)
            b = trailing ? b->next : b->prev;
        if (!b)
            continue;
        double total = 0, extent = 0;
        for (Node *c = p->first; c; c = c->next)
            if (c->visible) {
                if (c->span < 1 || c->span < c->limit)
                    return false;
                total += c->weight;
                extent += c->span;
            }
        double change = fmax(a->limit - a->span, fmin(trailing ? delta : -delta, b->span - b->limit));
        if (!change || total <= 0)
            return false;
        for (Node *c = p->first; c; c = c->next)
            c->weight = c->visible ? c->span : c->weight * extent / total;
        a->weight += change;
        b->weight -= change;
        return true;
    }
    return false;
}
