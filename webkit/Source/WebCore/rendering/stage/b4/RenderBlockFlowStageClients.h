// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B4. Typed operation families for RenderBlockFlow and the legacy layout state stack.
//
// RenderBlockFlow (rendertree) keeps the renderer, its float list, rare data, style notifications and the
// lower facts (column state, margin values, widow/orphan state). What it executed inline is split by stage:
//
//  - RenderBlockFlowLayoutClient (boxlayout): block-flow layout (children, margin collapsing, floats,
//    clearance, pagination), preferred widths, baselines, overflow propagation from children, the excluded
//    children, column count and width, the legacy/modern inline layout selection and execution, the
//    position-for-point queries that walk laid-out lines.
//  - RenderBlockFlowPaintClient (paint): column rules, float painting, float clip-outs and the painting of the
//    inline content.
//  - RenderLayoutStateClient (boxlayout): the computation of one RenderLayoutState (paint and layout offsets,
//    clip, pagination, line grids). RenderLayoutState keeps its values and accessors low and is opaque
//    about how they are computed.
//
// The lower forwarding entries keep the original signatures; the implementations call the private
// ...Implementation members (the original bodies, unchanged) from the stage translation units. A renderer
// without the service of a family cannot execute its operations and says so with a capability assertion
// instead of a silent no-op.

#include "RenderBlockFlow.h"
#include "RenderLayoutState.h"
#include "RenderStageServices.h"
#include <wtf/OptionSet.h>
#include <wtf/Vector.h>

namespace WebCore {

struct PaintInfo;
class RenderFragmentContainer;

class RenderBlockFlowLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layoutBlock(RenderBlockFlow&, RelayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual void simplifiedNormalFlowLayout(RenderBlockFlow&) = 0;
    virtual void computeInFlowOverflow(RenderBlockFlow&, LayoutRect contentArea, OptionSet<RenderBox::ComputeOverflowOptions>) = 0;
    virtual void addOverflowFromInFlowChildren(RenderBlockFlow&, OptionSet<RenderBox::ComputeOverflowOptions>) = 0;
    virtual bool childrenPreventSelfCollapsing(const RenderBlockFlow&) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlockFlow&) = 0;
    virtual bool isChildEligibleForMarginTrim(const RenderBlockFlow&, Style::MarginTrimSide, const RenderBox& child) = 0;
    virtual std::optional<LayoutUnit> firstLineBaseline(const RenderBlockFlow&) = 0;
    virtual std::optional<LayoutUnit> lastLineBaseline(const RenderBlockFlow&) = 0;
    virtual void layoutExcludedChildren(RenderBlockFlow&, RelayoutChildren) = 0;
    virtual void computeColumnCountAndWidth(RenderBlockFlow&) = 0;
    virtual PositionWithAffinity positionForPointWithInlineChildren(RenderBlockFlow&, const LayoutPoint& pointInLogicalContents, HitTestSource) = 0;
    virtual Position positionForPoint(RenderBlockFlow&, const LayoutPoint&, HitTestSource) = 0;
    virtual PositionWithAffinity positionForPoint(RenderBlockFlow&, const LayoutPoint&, HitTestSource, const RenderFragmentContainer*) = 0;
};

class RenderBlockFlowPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintColumnRules(RenderBlockFlow&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintFloats(RenderBlockFlow&, PaintInfo&, const LayoutPoint&, bool preservePhase) = 0;
    virtual void paintInlineChildren(RenderBlockFlow&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void clipOutFloatingBoxes(RenderBlockFlow&, RenderBlock& rootBlock, const PaintInfo*, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock) = 0;
};

// The computation of one RenderLayoutState: the values it publishes stay in the lower class.
class RenderLayoutStateClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // State of a subtree layout root: offsets from the container chain and the paginated flag.
    virtual void initializeForSubtreeRoot(RenderLayoutState&, RenderElement& root) = 0;
    // State pushed for a box: offsets, clip, pagination and line grids from the ancestor states.
    virtual void initializeForBox(RenderLayoutState&, const Vector<std::unique_ptr<RenderLayoutState>>& stack, RenderBox&, const LayoutSize& offset, LayoutUnit pageLogicalHeight, bool pageLogicalHeightChanged) = 0;
};

// Observability for plumbing checks: how many operations each family executed.
struct RenderBlockFlowLayoutCounters {
    unsigned layout { 0 };
    unsigned queries { 0 };
    unsigned overflow { 0 };
    unsigned excluded { 0 };
    unsigned positions { 0 };
    unsigned detached { 0 };
};
struct RenderBlockFlowPaintCounters {
    unsigned columnRules { 0 };
    unsigned floats { 0 };
    unsigned inlineChildren { 0 };
    unsigned clipOuts { 0 };
};
struct RenderLayoutStateCounters {
    unsigned subtreeRoots { 0 };
    unsigned boxes { 0 };
};
RenderBlockFlowLayoutCounters renderBlockFlowLayoutCounters();
RenderBlockFlowPaintCounters renderBlockFlowPaintCounters();
RenderLayoutStateCounters renderLayoutStateCounters();

void installRenderBlockFlowLayoutFamily(RenderStageServices&);
void installRenderBlockFlowPaintFamily(RenderStageServices&);
void installRenderLayoutStateFamily(RenderStageServices&);

// Family identity is lower contract data. Emit one copy in rendertree, never in an upper adapter.
extern template const uint8_t renderStageFamilyKey<RenderBlockFlowLayoutClient>;
extern template const uint8_t renderStageFamilyKey<RenderBlockFlowPaintClient>;
extern template const uint8_t renderStageFamilyKey<RenderLayoutStateClient>;

} // namespace WebCore
