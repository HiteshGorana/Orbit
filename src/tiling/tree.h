#pragma once
#include "orbit.h"

// Containers own their children. Leaves refer to slots in the compact window array.
typedef struct Node Node;
struct Node {
    Node *parent, *prev, *next, *first, *last;
    int index;
    bool vertical, accordion, pending, visible;
    double weight, span, limit;
    CGSize minimum;
    uint64_t recent;
};
void insertNode(Node *parent, Node *before, Node *node);
void detach(Node *node);
Node *wrap(Node *child, bool vertical);
void normalize(Node *parent, bool flattenContainers);
void prune(Node *parent, Node *root, bool flattenContainers);
void flatten(Node *root);
void balance(Node *root);
Node *adjacent(Node *leaf, bool vertical, bool positive);
Node *edgeLeaf(Node *node, bool vertical, bool positive);
void resizeNode(Node *leaf, const char *dimension, int delta);
// Move a shared divider, respecting the two visible neighbours' minimum spans.
bool resizeDivider(Node *leaf, bool vertical, bool trailing, double delta);
