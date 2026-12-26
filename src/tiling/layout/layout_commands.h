#pragma once

static void swapLeaves(Node *a, Node *b) {
    int i = a->index, j = b->index;
    a->index = j;
    b->index = i;
    wins[i].leaf = b;
    wins[j].leaf = a;
}
static void swapCommand(Window *w, const char *cmd) {
    Node *leaf = w->leaf;
    if (!leaf)
        return;
    bool wrapAround = strstr(cmd, "--wrap-around ") != NULL;
    const char *dir = strrchr(cmd, ' ') + 1;
    bool vertical = !strcmp(dir, "up") || !strcmp(dir, "down");
    bool positive = !strcmp(dir, "right") || !strcmp(dir, "down") || !strcmp(dir, "dfs-next");
    Node *target = NULL;
    Node *root = &currentDesktop()->root;
    if (!strncmp(dir, "dfs-", 4)) {
        Node *x = leaf;
        while (x->parent && !target) {
            for (Node *s = positive ? x->next : x->prev; s; s = positive ? s->next : s->prev)
                if (s->visible) {
                    target = s;
                    break;
                }
            x = x->parent;
        }
        if (!target && wrapAround)
            target = root;
        while (target && target->index < 0) {
            Node *child = positive ? target->first : target->last;
            while (child && !child->visible)
                child = positive ? child->next : child->prev;
            target = child;
        }
    } else {
        target = adjacent(leaf, vertical, positive);
        if (!target && wrapAround)
            target = root;
        target = edgeLeaf(target, vertical, positive);
    }
    if (!target || target == leaf)
        return;
    int other = target->index;
    swapLeaves(leaf, target);
    if (strstr(cmd, "--swap-focus "))
        raiseWindow(other);
}
static void orient(Node *p, bool vertical) {
    if (p->vertical == vertical)
        return;
    p->vertical = vertical;
    if (cfg.opposite)
        while (p->parent) {
            p->parent->vertical = !p->vertical;
            p = p->parent;
        }
}
static void changeLayout(Window *w, const char *arg) {
    if (!strcmp(arg, "floating tiling") || !strcmp(arg, "floating") || !strcmp(arg, "tiling")) {
        if (!w)
            return;
        bool floating = !strcmp(arg, "floating tiling") ? !w->floating : !strcmp(arg, "floating");
        if (floating == w->floating)
            return;
        rememberFloating(w);
        w->floating = floating;
        w->full = false;
        if (floating) {
            removeLeaf(w);
            place(w, w->floatingFrame);
        } else
            w->last = CGRectZero;
        return;
    }
    if (w && w->floating)
        return;
    Node *p = w && w->leaf ? w->leaf->parent : &currentDesktop()->root;
    if (!strcmp(arg, "horizontal") || !strcmp(arg, "vertical"))
        orient(p, *arg == 'v');
    else {
        bool accordion = strstr(arg, "accordion") != NULL;
        if (strchr(arg, ' ') && p->accordion == accordion)
            orient(p, !p->vertical);
        else if (arg[1] == '_')
            orient(p, *arg == 'v');
        p->accordion = accordion;
    }
}
// With flattening disabled, alternating perpendicular moves can add
// one level per keystroke even when only two windows exist.
static bool canDeepen(Node *node, int remaining) {
    if (!remaining)
        return false;
    for (Node *c = node->first; c; c = c->next)
        if (!canDeepen(c, remaining - 1))
            return false;
    return true;
}
static void navigate(Window *w, const char *cmd, const char *dir) {
    bool vertical = !strcmp(dir, "up") || !strcmp(dir, "down");
    bool positive = !strcmp(dir, "right") || !strcmp(dir, "down");
    Node *leaf = w->leaf;
    Node *target = adjacent(leaf, vertical, positive);
    Node *dest = edgeLeaf(target, vertical, positive);
    if (!strncmp(cmd, "focus ", 6)) {
        int j = dest ? dest->index : neighbor((int)(w - wins), dir);
        if (j >= 0)
            raiseWindow(j);
        return;
    }
    if (!leaf)
        return;

    if (!strncmp(cmd, "join-with ", 10)) {
        if (!target)
            return;
        Node *container = target->index < 0 ? target : wrap(target, !vertical);
        if (!container)
            return;
        detach(leaf);
        leaf->weight = container->first ? container->first->weight : 1;
        insertNode(container, positive ? container->first : NULL, leaf);
        return;
    }
    if (!target || target->parent != leaf->parent) {
        // Leaving a nested group inserts beside its parent, or creates a
        // perpendicular outer split when moving out of the root.
        Node *p = leaf->parent;
        if (p->parent) {
            detach(leaf);
            leaf->weight = p->weight;
            insertNode(p->parent, positive ? p->next : p, leaf);
        } else if (p->vertical != vertical && p->first != p->last) {
            if (!canDeepen(p, WINDOWS))
                return;
            Node *group = calloc(1, sizeof *group);
            if (!group)
                return;
            group->index = -1;
            group->weight = 1;
            group->vertical = p->vertical;
            group->accordion = p->accordion;
            detach(leaf);
            leaf->weight = 1;
            while (p->first) {
                Node *c = p->first;
                detach(c);
                insertNode(group, NULL, c);
            }
            p->vertical = vertical;
            p->accordion = false;
            insertNode(p, NULL, group);
            insertNode(p, positive ? NULL : group, leaf);
        }
    } else if (target->index >= 0)
        swapLeaves(leaf, target);
    else {
        detach(leaf);
        leaf->weight = dest->weight;
        insertNode(dest->parent, positive ? dest : dest->next, leaf);
    }
}

static void splitTile(Node *leaf, const char *direction) {
    Node *p = leaf->parent;
    bool v = !strcmp(direction, "opposite") ? !p->vertical : !strcmp(direction, "vertical");
    if (p->first == p->last)
        orient(p, v);
    else {
        Node *group = wrap(leaf, v);
        if (group) {
            group->pending = true;
            if (cfg.opposite)
                orient(p, !v);
        }
    }
}
