#pragma once
#include "orbit.h"

enum { SnapAssistMaxRegions = 8 };

typedef struct {
    int left, right, top, bottom, x, y;
} SnapAssistGaps;

typedef struct {
    CGRect rects[SnapAssistMaxRegions];
    int count;
} SnapAssistRegions;

typedef struct {
    int cols, visibleRows, totalRows;
    double cellW, cellH, thumbH, labelH, gapX, gapY;
    CGRect gridOrigin;
    CGRect content;
} SnapAssistGrid;

SnapAction snapActionFromManual(ManualAction action);
bool snapAssistWindowOccupies(CGRect windowRect, CGRect region);
SnapAssistRegions snapAssistRegions(SnapAction action, CGRect snapped, CGRect display, SnapAssistGaps gaps,
                                    const CGRect *existing, int existingCount);
SnapAssistGrid snapAssistGridLayout(CGRect panelBounds, int itemCount);
CGRect snapAssistCardRect(SnapAssistGrid grid, int index, int scrollRow);
CGRect snapAssistAspectFit(CGRect box, CGSize source);
int snapAssistMoveSelection(int selected, int count, int cols, int dx, int dy);
