// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 M. Typed operation families for the fragment and multi-column renderers (RenderFragmentedFlow, RenderFragmentContainer, RenderFragmentContainerSet, RenderMultiColumnFlow, RenderMultiColumnSet).
//
// The fragment and multi-column renderers (rendertree) keep the tree, the fragment lists and ranges, the column
// and fragment geometry and the hit testing and coordinate mapping. What they used to execute inline is split by
// stage:
//
//  - RenderFragmentLayoutClient (boxlayout): the flow's layout and logical sizes, the fragment break and shortage
//    operations, the column sets' balancing and flow bookkeeping, overflow propagation into fragments and the
//    intrinsic widths of a fragment container.
//  - RenderFragmentPaintClient (paint): the column rules a column set draws.
//
// One family serves all the renderers: an operation is overloaded on the renderer it runs on. The forwarding members in
// the rendering/ files keep the original signatures (vtable slots and every caller outside the halves); the integrated
// families call the private ...Implementation members, the original bodies, in layout/algorithms/g5/m/ and
// paint/g5/m/. An operation without its service stops with a capability assertion instead of a silent default.

#include "RenderStageServices.h"
#include "RenderFragmentContainer.h"
#include "RenderFragmentedFlow.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSet.h"
#include <wtf/OptionSet.h>

namespace WebCore {

struct PaintInfo;

class RenderFragmentLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderFragmentedFlow.
    virtual void layout(RenderFragmentedFlow& renderer) = 0;
    virtual void updateLogicalWidth(RenderFragmentedFlow& renderer) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderFragmentedFlow& renderer, LayoutUnit, LayoutUnit logicalTop) = 0;
    virtual bool addForcedFragmentBreak(RenderFragmentedFlow& renderer, const RenderBlock* block, LayoutUnit offsetBreakInFragmentedFlow, RenderBox*, bool, LayoutUnit* offsetBreakAdjustment) = 0;
    virtual void addFragmentsVisualEffectOverflow(RenderFragmentedFlow& renderer, const RenderBox& box) = 0;

    // RenderFragmentContainer.
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFragmentContainer& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderFragmentContainer& renderer) = 0;

    // RenderMultiColumnFlow.
    virtual void layout(RenderMultiColumnFlow& renderer) = 0;
    virtual void fragmentedFlowDescendantBoxLaidOut(RenderMultiColumnFlow& renderer, RenderBox* descendant) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMultiColumnFlow& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual void setPageBreak(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit spaceShortage) = 0;
    virtual void updateMinimumPageHeight(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit minHeight) = 0;
    virtual void updateSpaceShortageForSizeContainment(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit shortage) = 0;
    virtual bool addForcedFragmentBreak(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, RenderBox*, bool, LayoutUnit* offsetBreakAdjustment) = 0;

    // RenderMultiColumnSet.
    virtual void updateLogicalWidth(RenderMultiColumnSet& renderer) = 0;
    virtual void layout(RenderMultiColumnSet& renderer) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMultiColumnSet& renderer, LayoutUnit, LayoutUnit logicalTop) = 0;
    virtual void addOverflowFromInFlowChildren(RenderMultiColumnSet& renderer, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
};

class RenderFragmentPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderMultiColumnSet.
    virtual void paintColumnRules(RenderMultiColumnSet& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderFragmentLayoutFamily(RenderStageServices&);
void installRenderFragmentPaintFamily(RenderStageServices&);

} // namespace WebCore
