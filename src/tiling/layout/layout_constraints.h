#pragma once
#include "tiling/tree.h"

typedef void (^TileVisitor)(int index, CGRect frame);
CGRect layoutSlice(CGRect area, bool vertical, double start, double length);
// Prepare visible leaves and their minimum sizes before measuring the root.
CGSize measureMinimum(Node *root);
// A null visitor computes spans for a resize without committing intermediate frames.
void layoutTiles(Node *root, CGRect area, const Config *config, bool constrained, TileVisitor visit);
// Scratch leaves in master-first order. Never link the workspace's owned nodes.
void layoutMasterTiles(Node *tiles, int count, int orientation, double ratio, CGRect area, const Config *config,
                       TileVisitor visit);
