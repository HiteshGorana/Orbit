// Link only the layout and tree modules. No manager, global configuration or AX mocks.
#include "tiling/layout/layout_constraints.h"
#include "tiling/snap_assist.h"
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

    // Snap Assist region detection across halves, quarters, thirds, two-thirds, custom and gaps.
    CGRect mon = CGRectMake(0, 25, 1440, 875);
    SnapAssistGaps noGaps = {0};
    SnapAssistGaps gaps = {.left = 10, .right = 10, .top = 10, .bottom = 10, .x = 12, .y = 12};

    // Halves without and with gaps.
    SnapAssistRegions r = snapAssistRegions(SnapActLeftHalf, CGRectMake(0, 25, 720, 875), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(720, 25, 720, 875)));
    r = snapAssistRegions(SnapActRightHalf, CGRectMake(720, 25, 720, 875), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(0, 25, 720, 875)));
    r = snapAssistRegions(SnapActTopHalf, CGRectMake(0, 25, 1440, 437), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(0, 462, 1440, 438)));
    r = snapAssistRegions(SnapActBottomHalf, CGRectMake(0, 462, 1440, 438), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(0, 25, 1440, 437)));
    r = snapAssistRegions(SnapActLeftHalf, CGRectMake(10, 35, 704, 855), mon, gaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(726, 35, 704, 855)));

    // Oversized background window must NOT mark the right half as occupied.
    CGRect bgFull[1] = {mon};
    r = snapAssistRegions(SnapActLeftHalf, CGRectMake(0, 25, 720, 875), mon, noGaps, bgFull, 1);
    assert(r.count == 1);
    // A window fitted into the right half marks the layout complete (0 remaining).
    CGRect occupiedRight[1] = {CGRectMake(720, 25, 720, 875)};
    r = snapAssistRegions(SnapActLeftHalf, CGRectMake(0, 25, 720, 875), mon, noGaps, occupiedRight, 1);
    assert(r.count == 0);

    // Quarters: 3 remaining, or fewer when some are already occupied.
    r = snapAssistRegions(SnapActTopLeft, CGRectMake(0, 25, 720, 437), mon, noGaps, NULL, 0);
    assert(r.count == 3);
    CGRect occupiedTR[1] = {CGRectMake(720, 25, 720, 437)};
    r = snapAssistRegions(SnapActTopLeft, CGRectMake(0, 25, 720, 437), mon, noGaps, occupiedTR, 1);
    assert(r.count == 2);

    // Thirds and two-thirds.
    r = snapAssistRegions(SnapActLeftThird, CGRectMake(0, 25, 480, 875), mon, noGaps, NULL, 0);
    assert(r.count == 2 && r.rects[0].origin.x == 480 && r.rects[1].origin.x == 960);
    r = snapAssistRegions(SnapActLeftTwoThirds, CGRectMake(0, 25, 960, 875), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(960, 25, 480, 875)));
    r = snapAssistRegions(SnapActRightTwoThirds, CGRectMake(480, 25, 960, 875), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(0, 25, 480, 875)));

    // Custom snap regions (full-height 40% left, corner 60%x50%).
    r = snapAssistRegions(SnapActCustom, CGRectMake(0, 25, 576, 875), mon, noGaps, NULL, 0);
    assert(r.count == 1 && CGRectEqualToRect(r.rects[0], CGRectMake(576, 25, 864, 875)));
    r = snapAssistRegions(SnapActCustom, CGRectMake(0, 25, 864, 437), mon, noGaps, NULL, 0);
    assert(r.count == 2);

    // Maximized, center, and none are skipped.
    assert(snapAssistRegions(SnapActMaximize, mon, mon, noGaps, NULL, 0).count == 0);
    assert(snapAssistRegions(SnapActCenter, CGRectMake(200, 120, 1000, 650), mon, noGaps, NULL, 0).count == 0);
    assert(snapAssistRegions(SnapActCustom, CGRectMake(10, 30, 1420, 865), mon, noGaps, NULL, 0).count == 0);

    // Adaptive grid, vertical/horizontal stacking, aspect fit, and keyboard navigation.
    SnapAssistGrid gTall2 = snapAssistGridLayout(CGRectMake(0, 0, 720, 875), 2);
    assert(gTall2.cols == 1 && gTall2.visibleRows == 2);
    SnapAssistGrid gWide2 = snapAssistGridLayout(CGRectMake(0, 0, 1440, 438), 2);
    assert(gWide2.cols == 2 && gWide2.visibleRows == 1);
    SnapAssistGrid g = snapAssistGridLayout(CGRectMake(0, 0, 720, 875), 4);
    assert(g.cols == 2 && g.visibleRows == 2 && g.totalRows == 2);
    SnapAssistGrid g6 = snapAssistGridLayout(CGRectMake(0, 0, 720, 875), 6);
    assert(g6.cols == 2 && g6.visibleRows == 3 && g6.totalRows == 3);
    SnapAssistGrid g9 = snapAssistGridLayout(CGRectMake(0, 0, 720, 875), 9);
    assert(g9.cols == 3 && g9.visibleRows == 3 && g9.totalRows == 3);
    CGRect c0 = snapAssistCardRect(g, 0, 0), c3 = snapAssistCardRect(g, 3, 0);
    assert(!CGRectIsEmpty(c0) && !CGRectIsEmpty(c3) && c0.origin.y > c3.origin.y);
    CGRect fit = snapAssistAspectFit(CGRectMake(0, 0, 200, 200), CGSizeMake(400, 200));
    assert(fit.size.width == 200 && fit.size.height == 100 && fit.origin.y == 50);
    assert(snapAssistMoveSelection(0, 4, 2, 1, 0) == 1);
    assert(snapAssistMoveSelection(0, 4, 2, -1, 0) == 3);
    assert(snapAssistMoveSelection(0, 4, 2, 0, 1) == 2);
    assert(snapAssistMoveSelection(0, 4, 2, 0, -1) == 2);
    assert(snapActionFromManual(ManualLeft) == SnapActLeftHalf && snapActionFromManual(ManualRestore) == SnapActNone);

    puts("Isolated layout geometry and normalization passed");
    return 0;
}
