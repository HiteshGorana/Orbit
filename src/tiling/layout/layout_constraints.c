#include "tiling/layout/layout_constraints.h"
#include <math.h>

CGRect layoutSlice(CGRect r, bool vertical, double start, double length) {
    if (vertical) {
        r.origin.y += round(start);
        r.size.height = fmax(1, round(start + length) - round(start));
    } else {
        r.origin.x += round(start);
        r.size.width = fmax(1, round(start + length) - round(start));
    }
    return r;
}

// Hard bounds exclude optional gaps. Accordion children intentionally share space.
CGSize measureMinimum(Node *x) {
    if (x->index >= 0) {
        CGSize m = x->minimum;
        return x->minimum = CGSizeMake(fmax(1, m.width), fmax(1, m.height));
    }
    CGSize m = CGSizeZero;
    for (Node *c = x->first; c; c = c->next) {
        if (!c->visible)
            continue;
        CGSize child = measureMinimum(c);
        m.width = x->vertical || x->accordion ? fmax(m.width, child.width) : m.width + child.width;
        m.height = !x->vertical || x->accordion ? fmax(m.height, child.height) : m.height + child.height;
    }
    return x->minimum = m;
}

// Freeze undersized children and divide the remaining points in the original
// weight ratios. Each pass fixes at least one child. span is scratch until sliced.
static double fit(Node *x, double usable, double total) {
    while (total > 0 && usable > 0) {
        double scale = usable / total;
        bool fixed = false;
        total = 0;
        for (Node *c = x->first; c; c = c->next) {
            if (!c->visible || c->span)
                continue;
            if (c->limit > scale * c->weight) {
                c->span = c->limit;
                usable -= c->limit;
                fixed = true;
            } else
                total += c->weight;
        }
        if (!fixed)
            return scale;
    }
    return 0;
}
void layoutTiles(Node *x, CGRect area, const Config *config, bool constrained, TileVisitor visit) {
    if (!x->visible)
        return;
    if (x->index >= 0) {
        if (visit)
            visit(x->index, area);
        return;
    }
    bool v = x->vertical;
    int count = 0, active = 0;
    double total = 0;
    for (Node *c = x->first; c; c = c->next)
        if (c->visible) {
            if (c->recent == x->recent && x->recent)
                active = count;
            count++;
            total += c->weight;
            if (constrained && !x->accordion) {
                c->limit = v ? c->minimum.height : c->minimum.width;
                c->span = 0;
            } else
                c->limit = 1;
        }
    double extent = v ? area.size.height : area.size.width;
    double required = constrained ? (v ? x->minimum.height : x->minimum.width) : count;
    double gap = fmin(v ? config->y : config->x, fmax(0, floor((extent - required) / fmax(1, count - 1))));
    double pad = fmin(config->pad, fmax(0, floor((extent - (constrained ? required : 1)) / 2)));
    double usable = extent - gap * (count - 1), offset = 0;
    double scale = constrained && !x->accordion ? fit(x, usable, total) : 0;
    int idx = 0;
    for (Node *c = x->first; c; c = c->next) {
        if (!c->visible)
            continue;
        CGRect tile;
        if (x->accordion) {
            double left = pad, right = pad;
            if (count == 1)
                left = right = 0;
            else if (!idx)
                left = 0;
            else if (idx == count - 1)
                right = 0;
            else if (idx == active - 1) {
                left = 0;
                right = 2 * pad;
            } else if (idx == active + 1) {
                left = 2 * pad;
                right = 0;
            }
            tile = layoutSlice(area, v, left, extent - left - right);
        } else if (constrained && required > extent) {
            // Impossible fit: share the deficit as overlap, anchoring oversized
            // tiles at the leading edge. Never ask for less than a known floor.
            double start = offset - idx * (required - extent) / fmax(1, count - 1);
            tile = layoutSlice(area, v, fmax(0, fmin(start, extent - c->limit)), c->limit);
            offset += c->limit;
        } else {
            double length = constrained ? fmax(c->limit, scale * c->weight) : usable * c->weight / total;
            tile = layoutSlice(area, v, offset, length);
            offset += length + gap;
        }
        c->span = v ? tile.size.height : tile.size.width;
        layoutTiles(c, tile, config, constrained, visit);
        idx++;
    }
}

void layoutMasterTiles(Node *tiles, int count, int orientation, double ratio, CGRect area, const Config *config,
                       TileVisitor visit) {
    if (!count)
        return;
    bool vertical = orientation == MasterTop || orientation == MasterBottom;
    bool reversed = orientation == MasterRight || orientation == MasterBottom;
    bool centered = orientation == MasterCentered && count >= 3;
    Node root = {.index = -1, .visible = true, .vertical = vertical};
    tiles[0].weight = ratio;
    insertNode(&root, NULL, tiles);
    Node stacks[2];
    for (int i = 0; i < (centered ? 2 : 1) && count > 1; i++) {
        stacks[i] =
            (Node){.index = -1, .visible = true, .vertical = !vertical, .weight = (1 - ratio) / (centered ? 2 : 1)};
        insertNode(&root, reversed || (centered && !i) ? tiles : NULL, &stacks[i]);
    }
    for (int i = 1; i < count; i++)
        insertNode(&stacks[centered ? (i - 1) % 2 : 0], NULL, &tiles[i]);
    measureMinimum(&root);
    layoutTiles(&root, area, config, true, visit);
}
