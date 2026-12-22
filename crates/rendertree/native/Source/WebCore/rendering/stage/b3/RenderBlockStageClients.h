// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B3. Typed operation families for RenderBlock.
//
// RenderBlock (rendertree) keeps the box tree, its stored geometry, hit testing and the selection-gap
// geometry. What it used to execute inline is split by stage:
//
//  - RenderBlockLayoutClient (boxlayout): block and simplified layout, out-of-flow and percentage-height
//    descendant tracking, the scroll-info transactions, intrinsic widths, fragmentation ranges, definite
//    heights and the transform updates after layout.
//  - RenderBlockPaintClient (paint): painting the block and its children, the theme's visual overflow, the
//    border-box adjustments for painting, and the two drawing steps of the selection gaps (clipping out the
//    out-of-flow boxes and filling a gap).
//
// The forwarding members in RenderBlock.cpp keep the original signatures (vtable slots and every caller
// outside the halves); the integrated families call the private ...Implementation members, the original
// bodies, from the layout and paint translation units. An operation without its service stops with a
// capability assertion instead of a silent default; the exceptions are listed in RenderBlock.cpp.

#include "RenderBlock.h"
#include "RenderStageServices.h"
#include <wtf/OptionSet.h>

namespace WebCore {

class RenderElement;
class RenderFragmentContainer;
class ScrollbarUpdateScope;
struct PaintInfo;

class RenderBlockLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layout(RenderBlock& renderer) = 0;
    virtual void layoutBlock(RenderBlock& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual void preparePaginationBeforeBlockLayout(RenderBlock& renderer, RelayoutChildren& relayoutChildren) = 0;
    virtual bool recomputeLogicalWidth(RenderBlock& renderer) = 0;
    virtual void computeInFlowOverflow(RenderBlock& renderer, LayoutRect contentArea, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
    virtual void addOverflowFromOutOfFlowBoxes(RenderBlock& renderer) = 0;
    virtual void setLogicalLeftForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalLeft, RenderBlock::ApplyLayoutDeltaMode applyDelta) = 0;
    virtual void setLogicalTopForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalTop, RenderBlock::ApplyLayoutDeltaMode applyDelta) = 0;
    virtual void updateBlockChildDirtyBitsBeforeLayout(RenderBlock& renderer, RelayoutChildren relayoutChildren, RenderBox& child) = 0;
    virtual void simplifiedNormalFlowLayout(RenderBlock& renderer) = 0;
    virtual bool canPerformSimplifiedLayout(const RenderBlock& renderer) = 0;
    virtual bool simplifiedLayout(RenderBlock& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> intrinsicLogicalMarginStartAndEnd(const RenderBlock& renderer, const RenderBox& child) = 0;
    virtual void layoutOutOfFlowBox(RenderBlock& renderer, RenderBox& outOfFlowBox, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly) = 0;
    virtual void layoutOutOfFlowBoxes(RenderBlock& renderer, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly) = 0;
    virtual void markOutOfFlowBoxesForLayout(RenderBlock& renderer) = 0;
    virtual void markForPaginationRelayoutIfNeeded(RenderBlock& renderer) = 0;
    virtual TrackedRendererListHashSet* outOfFlowBoxes(const RenderBlock& renderer) = 0;
    virtual void addOutOfFlowBox(RenderBlock& renderer, RenderBox& outOfFlowBox) = 0;
    virtual void removeOutOfFlowBox(const RenderBox& rendererToRemove) = 0;
    virtual void removeOutOfFlowBoxes(RenderBlock& renderer, const RenderBlock* newContainingBlockCandidate, RenderBlock::ContainingBlockState containingBlockState) = 0;
    virtual void addPercentHeightDescendant(RenderBlock& renderer, RenderBox& descendant) = 0;
    virtual void removePercentHeightDescendant(RenderBox& descendant) = 0;
    virtual TrackedRendererListHashSet* percentHeightDescendants(const RenderBlock& renderer) = 0;
    virtual void clearPercentHeightDescendantsFrom(RenderBox& parent) = 0;
    virtual bool childrenPreventSelfCollapsing(const RenderBlock& renderer) = 0;
    virtual bool isSelfCollapsingBlock(const RenderBlock& renderer) = 0;
    virtual void beginUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) = 0;
    virtual void endAndCommitUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) = 0;
    virtual std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderBlock& renderer) = 0;
    virtual void relayoutRenderBlockForScrollbarChange(RenderBlock& block) = 0;
    virtual LayoutUnit adjustLogicalLeftOffsetForLine(const RenderBlock& renderer, LayoutUnit offsetFromFloats) = 0;
    virtual LayoutUnit adjustLogicalRightOffsetForLine(const RenderBlock& renderer, LayoutUnit offsetFromFloats) = 0;
    virtual bool willStretchItem(const RenderBlock& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlock& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderBlock& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeBlockIntrinsicLogicalWidths(const RenderBlock& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeChildIntrinsicLogicalWidths(const RenderBlock& renderer, RenderBox& childBox) = 0;
    virtual LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBlock& renderer) = 0;
    virtual RenderFragmentContainer* fragmentAtBlockOffset(const RenderBlock& renderer, LayoutUnit blockOffset) = 0;
    virtual bool childBoxIsUnsplittableForFragmentation(const RenderBlock& renderer, const RenderBox& child) = 0;
    virtual void estimateFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) = 0;
    virtual bool updateFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) = 0;
    virtual bool hasDefiniteLogicalHeight(const RenderBlock& renderer) = 0;
    virtual bool hasDefiniteLogicalHeightForPercentageResolutionFromStyle(const RenderBlock& renderer) = 0;
    virtual std::optional<LayoutUnit> availableLogicalHeightForPercentageComputation(const RenderBlock& renderer) = 0;
    virtual void layoutExcludedChildren(RenderBlock& renderer, RelayoutChildren relayoutChildren) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidthsForFieldsetLegend(const RenderBlock& renderer) = 0;
    virtual LayoutSize intrinsicSize(const RenderBlock& renderer) = 0;
    virtual void updateInFlowDescendantTransformsAfterLayout(RenderBlock& renderer) = 0;
    virtual void updateOutOfFlowDescendantTransformsAfterLayout(RenderBlock& renderer) = 0;
};

class RenderBlockPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paint(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintObject(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintChildren(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForChild, bool usePrintRect) = 0;
    virtual void adjustBorderBoxRectForPainting(RenderBlock& renderer, LayoutRect& paintRect) = 0;
    virtual LayoutRect paintRectToClipOutFromBorder(RenderBlock& renderer, const LayoutRect& paintRect) = 0;
    virtual void addVisualOverflowFromTheme(RenderBlock& renderer) = 0;
    // The drawing steps of RenderBlock::selectionGaps when it is given a PaintInfo: clip each box of outOfFlowBoxes
    // (null for none) out of the context, offset being the physical position of their containing block; and fill
    // gapRect, snapped to the device pixels of block's document, with the selection background of selectionRenderer.
    virtual void clipOutOutOfFlowBoxes(const PaintInfo&, const LayoutPoint& offset, TrackedRendererListHashSet* outOfFlowBoxes) = 0;
    virtual void fillSelectionGap(RenderBlock& block, const PaintInfo&, const LayoutRect& gapRect, RenderElement& selectionRenderer) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderBlockLayoutFamily(RenderStageServices&);
void installRenderBlockPaintFamily(RenderStageServices&);

} // namespace WebCore
