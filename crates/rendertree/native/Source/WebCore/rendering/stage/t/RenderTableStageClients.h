// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 T. Typed operation families for the table renderers (RenderTable, RenderTableSection, RenderTableRow,
// RenderTableCell).
//
// The table renderers (rendertree) keep the tree, the column and section structure, the cell grid, the
// collapsed border values and widths, padding, baselines, repaint rects and hit testing. What they used to
// execute inline is split by stage:
//
//  - RenderTableLayoutClient (boxlayout): the layout of the table, its sections, rows and cells, the table's
//    and the cell's logical width, the cell's logical height, overflow, intrinsic widths, the pagination
//    relayout mark, and the creation of the table's sizing strategy (fixed or auto table layout).
//  - RenderTablePaintClient (paint): the paint entry points of the four renderers, box decorations and masks,
//    and the table's border box for painting.
//
// One family serves the four renderers: an operation is overloaded on the renderer it runs on. The forwarding
// members in the four rendering/RenderTable*.cpp files keep the original signatures (vtable slots and every
// caller outside the halves); the integrated families call the private ...Implementation members, the
// original bodies, in layout/algorithms/g5/t/ and paint/g5/t/. An operation without its service stops with a
// capability assertion instead of a silent default. The one exception is the sizing strategy: a table in a
// context that has no layout service has none, and is still a complete tree node (RenderTable.cpp).

#include "RenderStageServices.h"
#include "RenderTable.h"
#include "StageOwnedPtr.h"
#include <memory>
#include <wtf/OptionSet.h>

namespace WebCore {

class RenderTableCell;
class RenderTableRow;
class RenderTableSection;
class TableLayout;
struct PaintInfo;

class RenderTableLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderTable. createSizingStrategy makes the fixed or auto table layout the table's style asks for; the
    // table owns the result and destroys it through TableLayout's virtual destructor.
    virtual StageOwnedPtr<TableLayout> createSizingStrategy(RenderTable& renderer) = 0;
    virtual void updateLogicalWidth(RenderTable& renderer) = 0;
    virtual void simplifiedNormalFlowLayout(RenderTable& renderer) = 0;
    virtual void layout(RenderTable& renderer) = 0;
    virtual void addOverflowFromInFlowChildren(RenderTable& renderer, OptionSet<RenderBlock::ComputeOverflowOptions> options) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderTable& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicKeywordLogicalWidths(const RenderTable& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderTable& renderer) = 0;
    virtual void markForPaginationRelayoutIfNeeded(RenderTable& renderer) = 0;

    // RenderTableSection.
    virtual void layout(RenderTableSection& renderer) = 0;

    // RenderTableRow.
    virtual void layout(RenderTableRow& renderer) = 0;

    // RenderTableCell.
    virtual void computeIntrinsicLogicalWidthContributions(RenderTableCell& renderer) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderTableCell& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual void updateLogicalWidth(RenderTableCell& renderer) = 0;
    virtual void layout(RenderTableCell& renderer) = 0;
};

class RenderTablePaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderTable.
    virtual void paint(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintObject(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void adjustBorderBoxRectForPainting(RenderTable& renderer, LayoutRect& rect) = 0;
    virtual void paintBoxDecorations(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintMask(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderTableSection.
    virtual void paint(RenderTableSection& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintObject(RenderTableSection& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderTableRow.
    virtual void paint(RenderTableRow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderTableCell.
    virtual void paint(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintBoxDecorations(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintMask(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderTableLayoutFamily(RenderStageServices&);
void installRenderTablePaintFamily(RenderStageServices&);

} // namespace WebCore
