// Link only the layout and tree modules. No manager, global configuration or AX mocks.
#include "tiling/layout/layout_constraints.h"
#include <assert.h>

int main(void) {
    static const Config config = {.x = 10};
    Node root = {.index = -1, .visible = true};
    Node left = {.index = 0, .visible = true, .weight = 1, .minimum = {70, 10}};
    Node right = {.index = 1, .visible = true, .weight = 1, .minimum = {10, 20}};
    insertNode(&root, NULL, &left);
    insertNode(&root, NULL, &right);
    CGRect area = CGRectMake(5, 10, 110, 40);
    assert(CGSizeEqualToSize(measureMinimum(&root), CGSizeMake(80, 20)));
    layoutTiles(&root, area, &config, true, NULL);
    assert(left.span == 70 && right.span == 30);
    __block int visits = 0;
    layoutTiles(&root, area, &config, true, ^(int index, CGRect frame) {
      assert(index == visits++);
      CGRect expected = index ? CGRectMake(85, 10, 30, 40) : CGRectMake(5, 10, 70, 40);
      assert(CGRectEqualToRect(frame, expected));
    });
    assert(visits == 2);

    // A shared edge can hit a minimum, skip a hidden sibling or have no neighbour.
    assert(!resizeDivider(&left, false, false, 10));
    assert(!resizeDivider(&left, false, true, -10));
    Node hidden = {.index = 2, .weight = 1};
    insertNode(&root, &right, &hidden);
    assert(resizeDivider(&left, false, true, 60));
    assert(left.weight == 90 && right.weight == 10 && hidden.weight == 50);
    assert(!resizeDivider(&left, true, true, 10));
    root.accordion = true;
    assert(!resizeDivider(&right, false, false, -10));
    root.accordion = false;
    detach(&hidden);

    Node *group = wrap(&left, true);
    assert(group);
    group->pending = false;
    normalize(&root, false);
    assert(root.first == group);
    normalize(&root, true);
    assert(root.first == &left && left.next == &right);
    puts("Isolated layout geometry and normalization passed");
    return 0;
}
