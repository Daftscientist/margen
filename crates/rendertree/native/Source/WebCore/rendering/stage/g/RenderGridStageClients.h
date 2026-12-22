// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 G. Typed operation families for RenderGrid.
//
// RenderGrid (rendertree) keeps the box tree, the placement it stores (which item is in which cell, the
// order of the items, the positions of the grid lines, the resolved track list), the subgrid and masonry
// relations to its parent, style changes and hit testing. What it used to execute inline is split by stage:
//
//  - RenderGridLayoutClient (boxlayout): grid and masonry layout, intrinsic widths, the layout of an
//    out-of-flow item against its grid area, the stretch and margin-trim queries of layout, and the first
//    and last baseline, which come from the placed items.
//  - RenderGridPaintClient (paint): painting the grid items in order.
//
// The forwarding members in RenderGrid.cpp keep the original signatures (they are all vtable slots); the
// integrated families call the private ...Implementation members, the original bodies, from the layout and
// paint translation units. An operation without its service stops with a capability assertion instead of a
// silent default, except the two baselines: a grid that no layout service ever laid out has no placed
// items and so no baseline (see RenderGrid.cpp).

#include "RenderGrid.h"
#include "RenderStageServices.h"

namespace WebCore {

struct PaintInfo;

class RenderGridLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layoutBlock(RenderGrid& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderGrid& renderer) = 0;
    virtual void layoutOutOfFlowBox(RenderGrid& renderer, RenderBox& gridItem, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly) = 0;
    virtual bool willStretchItem(const RenderGrid& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) = 0;
    virtual bool isChildEligibleForMarginTrim(const RenderGrid& renderer, Style::MarginTrimSide marginTrimSide, const RenderBox& gridItem) = 0;
    // The grid area an out-of-flow item is positioned against, along one axis.
    virtual LayoutRange gridAreaRangeForOutOfFlow(const RenderGrid& renderer, const RenderBox& gridItem, Style::GridTrackSizingDirection direction) = 0;
    // Whether the last layout of a grid lanes container left the item a part of the stacking axis to be aligned in.
    virtual bool isPlacedInStackingAxis(const RenderGrid& renderer, const RenderBox& gridItem) = 0;
    virtual std::optional<LayoutUnit> firstLineBaseline(const RenderGrid& renderer) = 0;
    virtual std::optional<LayoutUnit> lastLineBaseline(const RenderGrid& renderer) = 0;
};

class RenderGridPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintChildren(RenderGrid& renderer, PaintInfo& forSelf, const LayoutPoint& paintOffset, PaintInfo& forChild, bool usePrintRect) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderGridLayoutFamily(RenderStageServices&);
void installRenderGridPaintFamily(RenderStageServices&);

} // namespace WebCore
