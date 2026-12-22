/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2014-2018 Google Inc. All rights reserved.
 * Copyright (C) 2006 Alexey Proskuryakov (ap@nypop.com)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

// RenderTableSection's paint half (G5 T): painting the cells of the dirty rows and columns in order, the
// stack of backgrounds behind a cell, and the row group borders of rows that have no cell at their end.
// These are RenderTableSection member definitions moved here unchanged from
// rendering/RenderTableSection.cpp. paintImplementation and paintObjectImplementation are reached through
// IntegratedRenderTablePaint (paint/g5/t/RenderTablePaint.cpp); the other members keep their names.

#include "config.h"
#include "RenderTableSection.h"

#include "BorderPainter.h"
#include "Document.h"
#include "HTMLFieldSetElement.h"
#include "HTMLFormControlElement.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "PaintInfo.h"
#include "PaintInfoInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderTableCellInlines.h"
#include "RenderTableCol.h"
#include "RenderTableRow.h"
#include "RenderTableSectionInlines.h"
#include "RenderTextControl.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <limits>
#include <ranges>
#include <wtf/HashSet.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

#if ASSERT_ENABLED
// An identical copy of the constant in layout/algorithms/g5/t/RenderTableSectionLayout.cpp, where the set of
// overflowing cells is built; paintObject only asserts that the set stayed within this ratio.
static const float gMaxAllowedOverflowingCellRatioForFastPaintPath = 0.1f;
#endif

void RenderTableSection::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(!needsLayout());
    // avoid crashing on bugs that cause us to paint with dirty layout
    if (needsLayout())
        return;
    
    unsigned totalRows = m_grid.size();
    unsigned totalCols = table()->columns().size();

    if (!totalRows || !totalCols)
        return;

    LayoutPoint adjustedPaintOffset = paintOffset + location();

    PaintPhase phase = paintInfo.phase;
    bool pushedClip = pushContentsClip(paintInfo, adjustedPaintOffset);
    paintObject(paintInfo, adjustedPaintOffset);
    if (pushedClip)
        popContentsClip(paintInfo, phase, adjustedPaintOffset);

    if ((phase == PaintPhase::Outline || phase == PaintPhase::SelfOutline) && style().usedVisibility() == Visibility::Visible)
        paintOutline(paintInfo, LayoutRect(adjustedPaintOffset, borderBoxSize()));
}

static inline bool NODELETE compareCellPositions(const SingleThreadWeakPtr<RenderTableCell>& elem1, const SingleThreadWeakPtr<RenderTableCell>& elem2)
{
    return elem1->rowIndex() < elem2->rowIndex();
}

// This comparison is used only when we have overflowing cells as we have an unsorted array to sort. We thus need
// to sort both on rows and columns to properly repaint.
static inline bool NODELETE compareCellPositionsWithOverflowingCells(const SingleThreadWeakPtr<RenderTableCell>& elem1, const SingleThreadWeakPtr<RenderTableCell>& elem2)
{
    if (elem1->rowIndex() != elem2->rowIndex())
        return elem1->rowIndex() < elem2->rowIndex();

    return elem1->col() < elem2->col();
}

void RenderTableSection::paintCell(RenderTableCell* cell, PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    auto& row = downcast<RenderTableRow>(*cell->parent());
    auto rowBackgroundPaintOffset = flipForWritingModeForChild(row, paintOffset);
    auto rowPaintOffset = rowBackgroundPaintOffset + row.location();
    auto cellPoint = row.flipForWritingModeForChild(*cell, rowPaintOffset);
    PaintPhase paintPhase = paintInfo.phase;

    if (paintPhase == PaintPhase::BlockBackground || paintPhase == PaintPhase::ChildBlockBackground) {
        // We need to handle painting a stack of backgrounds.  This stack (from bottom to top) consists of
        // the column group, column, row group, row, and then the cell.

        // Column groups and columns first.
        // FIXME: Columns and column groups do not currently support opacity, and they are being painted "too late" in
        // the stack, since we have already opened a transparency layer (potentially) for the table row group.
        // Note that we deliberately ignore whether or not the cell has a layer, since these backgrounds paint "behind" the
        // cell.
        if (RenderTableCol* column = table()->colElement(cell->col())) {
            if (RenderTableCol* columnGroup = column->enclosingColumnGroup())
                cell->paintBackgroundsBehindCell(paintInfo, cellPoint, columnGroup, cellPoint);
            cell->paintBackgroundsBehindCell(paintInfo, cellPoint, column, cellPoint);
        }

        // Paint the row group next.
        cell->paintBackgroundsBehindCell(paintInfo, cellPoint, this, paintOffset);

        // Paint the row next, but only if it doesn't have a layer.  If a row has a layer, it will be responsible for
        // painting the row background for the cell.
        if (!row.hasSelfPaintingLayer())
            cell->paintBackgroundsBehindCell(paintInfo, cellPoint, &row, rowBackgroundPaintOffset);
    }
    if ((!cell->hasSelfPaintingLayer() && !row.hasSelfPaintingLayer()))
        cell->paint(paintInfo, cellPoint);
}

Color RenderTableSection::rowGroupBorderColor(CSSPropertyID borderColor) const
{
    switch (borderColor) {
    case CSSPropertyBorderTopColor:
        return style().visitedDependentBorderTopColorApplyingColorFilter();
    case CSSPropertyBorderRightColor:
        return style().visitedDependentBorderRightColorApplyingColorFilter();
    case CSSPropertyBorderBottomColor:
        return style().visitedDependentBorderBottomColorApplyingColorFilter();
    case CSSPropertyBorderLeftColor:
        return style().visitedDependentBorderLeftColorApplyingColorFilter();
    default:
        ASSERT_NOT_REACHED();
        return Color::black;
    }
}

void RenderTableSection::paintRowGroupBorder(const PaintInfo& paintInfo, bool antialias, LayoutRect rect, BoxSide side, CSSPropertyID borderColor, BorderStyle borderStyle, BorderStyle tableBorderStyle)
{
    if (tableBorderStyle == BorderStyle::Hidden)
        return;
    rect.intersect(paintInfo.rect);
    if (rect.isEmpty())
        return;
    BorderPainter::drawLineForBoxSide(paintInfo.context(), protect(document()), rect, side, rowGroupBorderColor(borderColor), borderStyle, 0, 0, antialias);
}

LayoutUnit RenderTableSection::offsetLeftForRowGroupBorder(RenderTableCell* cell, const LayoutRect& rowGroupRect, unsigned row)
{

    if (table()->writingMode().isHorizontal()) {
        if (table()->writingMode().isInlineLeftToRight())
            return cell ? cell->x() + cell->borderBoxWidth() : 0_lu;
        return -outerBorderLeft(table()->writingMode());
    }
    bool isLastRow = row + 1 == m_grid.size();
    return rowGroupRect.width() - m_rowPos[row + 1] + (isLastRow ? -outerBorderLeft(table()->writingMode()) : 0_lu);
}

LayoutUnit RenderTableSection::offsetTopForRowGroupBorder(RenderTableCell* cell, BoxSide borderSide, unsigned row)
{
    bool isLastRow = row + 1 == m_grid.size();

    if (table()->writingMode().isHorizontal())
        return m_rowPos[row] + (!row && borderSide == BoxSide::Right ? -outerBorderTop(table()->writingMode()) : isLastRow && borderSide == BoxSide::Left ? outerBorderTop(table()->writingMode()) : 0_lu);
    if (table()->writingMode().isInlineTopToBottom())
        return (cell ? cell->y() + cell->borderBoxHeight() : 0_lu) + (borderSide == BoxSide::Left ? outerBorderTop(table()->writingMode()) : 0_lu);
    return borderSide == BoxSide::Right ? -outerBorderTop(table()->writingMode()) : 0_lu;
}

LayoutUnit RenderTableSection::verticalRowGroupBorderHeight(RenderTableCell* cell, const LayoutRect& rowGroupRect, unsigned row)
{
    bool isLastRow = row + 1 == m_grid.size();

    if (table()->writingMode().isHorizontal())
        return m_rowPos[row + 1] - m_rowPos[row] + (!row ? outerBorderTop(table()->writingMode()) : isLastRow ? outerBorderBottom(table()->writingMode()) : 0_lu);
    if (table()->writingMode().isInlineTopToBottom())
        return rowGroupRect.height() - (cell ? cell->y() + cell->borderBoxHeight() : 0_lu) + outerBorderBottom(table()->writingMode());
    return cell ? rowGroupRect.height() - (cell->y() - cell->borderBoxHeight()) : 0_lu;
}

LayoutUnit RenderTableSection::horizontalRowGroupBorderWidth(RenderTableCell* cell, const LayoutRect& rowGroupRect, unsigned row, unsigned column)
{
    if (table()->writingMode().isHorizontal()) {
        if (table()->writingMode().isInlineLeftToRight())
            return rowGroupRect.width() - (cell ? cell->x() + cell->borderBoxWidth() : 0_lu) + (!column ? outerBorderLeft(table()->writingMode()) : column == table()->numEffCols() ? outerBorderRight(table()->writingMode()) : 0_lu);
        return cell ? rowGroupRect.width() - (cell->x() - cell->borderBoxWidth()) : 0_lu;
    }
    bool isLastRow = row + 1 == m_grid.size();
    return m_rowPos[row + 1] - m_rowPos[row] + (isLastRow ? outerBorderLeft(table()->writingMode()) : !row ? outerBorderRight(table()->writingMode()) : 0_lu);
}

void RenderTableSection::paintRowGroupBorderIfRequired(const PaintInfo& paintInfo, const LayoutPoint& paintOffset, unsigned row, unsigned column, BoxSide borderSide, RenderTableCell* cell)
{
    if (table()->currentBorderValue()->precedence() > BorderPrecedence::RowGroup)
        return;
    if (paintInfo.context().paintingDisabled())
        return;

    const Style::ComputedStyle& style = this->style();
    bool antialias = BorderPainter::shouldAntialiasLines(paintInfo.context());
    LayoutRect rowGroupRect = LayoutRect(paintOffset, borderBoxSize());
    rowGroupRect.moveBy(-LayoutPoint(outerBorderLeft(table()->writingMode()), (borderSide == BoxSide::Right) ? 0_lu : outerBorderTop(table()->writingMode())));

    switch (borderSide) {
    case BoxSide::Top:
        paintRowGroupBorder(
            paintInfo,
            antialias,
            LayoutRect {
                paintOffset.x() + offsetLeftForRowGroupBorder(cell, rowGroupRect, row),
                rowGroupRect.y(),
                horizontalRowGroupBorderWidth(cell, rowGroupRect, row, column),
                Style::evaluate<LayoutUnit>(style.borderTop().width, style.usedZoomForLength(), style.deviceScaleFactor()),
            },
            BoxSide::Top,
            CSSPropertyBorderTopColor,
            style.borderTopStyle(),
            table()->style().borderTopStyle()
        );
        break;
    case BoxSide::Bottom:
        paintRowGroupBorder(
            paintInfo,
            antialias,
            LayoutRect {
                paintOffset.x() + offsetLeftForRowGroupBorder(cell, rowGroupRect, row),
                rowGroupRect.y() + rowGroupRect.height(),
                horizontalRowGroupBorderWidth(cell, rowGroupRect, row, column),
                Style::evaluate<LayoutUnit>(style.borderBottom().width, style.usedZoomForLength(), style.deviceScaleFactor()),
            },
            BoxSide::Bottom,
            CSSPropertyBorderBottomColor,
            style.borderBottomStyle(),
            table()->style().borderBottomStyle()
        );
        break;
    case BoxSide::Left:
        paintRowGroupBorder(
            paintInfo,
            antialias,
            LayoutRect {
                rowGroupRect.x(),
                rowGroupRect.y() + offsetTopForRowGroupBorder(cell, borderSide, row),
                Style::evaluate<LayoutUnit>(style.borderLeft().width, style.usedZoomForLength(), style.deviceScaleFactor()),
                verticalRowGroupBorderHeight(cell, rowGroupRect, row),
            },
            BoxSide::Left,
            CSSPropertyBorderLeftColor,
            style.borderLeftStyle(),
            table()->style().borderLeftStyle()
        );
        break;
    case BoxSide::Right:
        paintRowGroupBorder(
            paintInfo,
            antialias,
            LayoutRect {
                rowGroupRect.x() + rowGroupRect.width(),
                rowGroupRect.y() + offsetTopForRowGroupBorder(cell, borderSide, row),
                Style::evaluate<LayoutUnit>(style.borderRight().width, style.usedZoomForLength(), style.deviceScaleFactor()),
                verticalRowGroupBorderHeight(cell, rowGroupRect, row),
            },
            BoxSide::Right,
            CSSPropertyBorderRightColor,
            style.borderRightStyle(),
            table()->style().borderRightStyle()
        );
        break;
    default:
        break;
    }

}

static BoxSide NODELETE physicalBorderForDirection(const WritingMode writingMode, CollapsedBorderSide side)
{
    // FIXME: Replace this with types/methods from BoxSides.h
    switch (side) {
    case CollapsedBorderSide::Start:
        if (writingMode.isHorizontal())
            return writingMode.isInlineLeftToRight() ? BoxSide::Left : BoxSide::Right;
        return writingMode.isInlineTopToBottom() ? BoxSide::Top : BoxSide::Bottom;
    case CollapsedBorderSide::End:
        if (writingMode.isHorizontal())
            return writingMode.isInlineLeftToRight() ? BoxSide::Right : BoxSide::Left;
        return writingMode.isInlineTopToBottom() ? BoxSide::Bottom : BoxSide::Top;
    case CollapsedBorderSide::Before:
        if (writingMode.isHorizontal())
            return writingMode.isBlockTopToBottom() ? BoxSide::Top : BoxSide::Bottom;
        return writingMode.isBlockLeftToRight() ? BoxSide::Left : BoxSide::Right;
    case CollapsedBorderSide::After:
        if (writingMode.isHorizontal())
            return writingMode.isBlockTopToBottom() ? BoxSide::Bottom : BoxSide::Top;
        return writingMode.isBlockLeftToRight() ? BoxSide::Right : BoxSide::Left;
    }
    ASSERT_NOT_REACHED();
    return BoxSide::Left;
}

void RenderTableSection::paintObjectImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (paintInfo.phase == PaintPhase::Accessibility) {
        if (auto* context = paintInfo.accessibilityRegionContext()) {
            context->takeBounds(*this, paintOffset);
            for (auto& rowStruct : m_grid) {
                if (auto* row = rowStruct.rowRenderer; row && !row->hasSelfPaintingLayer())
                    context->takeBounds(*row, paintOffset + row->location());
            }
        }
    }

    auto localRepaintRect = paintInfo.rect;
    localRepaintRect.moveBy(-paintOffset);

    CellSpan dirtiedRows { 0, 0 };
    CellSpan dirtiedColumns { 0, 0 };

    if (localRepaintRect.contains(borderBoxRectInContainer())) {
        dirtiedRows = fullTableRowSpan();
        dirtiedColumns = fullTableColumnSpan();
    } else {
        auto tableAlignedRect = logicalRectForWritingModeAndDirection(localRepaintRect);
        dirtiedRows = this->dirtiedRows(tableAlignedRect);
        dirtiedColumns = this->dirtiedColumns(tableAlignedRect);
    }

    if (dirtiedColumns.start == dirtiedColumns.end)
        return;

    auto paintRowOutline = [&](unsigned rowIndex, PaintPhase phase) {
        if (phase != PaintPhase::Outline && phase != PaintPhase::SelfOutline)
            return;

        auto* row = m_grid[rowIndex].rowRenderer;
        if (row && !row->hasSelfPaintingLayer() && row->hasOutline())
            row->paintOutlineForRowIfNeeded(paintInfo, paintOffset);
    };

    auto paintRowShadow = [&](unsigned rowIndex, PaintPhase phase) {
        if (phase != PaintPhase::BlockBackground && phase != PaintPhase::ChildBlockBackground)
            return;

        auto* row = m_grid[rowIndex].rowRenderer;
        if (row && !row->hasSelfPaintingLayer() && !row->style().boxShadow().isNone())
            row->paintShadowForRowIfNeeded(paintInfo, paintOffset);
    };

    auto paintContiguousCells = [&]() {
        // Draw the dirty cells in the order that they appear.
        for (unsigned r = dirtiedRows.start; r < dirtiedRows.end; r++) {
            paintRowShadow(r , paintInfo.phase);
            paintRowOutline(r, paintInfo.phase);

            for (unsigned c = dirtiedColumns.start; c < dirtiedColumns.end; c++) {
                CellStruct& current = cellAt(r, c);
                RenderTableCell* cell = current.primaryCell();
                if (!cell || (r > dirtiedRows.start && primaryCellAt(r - 1, c) == cell) || (c > dirtiedColumns.start && primaryCellAt(r, c - 1) == cell))
                    continue;
                paintCell(cell, paintInfo, paintOffset);
            }
        }
    };

    auto paintContiguousCellsWithCollapsedBorders = [&]() {
        // Collapsed borders are painted from the bottom right to the top left so that precedence
        // due to cell position is respected. We need to paint one row beyond the topmost dirtied
        // row to calculate its collapsed border value.
        unsigned startRow = dirtiedRows.start ? dirtiedRows.start - 1 : 0;
        for (unsigned r = dirtiedRows.end; r > startRow; r--) {
            unsigned row = r - 1;
            bool shouldPaintRowGroupBorder = false;
            for (unsigned c = dirtiedColumns.end; c > dirtiedColumns.start; c--) {
                unsigned col = c - 1;
                CellStruct& current = cellAt(row, col);
                RenderTableCell* cell = current.primaryCell();
                if (!cell) {
                    if (!c)
                        paintRowGroupBorderIfRequired(paintInfo, paintOffset, row, col, physicalBorderForDirection(table()->writingMode(), CollapsedBorderSide::Start));
                    else if (c == table()->numEffCols())
                        paintRowGroupBorderIfRequired(paintInfo, paintOffset, row, col, physicalBorderForDirection(table()->writingMode(), CollapsedBorderSide::End));

                    shouldPaintRowGroupBorder = true;
                    continue;
                }

                if ((row > dirtiedRows.start && primaryCellAt(row - 1, col) == cell) || (col > dirtiedColumns.start && primaryCellAt(row, col - 1) == cell))
                    continue;

                // If we had a run of null cells paint their corresponding section of the row group's border if necessary. Note that
                // this will only happen once within a row as the null cells will always be clustered together on one end of the row.
                if (shouldPaintRowGroupBorder) {
                    if (r == m_grid.size())
                        paintRowGroupBorderIfRequired(paintInfo, paintOffset, row, col, physicalBorderForDirection(table()->writingMode(), CollapsedBorderSide::After), cell);
                    else if (!row && !table()->sectionAbove(this))
                        paintRowGroupBorderIfRequired(paintInfo, paintOffset, row, col, physicalBorderForDirection(table()->writingMode(), CollapsedBorderSide::Before), cell);

                    shouldPaintRowGroupBorder = false;
                }

                auto& row = downcast<RenderTableRow>(*cell->parent());
                auto rowPaintOffset = flipForWritingModeForChild(row, paintOffset) + row.location();
                auto cellPoint = row.flipForWritingModeForChild(*cell, rowPaintOffset);
                cell->paintCollapsedBorders(paintInfo, cellPoint);
            }
        }
    };

    auto paintDirtyCells = [&]() {
        // The overflowing cells should be scarce to avoid adding a lot of cells to the HashSet.
#if ASSERT_ENABLED
        unsigned totalRows = m_grid.size();
        unsigned totalCols = table()->columns().size();
        ASSERT(m_overflowingCells.computeSize() < totalRows * totalCols * gMaxAllowedOverflowingCellRatioForFastPaintPath);
#endif

        // To make sure we properly repaint the section, we repaint all the overflowing cells that we collected.
        auto cells = copyToVector(m_overflowingCells);

        HashSet<CheckedPtr<RenderTableCell>> spanningCells;

        for (unsigned r = dirtiedRows.start; r < dirtiedRows.end; r++) {
            paintRowOutline(r, paintInfo.phase);

            for (unsigned c = dirtiedColumns.start; c < dirtiedColumns.end; c++) {
                CellStruct& current = cellAt(r, c);
                if (!current.hasCells())
                    continue;

                for (unsigned i = 0; i < current.cells.size(); ++i) {
                    if (m_overflowingCells.contains(*current.cells[i]))
                        continue;

                    if (current.cells[i]->rowSpan() > 1 || current.cells[i]->colSpan() > 1) {
                        if (!spanningCells.add(current.cells[i]).isNewEntry)
                            continue;
                    }

                    cells.append(current.cells[i]);
                }
            }
        }

        // Sort the dirty cells by paint order.
        if (m_overflowingCells.isEmptyIgnoringNullReferences())
            std::ranges::stable_sort(cells, compareCellPositions);
        else
            std::ranges::sort(cells, compareCellPositionsWithOverflowingCells);

        if (paintInfo.phase == PaintPhase::CollapsedTableBorders) {
            for (unsigned i = cells.size(); i > 0; --i) {
                auto& row = downcast<RenderTableRow>(*cells[i - 1]->parent());
                auto rowPaintOffset = flipForWritingModeForChild(row, paintOffset) + row.location();
                auto cellPoint = row.flipForWritingModeForChild(*cells[i - 1], rowPaintOffset);
                cells[i - 1]->paintCollapsedBorders(paintInfo, cellPoint);
            }
        } else {
            for (unsigned i = 0; i < cells.size(); ++i)
                paintCell(cells[i].get(), paintInfo, paintOffset);
        }
    };

    if (!m_hasMultipleCellLevels && m_overflowingCells.isEmptyIgnoringNullReferences()) {
        if (paintInfo.phase == PaintPhase::CollapsedTableBorders)
            paintContiguousCellsWithCollapsedBorders();
        else
            paintContiguousCells();
    } else
        paintDirtyCells();
}

} // namespace WebCore
