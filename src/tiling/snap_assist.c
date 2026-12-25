#include "tiling/snap_assist.h"
#include <math.h>

static const double AssistMinRegionW = 160.;
static const double AssistMinRegionH = 140.;

SnapAction snapActionFromManual(ManualAction action) {
    switch (action) {
    case ManualLeft:
        return SnapActLeftHalf;
    case ManualRight:
        return SnapActRightHalf;
    case ManualTop:
        return SnapActTopHalf;
    case ManualBottom:
        return SnapActBottomHalf;
    case ManualTopLeft:
        return SnapActTopLeft;
    case ManualTopRight:
        return SnapActTopRight;
    case ManualBottomLeft:
        return SnapActBottomLeft;
    case ManualBottomRight:
        return SnapActBottomRight;
    case ManualLeftThird:
        return SnapActLeftThird;
    case ManualMiddleThird:
        return SnapActCenterThird;
    case ManualRightThird:
        return SnapActRightThird;
    case ManualMaximize:
        return SnapActMaximize;
    case ManualCenter:
        return SnapActCenter;
    default:
        return SnapActNone;
    }
}

bool snapAssistWindowOccupies(CGRect windowRect, CGRect region) {
    if (CGRectIsEmpty(windowRect) || CGRectIsEmpty(region))
        return false;
    CGRect overlap = CGRectIntersection(windowRect, region);
    if (CGRectIsNull(overlap) || CGRectIsEmpty(overlap))
        return false;
    double overlapArea = overlap.size.width * overlap.size.height;
    double regionArea = region.size.width * region.size.height;
    double winArea = windowRect.size.width * windowRect.size.height;
    if (regionArea <= 0 || winArea <= 0)
        return false;
    return (overlapArea / regionArea) >= 0.72 && (overlapArea / winArea) >= 0.72;
}

static void appendRegion(SnapAssistRegions *out, CGRect r, const CGRect *existing, int existingCount) {
    if (out->count >= SnapAssistMaxRegions)
        return;
    r.origin.x = round(r.origin.x);
    r.origin.y = round(r.origin.y);
    r.size.width = floor(r.size.width);
    r.size.height = floor(r.size.height);
    if (r.size.width < AssistMinRegionW || r.size.height < AssistMinRegionH)
        return;
    for (int i = 0; i < existingCount; i++)
        if (snapAssistWindowOccupies(existing[i], r))
            return;
    out->rects[out->count++] = r;
}

SnapAssistRegions snapAssistRegions(SnapAction action, CGRect snapped, CGRect display, SnapAssistGaps gaps,
                                    const CGRect *existing, int existingCount) {
    SnapAssistRegions out = {0};
    if (action == SnapActNone || action == SnapActMaximize || action == SnapActCenter || CGRectIsEmpty(display) ||
        CGRectIsEmpty(snapped))
        return out;

    double gx = fmax(0., (double)gaps.x);
    double gy = fmax(0., (double)gaps.y);
    double gl = fmax(0., (double)gaps.left);
    double gr = fmax(0., (double)gaps.right);
    double gt = fmax(0., (double)gaps.top);
    double gb = fmax(0., (double)gaps.bottom);

    CGRect usable = CGRectMake(display.origin.x + gl, display.origin.y + gt, fmax(0., display.size.width - gl - gr),
                               fmax(0., display.size.height - gt - gb));
    if (usable.size.width < AssistMinRegionW || usable.size.height < AssistMinRegionH)
        return out;

    CGRect clamped = CGRectIntersection(snapped, usable);
    if (CGRectIsNull(clamped) || CGRectIsEmpty(clamped))
        return out;
    if (clamped.size.width >= usable.size.width * 0.90 && clamped.size.height >= usable.size.height * 0.90)
        return out;

    double ux = usable.origin.x, uy = usable.origin.y, uw = usable.size.width, uh = usable.size.height;
    double uMaxX = CGRectGetMaxX(usable), uMaxY = CGRectGetMaxY(usable);

    switch (action) {
    case SnapActLeftHalf: {
        double rx = CGRectGetMaxX(clamped) + gx;
        appendRegion(&out, CGRectMake(rx, uy, uMaxX - rx, uh), existing, existingCount);
        break;
    }
    case SnapActRightHalf: {
        double lw = clamped.origin.x - gx - ux;
        appendRegion(&out, CGRectMake(ux, uy, lw, uh), existing, existingCount);
        break;
    }
    case SnapActTopHalf: {
        double by = CGRectGetMaxY(clamped) + gy;
        appendRegion(&out, CGRectMake(ux, by, uw, uMaxY - by), existing, existingCount);
        break;
    }
    case SnapActBottomHalf: {
        double th = clamped.origin.y - gy - uy;
        appendRegion(&out, CGRectMake(ux, uy, uw, th), existing, existingCount);
        break;
    }
    case SnapActTopLeft:
    case SnapActTopRight:
    case SnapActBottomLeft:
    case SnapActBottomRight: {
        double lw = floor((uw - gx) / 2.);
        double rw = uw - lw - gx;
        double th = floor((uh - gy) / 2.);
        double bh = uh - th - gy;
        CGRect q[4] = {
            CGRectMake(ux, uy, lw, th),
            CGRectMake(ux + lw + gx, uy, rw, th),
            CGRectMake(ux, uy + th + gy, lw, bh),
            CGRectMake(ux + lw + gx, uy + th + gy, rw, bh),
        };
        static const int order[4][3] = {
            {1, 2, 3}, // TopLeft -> TR, BL, BR
            {0, 2, 3}, // TopRight -> TL, BL, BR
            {3, 0, 1}, // BottomLeft -> BR, TL, TR
            {2, 0, 1}, // BottomRight -> BL, TL, TR
        };
        int idx = action - SnapActTopLeft;
        for (int i = 0; i < 3; i++)
            appendRegion(&out, q[order[idx][i]], existing, existingCount);
        break;
    }
    case SnapActLeftThird:
    case SnapActCenterThird:
    case SnapActRightThird: {
        double availW = uw - 2. * gx;
        double w0 = floor(availW / 3.);
        double w1 = floor(availW * 2. / 3.) - w0;
        double w2 = availW - w0 - w1;
        CGRect col[3] = {
            CGRectMake(ux, uy, w0, uh),
            CGRectMake(ux + w0 + gx, uy, w1, uh),
            CGRectMake(ux + w0 + gx + w1 + gx, uy, w2, uh),
        };
        static const int order[3][2] = {
            {1, 2}, // LeftThird -> Center, Right
            {0, 2}, // CenterThird -> Left, Right
            {1, 0}, // RightThird -> Center, Left
        };
        int idx = action - SnapActLeftThird;
        for (int i = 0; i < 2; i++)
            appendRegion(&out, col[order[idx][i]], existing, existingCount);
        break;
    }
    case SnapActLeftTwoThirds: {
        double rx = CGRectGetMaxX(clamped) + gx;
        appendRegion(&out, CGRectMake(rx, uy, uMaxX - rx, uh), existing, existingCount);
        break;
    }
    case SnapActRightTwoThirds: {
        double lw = clamped.origin.x - gx - ux;
        appendRegion(&out, CGRectMake(ux, uy, lw, uh), existing, existingCount);
        break;
    }
    case SnapActCustom: {
        double rightW = uMaxX - (CGRectGetMaxX(clamped) + gx);
        double leftW = clamped.origin.x - gx - ux;
        double botH = uMaxY - (CGRectGetMaxY(clamped) + gy);
        double topH = clamped.origin.y - gy - uy;
        bool hasVert = topH >= AssistMinRegionH || botH >= AssistMinRegionH;
        double sideY = hasVert ? clamped.origin.y : uy;
        double sideH = hasVert ? clamped.size.height : uh;
        if (rightW >= AssistMinRegionW)
            appendRegion(&out, CGRectMake(CGRectGetMaxX(clamped) + gx, sideY, rightW, sideH), existing, existingCount);
        if (leftW >= AssistMinRegionW)
            appendRegion(&out, CGRectMake(ux, sideY, leftW, sideH), existing, existingCount);
        if (botH >= AssistMinRegionH)
            appendRegion(&out, CGRectMake(ux, CGRectGetMaxY(clamped) + gy, uw, botH), existing, existingCount);
        if (topH >= AssistMinRegionH)
            appendRegion(&out, CGRectMake(ux, uy, uw, topH), existing, existingCount);
        break;
    }
    default:
        break;
    }
    return out;
}

SnapAssistGrid snapAssistGridLayout(CGRect panelBounds, int itemCount) {
    SnapAssistGrid g = {0};
    double w = panelBounds.size.width;
    double h = panelBounds.size.height;
    double headerH = 46.;
    double footerH = 38.;
    double padX = fmin(22., fmax(14., round(w * 0.03)));
    double padY = fmin(18., fmax(12., round(h * 0.022)));
    g.content = CGRectMake(padX, footerH + padY, fmax(1., w - 2. * padX), fmax(1., h - headerH - footerH - 2. * padY));
    g.gapX = 16.;
    g.gapY = 16.;
    g.labelH = 26.;
    if (itemCount <= 0)
        return g;

    double cw = g.content.size.width;
    double ch = g.content.size.height;
    int maxCols = (int)fmax(1., fmin(4., floor((cw + g.gapX) / 160.)));
    if (maxCols > itemCount)
        maxCols = itemCount;
    int maxVisRows = (int)fmax(1., fmin(4., floor((ch + g.gapY) / 124.)));

    int cols = 1;
    if (itemCount == 1) {
        cols = 1;
    } else if (itemCount == 2) {
        // Stack vertically in tall regions; place side-by-side in wide or square regions.
        cols = (ch > cw * 1.05 || maxCols < 2) ? 1 : 2;
    } else {
        double bestScore = -1.;
        for (int c = 1; c <= maxCols; c++) {
            int r = (itemCount + c - 1) / c;
            int visR = r < maxVisRows ? r : maxVisRows;
            double cellW = (cw - (c - 1) * g.gapX) / c;
            double cellH = (ch - (visR - 1) * g.gapY) / visR;
            double thumbH = fmax(48., cellH - g.labelH);
            double fitW = fmin(cellW, thumbH * 1.6);
            double fitH = fmin(thumbH, cellW / 1.6);
            int shown = c * visR < itemCount ? c * visR : itemCount;
            double score = fitW * fitH * (double)shown;
            if (r <= maxVisRows)
                score *= 1.15;
            if (score > bestScore) {
                bestScore = score;
                cols = c;
            }
        }
    }
    if (cols > itemCount)
        cols = itemCount;

    g.cols = cols;
    g.totalRows = (itemCount + cols - 1) / cols;
    g.visibleRows = g.totalRows < maxVisRows ? g.totalRows : maxVisRows;

    double availCellW = (cw - (g.cols - 1) * g.gapX) / g.cols;
    double availCellH = (ch - (g.visibleRows - 1) * g.gapY) / g.visibleRows;
    double thumbH = fmax(48., availCellH - g.labelH);
    if (g.cols == 1 && g.visibleRows == 1)
        thumbH = fmin(thumbH, availCellW * 0.80);

    g.cellW = floor(availCellW);
    g.thumbH = floor(thumbH);
    g.cellH = g.thumbH + g.labelH;

    double totalW = g.cols * g.cellW + (g.cols - 1) * g.gapX;
    double totalH = g.visibleRows * g.cellH + (g.visibleRows - 1) * g.gapY;
    g.gridOrigin = CGRectMake(floor(g.content.origin.x + (cw - totalW) * 0.5),
                              floor(g.content.origin.y + (ch - totalH) * 0.5), totalW, totalH);
    return g;
}

CGRect snapAssistCardRect(SnapAssistGrid grid, int index, int scrollRow) {
    if (grid.cols <= 0 || index < 0)
        return CGRectZero;
    int row = index / grid.cols - scrollRow;
    int col = index % grid.cols;
    if (row < 0 || row >= grid.visibleRows)
        return CGRectZero;
    double x = grid.gridOrigin.origin.x + col * (grid.cellW + grid.gapX);
    // AppKit bottom-left coordinates: row 0 is at the top of gridOrigin.
    double y = CGRectGetMaxY(grid.gridOrigin) - (row + 1) * grid.cellH - row * grid.gapY;
    return CGRectMake(x, y, grid.cellW, grid.cellH);
}

CGRect snapAssistAspectFit(CGRect box, CGSize source) {
    if (CGRectIsEmpty(box) || source.width <= 0 || source.height <= 0)
        return box;
    double sx = box.size.width / source.width;
    double sy = box.size.height / source.height;
    double scale = fmin(sx, sy);
    double w = round(source.width * scale);
    double h = round(source.height * scale);
    return CGRectMake(round(box.origin.x + (box.size.width - w) * 0.5),
                      round(box.origin.y + (box.size.height - h) * 0.5), w, h);
}

int snapAssistMoveSelection(int selected, int count, int cols, int dx, int dy) {
    if (count <= 0)
        return -1;
    if (selected < 0 || selected >= count)
        return 0;
    if (cols < 1)
        cols = 1;
    if (dx != 0) {
        int next = (selected + dx) % count;
        return next < 0 ? next + count : next;
    }
    if (dy != 0) {
        int next = selected + dy * cols;
        if (next >= 0 && next < count)
            return next;
        if (dy > 0) {
            int col = selected % cols;
            return col < count ? col : count - 1;
        }
        int col = selected % cols;
        int lastRow = (count - 1) / cols;
        int target = lastRow * cols + col;
        return target < count ? target : (lastRow > 0 ? (lastRow - 1) * cols + col : count - 1);
    }
    return selected;
}
