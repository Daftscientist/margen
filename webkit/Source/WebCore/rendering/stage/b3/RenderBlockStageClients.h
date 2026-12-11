// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "RenderBlock.h"
#include "RenderStageServices.h"
namespace WebCore {
class RenderBlockLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual LayoutUnit adjustLogicalLeftOffsetForLine(const RenderBlock&, LayoutUnit offsetFromFloats) = 0;
    virtual LayoutUnit adjustLogicalRightOffsetForLine(const RenderBlock&, LayoutUnit offsetFromFloats) = 0;
    virtual bool childrenPreventSelfCollapsing(const RenderBlock& renderer) = 0;
    virtual bool isSelfCollapsingBlock(const RenderBlock& renderer) = 0;
    virtual void beginUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) = 0;
    virtual void endAndCommitUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) = 0;
    virtual std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderBlock& renderer) = 0;
    virtual void relayoutRenderBlockForScrollbarChange(RenderBlock& block) = 0;
    virtual void layout(RenderBlock& renderer) = 0;
    virtual void preparePaginationBeforeBlockLayout(RenderBlock& renderer, RelayoutChildren& relayoutChildren) = 0;
    virtual bool recomputeLogicalWidth(RenderBlock& renderer) = 0;
    virtual void layoutBlock(RenderBlock& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual void computeInFlowOverflow(RenderBlock& renderer, LayoutRect contentArea, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
    virtual void addOverflowFromOutOfFlowBoxes(RenderBlock& renderer) = 0;
    virtual void setLogicalLeftForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalLeft, RenderBlock::ApplyLayoutDeltaMode applyDelta) = 0;
    virtual void setLogicalTopForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalTop, RenderBlock::ApplyLayoutDeltaMode applyDelta) = 0;
    virtual void updateBlockChildDirtyBitsBeforeLayout(RenderBlock& renderer, RelayoutChildren relayoutChildren, RenderBox& child) = 0;
    virtual void simplifiedNormalFlowLayout(RenderBlock& renderer) = 0;
    virtual bool canPerformSimplifiedLayout(const RenderBlock& renderer) = 0;
    virtual bool simplifiedLayout(RenderBlock& renderer) = 0;
    virtual void markFixedPositionBoxForLayoutIfNeeded(RenderBlock& renderer, RenderBox& positionedChild) = 0;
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
    virtual bool willStretchItem(const RenderBlock& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlock& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderBlock& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeBlockIntrinsicLogicalWidths(const RenderBlock& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeChildIntrinsicLogicalWidths(const RenderBlock& renderer, RenderBox& childBox) = 0;
    virtual LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBlock& renderer) = 0;
    virtual RenderFragmentContainer* fragmentAtBlockOffset(const RenderBlock& renderer, LayoutUnit blockOffset) = 0;
    virtual bool childBoxIsUnsplittableForFragmentation(const RenderBlock& renderer, const RenderBox& child) = 0;
    virtual void computeFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) = 0;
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
void installRenderBlockLayoutFamily(RenderStageServices&);
class RenderBlockPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void addVisualOverflowFromTheme(RenderBlock& renderer) = 0;
    virtual void paint(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintChildren(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForChild, bool usePrintRect) = 0;
    virtual void paintObject(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void adjustBorderBoxRectForPainting(RenderBlock& renderer, LayoutRect& paintRect) = 0;
    virtual LayoutRect paintRectToClipOutFromBorder(RenderBlock& renderer, const LayoutRect& paintRect) = 0;
    virtual void paintExcludedChildrenInBorder(RenderBlock& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void clipSelectionGaps(RenderBlock& renderer, RenderBlock& rootBlock, const PaintInfo& info, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock) = 0;
    virtual void fillSelectionGap(RenderBlock& renderer, const PaintInfo& paintInfo, const LayoutRect& gapRect, RenderElement& selectionRenderer) = 0;
};
void installRenderBlockPaintFamily(RenderStageServices&);
} // namespace WebCore
