// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B4. Typed operation families for RenderBlockFlow.
//
// RenderBlockFlow (rendertree) keeps the box tree, the float list and its stored state (margins, widow and
// column state, the line layout it owns), hit testing, positions, baselines and selection geometry. What it
// used to execute inline is split by stage:
//
//  - RenderBlockFlowLayoutClient (boxlayout): block-flow layout, the selection and execution of inline layout,
//    float placement and the float offsets for lines, overflow from children, intrinsic widths, column count
//    and width, the excluded children and the pagination queries other layout code asks for.
//  - RenderBlockFlowPaintClient (paint): column rules, floats, the float clip-outs of the selection gaps, the
//    inline content and the block-level boxes inside it.
//
// The forwarding members in RenderBlockFlow.cpp keep the original signatures (vtable slots and every caller
// outside the halves); the integrated families call the private ...Implementation members, the original
// bodies, from the layout and paint translation units. An operation without its service stops with a
// capability assertion instead of a silent default.

#include "RenderBlockFlow.h"
#include "RenderStageServices.h"
#include <wtf/OptionSet.h>

namespace WebCore {

class Color;
struct PaintInfo;

class RenderBlockFlowLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layoutBlock(RenderBlockFlow& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual void simplifiedNormalFlowLayout(RenderBlockFlow& renderer) = 0;
    virtual void computeInFlowOverflow(RenderBlockFlow& renderer, LayoutRect contentArea, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
    virtual void addOverflowFromInFlowChildren(RenderBlockFlow& renderer, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
    virtual bool childrenPreventSelfCollapsing(const RenderBlockFlow& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlockFlow& renderer) = 0;
    virtual bool isChildEligibleForMarginTrim(const RenderBlockFlow& renderer, Style::MarginTrimSide marginTrimSide, const RenderBox& child) = 0;
    virtual void computeColumnCountAndWidth(RenderBlockFlow& renderer) = 0;
    virtual void layoutExcludedChildren(RenderBlockFlow& renderer, RelayoutChildren relayoutChildren) = 0;
    virtual void repaintOverhangingFloats(RenderBlockFlow& renderer, bool paintAllDescendants) = 0;
    virtual LayoutUnit logicalLeftFloatOffsetForLine(const RenderBlockFlow& renderer, LayoutUnit logicalTop, LayoutUnit fixedOffset, LayoutUnit logicalHeight) = 0;
    virtual LayoutUnit logicalRightFloatOffsetForLine(const RenderBlockFlow& renderer, LayoutUnit logicalTop, LayoutUnit fixedOffset, LayoutUnit logicalHeight) = 0;
    virtual void rebuildFloatingObjectSetFromIntrudingFloats(RenderBlockFlow& renderer) = 0;
    virtual RenderBlockFlow::BlockPositionAndMargin layoutBlockChildFromInlineLayout(RenderBlockFlow& renderer, RenderBox& child, LayoutUnit contentHeight, RenderBlockFlow::MarginInfo marginInfo) = 0;
    virtual void layoutInlineChildren(RenderBlockFlow& renderer, RelayoutChildren relayoutChildren, LayoutUnit previousHeight, LayoutUnit& repaintLogicalTop, LayoutUnit& repaintLogicalBottom) = 0;
    virtual void setStaticInlinePositionForChild(RenderBlockFlow& renderer, RenderBox& child, LayoutUnit inlinePosition) = 0;
    virtual RenderBlockFlow::LinePaginationAdjustment computeLineAdjustmentForPagination(RenderBlockFlow& renderer, const InlineIterator::LineBoxIterator& lineBox, LayoutUnit delta, LayoutUnit floatMinimumBottom) = 0;
    virtual void updateMinimumPageHeight(RenderBlockFlow& renderer, LayoutUnit offset, LayoutUnit minHeight) = 0;
    virtual LayoutUnit pageLogicalTopForOffset(const RenderBlockFlow& renderer, LayoutUnit offset) = 0;
    virtual void adjustSizeContainmentChildForPagination(RenderBlockFlow& renderer, RenderBox& child, LayoutUnit offset) = 0;
};

class RenderBlockFlowPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintColumnRules(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& point) = 0;
    virtual void paintFloats(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, bool preservePhase) = 0;
    virtual void clipOutFloatingBoxes(RenderBlockFlow& renderer, RenderBlock& rootBlock, const PaintInfo* paintInfo, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock) = 0;
    virtual void paintInlineChildren(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintBlockLevelContentInInline(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    // The paint steps of RenderBlockFlow::inlineSelectionGaps when it is given a PaintInfo: fill the gap between two
    // selected boxes of a line with color, and tell whether a line's selection rect (physical coordinates) crosses
    // the rect being painted in the block direction of block.
    virtual void fillInlineSelectionGap(const PaintInfo&, const LayoutRect& gapRect, const Color&) = 0;
    virtual bool lineSelectionGapIntersectsPaintRect(const RenderBlockFlow& block, const PaintInfo&, const LayoutRect& physicalRect) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderBlockFlowLayoutFamily(RenderStageServices&);
void installRenderBlockFlowPaintFamily(RenderStageServices&);

} // namespace WebCore
