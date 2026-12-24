// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 F. Typed operation families for RenderFlexibleBox.
//
// RenderFlexibleBox (rendertree) keeps the box tree, the list of flex items in order-modified document
// order, the sizes it caches per flex item, the stored overflow allowance and layout-phase flags, style
// change and hit testing. What it used to execute inline is split by stage:
//
//  - RenderFlexibleBoxLayoutClient (boxlayout): flex layout (through the flex formatting context), the
//    first and last line baselines, intrinsic widths, the stretch and margin-trim questions the block
//    layout asks, percentage resolution against a flex item, the static position of an out-of-flow flex
//    item and the flex-container queries other layout code asks (flow direction, wrapping, the
//    flex basis and alignment of an item).
//  - RenderFlexibleBoxPaintClient (paint): painting the flex items in order.
//
// The forwarding members in RenderFlexibleBox.cpp keep the original signatures (vtable slots and every
// caller outside the halves); the integrated families call the private ...Implementation members, the
// original bodies, from the layout and paint translation units. An operation without its service stops
// with a capability assertion instead of a silent default. The two baseline queries are the exception:
// where no layout service was ever installed no flex line was ever formed, so they answer "no baseline",
// which is what the original bodies answer before the first layout.

#include "RenderFlexibleBox.h"
#include "RenderStageServices.h"

namespace WebCore {

struct PaintInfo;

class RenderFlexibleBoxLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layoutBlock(RenderFlexibleBox& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) = 0;
    virtual std::optional<LayoutUnit> firstLineBaseline(const RenderFlexibleBox& renderer) = 0;
    virtual std::optional<LayoutUnit> lastLineBaseline(const RenderFlexibleBox& renderer) = 0;
    virtual bool willStretchItem(const RenderFlexibleBox& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFlexibleBox& renderer) = 0;
    virtual bool isChildEligibleForMarginTrim(const RenderFlexibleBox& renderer, Style::MarginTrimSide marginTrimSide, const RenderBox& flexItem) = 0;
    virtual std::optional<LayoutUnit> usedFlexItemOverridingLogicalHeightForPercentageResolution(RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual bool canUseFlexItemForPercentageResolution(RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual LayoutUnit staticPositionOffsetForPositionedChild(const RenderFlexibleBox& renderer, const RenderBox& child, LogicalBoxAxis axis, LayoutUnit freeSpace) = 0;
    virtual bool hasSafeStaticPosition(const RenderFlexibleBox& renderer, const RenderBox& child, LogicalBoxAxis axis) = 0;
    virtual bool useContentBasedMinimumBlockSize(const RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual bool hasStretchedFlexItemWithAspectRatio(const RenderFlexibleBox& renderer) = 0;
    virtual bool isHorizontalFlow(const RenderFlexibleBox& renderer) = 0;
    virtual bool isMultiline(const RenderFlexibleBox& renderer) = 0;
    virtual bool mainAxisIsFlexItemInlineAxis(const RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual Style::FlexBasis flexBasisForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual ItemPosition alignmentForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
    virtual bool hasDefiniteCrossSizeForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) = 0;
};

class RenderFlexibleBoxPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintChildren(RenderFlexibleBox& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForFlexItem, bool usePrintRect) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderFlexibleBoxLayoutFamily(RenderStageServices&);
void installRenderFlexibleBoxPaintFamily(RenderStageServices&);

} // namespace WebCore
