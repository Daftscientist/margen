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

// RenderTableSection's layout half (G5 T): row heights and positions, the layout of rows and cells, the
// distribution of extra height to rows, the position of a cell and the overflow from cells. These are
// RenderTableSection member definitions moved here unchanged from rendering/RenderTableSection.cpp, which
// keeps the cell grid, the outer collapsed border widths, baselines, the row and column spans of a rect
// and hit testing. RenderTableSection::layoutImplementation is reached through IntegratedRenderTableLayout
// (layout/algorithms/g5/t/RenderTableLayout.cpp); the other members keep their names.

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

// Those 2 variables are used to balance the memory consumption vs the repaint time on big tables.
static const unsigned gMinTableSizeToUseFastPaintPathWithOverflowingCell = 75 * 75;
static const float gMaxAllowedOverflowingCellRatioForFastPaintPath = 0.1f;

static LayoutUnit resolveLogicalHeightForRow(const Style::PreferredSize& rowLogicalHeight, Style::ZoomFactor usedZoom)
{
    if (auto fixedRowLogicalHeight = rowLogicalHeight.tryFixed())
        return Style::evaluate<LayoutUnit>(*fixedRowLogicalHeight, usedZoom);
    if (rowLogicalHeight.isCalculated())
        return Style::evaluate<LayoutUnit>(rowLogicalHeight, 0, usedZoom);
    return 0;
}

LayoutUnit RenderTableSection::calcRowLogicalHeight()
{
    SetLayoutNeededForbiddenScope layoutForbiddenScope(*this);

    ASSERT(!needsLayout());

    RenderTableCell* cell;

    // We ignore the border-spacing on any non-top section as it is already included in the previous section's last row position.
    LayoutUnit spacing;
    if (this == table()->topSection())
        spacing = table()->vBorderSpacing();

    LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());

    m_rowPos.resize(m_grid.size() + 1);
    m_rowPos[0] = spacing;

    unsigned totalRows = m_grid.size();

    for (unsigned r = 0; r < totalRows; r++) {
        m_grid[r].baseline = 0;
        LayoutUnit baselineDescent;

        if (m_grid[r].logicalHeight.isSpecified()) {
        // Our base size is the biggest logical height from our cells' styles (excluding row spanning cells).
            m_rowPos[r + 1] = std::max(m_rowPos[r] + resolveLogicalHeightForRow(m_grid[r].logicalHeight, m_grid[r].rowRenderer->style().usedZoomForLength()), 0_lu);
        } else {
        // Non-specified lengths are ignored because the row already accounts for the cells intrinsic logical height.
            m_rowPos[r + 1] = std::max(m_rowPos[r], 0_lu);
        }
        // A percentage height of a cell can stand for the height of the row here. The row's own height still counts.
        if (CheckedPtr rowRenderer = m_grid[r].rowRenderer; rowRenderer && rowRenderer->style().logicalHeight().isSpecified())
            m_rowPos[r + 1] = std::max(m_rowPos[r + 1], m_rowPos[r] + resolveLogicalHeightForRow(rowRenderer->style().logicalHeight(), rowRenderer->style().usedZoomForLength()));

        Row& row = m_grid[r].row;
        unsigned totalCols = row.size();

        for (unsigned c = 0; c < totalCols; c++) {
            CellStruct& current = cellAt(r, c);
            for (unsigned i = 0; i < current.cells.size(); i++) {
                cell = current.cells[i];
                if (current.inColSpan && cell->rowSpan() == 1)
                    continue;

                // FIXME: We are always adding the height of a rowspan to the last rows which doesn't match
                // other browsers. See webkit.org/b/52185 for example.
                if ((cell->rowIndex() + cell->rowSpan() - 1) != r) {
                    // We will apply the height of the rowspan to the current row if next row is not valid.
                    if ((r + 1) < totalRows) {
                        unsigned col = 0;
                        CellStruct nextRowCell = cellAt(r + 1, col);

                        // We are trying to find that next row is valid or not.
                        while (nextRowCell.cells.size() && nextRowCell.cells[0]->rowSpan() > 1 && nextRowCell.cells[0]->rowIndex() < (r + 1)) {
                            col++;
                            if (col < totalCols)
                                nextRowCell = cellAt(r + 1, col);
                            else
                                break;
                        }

                        // We are adding the height of the rowspan to the current row if next row is not valid.
                        if (col < totalCols && nextRowCell.cells.size())
                            continue;
                    }
                }

                // For row spanning cells, |r| is the last row in the span.
                unsigned cellStartRow = cell->rowIndex();

                if (cell->overridingBorderBoxLogicalHeight() && !cell->isOrthogonal()) {
                    cell->clearIntrinsicPadding();
                    cell->clearOverridingSize();
                    cell->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
                    cell->layoutIfNeeded();
                }

                LayoutUnit cellLogicalHeight = cell->logicalHeightForRowSizing();
                m_rowPos[r + 1] = std::max(m_rowPos[r + 1], m_rowPos[cellStartRow] + cellLogicalHeight);

                // Find out the baseline. The baseline is set on the first row in a rowspan.
                if (cell->isBaselineAligned()) {
                    LayoutUnit baselinePosition = cell->cellBaselinePosition() - cell->intrinsicPaddingBefore();
                    LayoutUnit borderAndComputedPaddingBefore = cell->borderAndPaddingBefore() - cell->intrinsicPaddingBefore();
                    if (baselinePosition > borderAndComputedPaddingBefore) {
                        m_grid[cellStartRow].baseline = std::max(m_grid[cellStartRow].baseline, baselinePosition);
                        // The descent of a cell that spans multiple rows does not affect the height of the first row it spans, so don't let it
                        // become the baseline descent applied to the rest of the row. Also we don't account for the baseline descent of
                        // non-spanning cells when computing a spanning cell's extent.
                        LayoutUnit cellStartRowBaselineDescent;
                        if (cell->rowSpan() == 1) {
                            baselineDescent = std::max(baselineDescent, cellLogicalHeight - baselinePosition);
                            cellStartRowBaselineDescent = baselineDescent;
                        }
                        m_rowPos[cellStartRow + 1] = std::max(m_rowPos[cellStartRow + 1], m_rowPos[cellStartRow] + m_grid[cellStartRow].baseline + cellStartRowBaselineDescent);
                    }
                }
            }
        }

        // Add the border-spacing to our final position.
        // Use table border-spacing even in non-top sections
        spacing = table()->vBorderSpacing();
        m_rowPos[r + 1] += m_grid[r].rowRenderer ? spacing : 0_lu;
        m_rowPos[r + 1] = std::max(m_rowPos[r + 1], m_rowPos[r]);
    }

    for (size_t rowIndex = 0; rowIndex < totalRows; ++rowIndex) {
        if (m_grid[rowIndex].rowRenderer && m_grid[rowIndex].rowRenderer->style().visibility() == Visibility::Collapse) {
            auto delta = m_rowPos[rowIndex + 1] - m_rowPos[rowIndex];
            if (delta > 0_lu) {
                // Reduce height of collapsed row to 0 without affecting other rows
                for (size_t adjustedRowIndex = rowIndex + 1; adjustedRowIndex <= totalRows; ++adjustedRowIndex)
                    m_rowPos[adjustedRowIndex] -= delta;
            }
        }
    }

    ASSERT(!needsLayout());
    return m_rowPos[m_grid.size()];
}

LayoutUnit RenderTableSection::cellLogicalWidthInTableDirectionIncludingColumnSpan(const RenderTableCell& cell, size_t startColumn, size_t numberOfColumns) const
{
    ASSERT(startColumn < numberOfColumns);

    auto endColumn = startColumn;
    auto columnSpan = cell.colSpan();
    auto& columns = table()->columns();
    while (columnSpan && endColumn < numberOfColumns) {
        ASSERT(endColumn < columns.size());
        columnSpan -= columns[endColumn].span;
        endColumn++;
    }
    auto& columnPositions = table()->columnPositions();
    if (startColumn >= columnPositions.size() || endColumn >= columnPositions.size()) {
        ASSERT_NOT_REACHED();
        return { };
    }
    return columnPositions[endColumn] - columnPositions[startColumn] - table()->hBorderSpacing();
}

void RenderTableSection::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());
    ASSERT(!needsCellRecalc());
    ASSERT(!table()->needsSectionRecalc());

    m_forceSlowPaintPathWithOverflowingCell = false;
    // addChild may over-grow m_grid but we don't want to throw away the memory too early as addChild
    // can be called in a loop (e.g during parsing). Doing it now ensures we have a stable-enough structure.
    m_grid.shrinkToFit();

    LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());
    bool paginated = view().frameView().layoutContext().layoutState()->isPaginated();

    for (size_t rowIndex = 0; rowIndex < m_grid.size(); ++rowIndex) {
        auto& columnList = m_grid[rowIndex].row;
        auto numberOfColumns = columnList.size();
        CheckedPtr rowRenderer = m_grid[rowIndex].rowRenderer;
        // First, propagate our table layout's information to the cells. This will mark the row as needing layout
        // if there was a column logical width change.
        for (size_t startColumn = 0; startColumn < numberOfColumns; ++startColumn) {
            auto& currentColumn = columnList[startColumn];
            auto* cell = currentColumn.primaryCell();
            if (!cell || currentColumn.inColSpan)
                continue;

            auto cellHadSelfNeedsLayout = cell->selfNeedsLayout();
            cell->setCellLogicalWidth(cellLogicalWidthInTableDirectionIncludingColumnSpan(*cell, startColumn, numberOfColumns));
            if (!cellHadSelfNeedsLayout && cell->selfNeedsLayout() && rowRenderer)
                rowRenderer->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
        }

        if (rowRenderer) {
            if (!rowRenderer->needsLayout() && paginated && view().frameView().layoutContext().layoutState()->pageLogicalHeightChanged())
                rowRenderer->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

            rowRenderer->layoutIfNeeded();
        }
    }
    clearNeedsLayout();
}

void RenderTableSection::distributeExtraLogicalHeightToPercentRows(LayoutUnit& extraLogicalHeight, int totalPercent)
{
    if (!totalPercent)
        return;

    unsigned totalRows = m_grid.size();
    LayoutUnit totalHeight = m_rowPos[totalRows] + extraLogicalHeight;
    LayoutUnit totalLogicalHeightAdded;
    totalPercent = std::min(totalPercent, 100);
    auto rowHeight = rowLogicalHeight(0);
    for (unsigned r = 0; r < totalRows; ++r) {
        if (auto percentageLogicalHeight = m_grid[r].logicalHeight.tryPercentage(); totalPercent > 0 && percentageLogicalHeight) {
            LayoutUnit toAdd = std::min(extraLogicalHeight, LayoutUnit((totalHeight * percentageLogicalHeight->value / 100) - rowHeight));
            // If toAdd is negative, then we don't want to shrink the row (this bug
            // affected Outlook Web Access).
            toAdd = std::max(0_lu, toAdd);
            totalLogicalHeightAdded += toAdd;
            extraLogicalHeight -= toAdd;
            totalPercent -= percentageLogicalHeight->value;
        }
        ASSERT(totalRows >= 1);
        if (r < totalRows - 1)
            rowHeight = rowLogicalHeight(r + 1);
        m_rowPos[r + 1] += totalLogicalHeightAdded;
    }
}

void RenderTableSection::distributeExtraLogicalHeightToAutoRows(LayoutUnit& extraLogicalHeight, unsigned autoRowsCount)
{
    if (!autoRowsCount)
        return;

    LayoutUnit totalLogicalHeightAdded;
    for (unsigned r = 0; r < m_grid.size(); ++r) {
        if (autoRowsCount > 0 && m_grid[r].logicalHeight.isAuto() && m_grid[r].rowRenderer) {
            // Recomputing |extraLogicalHeightForRow| guarantees that we properly ditribute round |extraLogicalHeight|.
            LayoutUnit extraLogicalHeightForRow = extraLogicalHeight / autoRowsCount;
            totalLogicalHeightAdded += extraLogicalHeightForRow;
            extraLogicalHeight -= extraLogicalHeightForRow;
            --autoRowsCount;
        }
        m_rowPos[r + 1] += totalLogicalHeightAdded;
    }
}

LayoutUnit RenderTableSection::rowLogicalHeight(unsigned row) const
{
    ASSERT(!needsLayout());
    if (row >= m_grid.size()) {
        ASSERT_NOT_REACHED();
        return { };
    }
    return m_rowPos[row + 1] - m_rowPos[row] - table()->vBorderSpacing();
}

void RenderTableSection::distributeRemainingExtraLogicalHeight(LayoutUnit& extraLogicalHeight)
{
    unsigned totalRows = m_grid.size();

    if (extraLogicalHeight <= 0 || !m_rowPos[totalRows])
        return;

    // Pre-compute row heights before distribution since the loop modifies m_rowPos.
    Vector<LayoutUnit, 8> rowHeights(totalRows);
    LayoutUnit totalRowSize;
    for (unsigned r = 0; r < totalRows; ++r) {
        rowHeights[r] = rowLogicalHeight(r);
        totalRowSize += rowHeights[r];
    }

    if (totalRowSize <= 0) {
        // All rows are zero-height — distribute equally.
        LayoutUnit totalLogicalHeightAdded;
        for (unsigned r = 0; r < totalRows; ++r) {
            totalLogicalHeightAdded += extraLogicalHeight / totalRows;
            m_rowPos[r + 1] += totalLogicalHeightAdded;
        }
        extraLogicalHeight -= totalLogicalHeightAdded;
        return;
    }

    LayoutUnit totalLogicalHeightAdded;
    for (unsigned r = 0; r < totalRows; ++r) {
        totalLogicalHeightAdded += extraLogicalHeight * rowHeights[r] / totalRowSize;
        m_rowPos[r + 1] += totalLogicalHeightAdded;
    }

    extraLogicalHeight -= totalLogicalHeightAdded;
}

LayoutUnit RenderTableSection::distributeExtraLogicalHeightToRows(LayoutUnit extraLogicalHeight)
{
    if (!extraLogicalHeight)
        return extraLogicalHeight;

    unsigned totalRows = m_grid.size();
    if (!totalRows)
        return extraLogicalHeight;

    unsigned autoRowsCount = 0;
    int totalPercent = 0;
    for (unsigned r = 0; r < totalRows; r++) {
        if (m_grid[r].logicalHeight.isAuto() && m_grid[r].rowRenderer)
            ++autoRowsCount;
        else if (auto percentageLogicalHeight = m_grid[r].logicalHeight.tryPercentage())
            totalPercent += percentageLogicalHeight->value;
    }

    // If this section has no intrinsic height and there are other sections,
    // distribute based on whether we have percentage/auto rows that can grow.
    if (!m_rowPos[totalRows] && nextSibling()) {
        if (!autoRowsCount && !totalPercent)
            return extraLogicalHeight;
    }

    LayoutUnit remainingExtraLogicalHeight = extraLogicalHeight;
    distributeExtraLogicalHeightToPercentRows(remainingExtraLogicalHeight, totalPercent);
    distributeExtraLogicalHeightToAutoRows(remainingExtraLogicalHeight, autoRowsCount);
    distributeRemainingExtraLogicalHeight(remainingExtraLogicalHeight);
    return extraLogicalHeight - remainingExtraLogicalHeight;
}

static bool NODELETE shouldFlexCellChild(const RenderTableCell& cell, const RenderBox& cellDescendant)
{
    if (!cell.style().logicalHeight().isSpecified())
        return false;
    if (cellDescendant.scrollsOverflowY())
        return true;
    if (cellDescendant.isBlockLevelReplacedOrAtomicInline())
        return true;
    return is<HTMLFormControlElement>(cellDescendant.element()) && !is<HTMLFieldSetElement>(cellDescendant.element());
}

void RenderTableSection::relayoutCellIfFlexed(RenderTableCell& cell, int rowIndex, int rowHeight)
{
    // Force percent height children to lay themselves out again.
    // This will cause these children to grow to fill the cell.
    // FIXME: There is still more work to do here to fully match WinIE (should
    // it become necessary to do so). In quirks mode, WinIE behaves like we
    // do, but it will clip the cells that spill out of the table section. In
    // strict mode, Mozilla and WinIE both regrow the table to accommodate the
    // new height of the cell (thus letting the percentages cause growth one
    // time only). We may also not be handling row-spanning cells correctly.
    //
    // Note also the oddity where replaced elements always flex, and yet blocks/tables do
    // not necessarily flex. WinIE is crazy and inconsistent, and we can't hope to
    // match the behavior perfectly, but we'll continue to refine it as we discover new
    // bugs. :)
    bool cellChildrenFlex = false;
    bool flexAllChildren = cell.style().logicalHeight().isFixed() || (!table()->style().logicalHeight().isAuto() && rowHeight != cell.logicalHeight());
    
    for (auto& renderer : childrenOfType<RenderBox>(cell)) {
        if (renderer.style().logicalHeight().isPercentOrCalculated() && (flexAllChildren || shouldFlexCellChild(cell, renderer))) {
            auto* renderTable = dynamicDowncast<RenderTable>(renderer);
            if (!renderTable || renderTable->hasSections()) {
                cellChildrenFlex = true;
                break;
            }
        }
    }

    if (!cellChildrenFlex) {
        if (TrackedRendererListHashSet* percentHeightDescendants = cell.percentHeightDescendants()) {
            for (auto& descendant : *percentHeightDescendants) {
                if (flexAllChildren || shouldFlexCellChild(cell, descendant)) {
                    cellChildrenFlex = true;
                    break;
                }
            }
        }
    }
    
    if (!cellChildrenFlex)
        return;

    cell.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    // Alignment within a cell is based off the calculated
    // height, which becomes irrelevant once the cell has
    // been resized based off its percentage.
    cell.setOverridingLogicalHeightFromRowHeight(rowHeight);
    cell.layoutIfNeeded();
    
    if (!cell.isBaselineAligned())
        return;
    
    // If the baseline moved, we may have to update the data for our row. Find out the new baseline.
    LayoutUnit baseline = cell.cellBaselinePosition();
    if (baseline > cell.borderAndPaddingBefore())
        m_grid[rowIndex].baseline = std::max(m_grid[rowIndex].baseline, baseline);
}

void RenderTableSection::layoutRows()
{
    SetLayoutNeededForbiddenScope layoutForbiddenScope(*this);

    ASSERT(!needsLayout());

    auto numberOfRows = m_grid.size();

    // Set the width of our section now.  The rows will also be this width.
    setLogicalWidth(table()->contentBoxLogicalWidth());
    m_forceSlowPaintPathWithOverflowingCell = false;

    LayoutUnit vspacing = table()->vBorderSpacing();
    size_t numberOfEffectiveColumns = table()->numEffCols();

    LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || writingMode().isBlockFlipped());

    for (size_t rowIndex = 0; rowIndex < numberOfRows; rowIndex++) {

        auto layoutCells = [&] {
            LayoutUnit rowHeightIncreaseForPagination;

            for (size_t columnIndex = 0; columnIndex < numberOfEffectiveColumns; columnIndex++) {
                CellStruct& cs = cellAt(rowIndex, columnIndex);
                RenderTableCell* cell = cs.primaryCell();

                if (!cell || cs.inColSpan)
                    continue;

                int rowIndex = cell->rowIndex();
                auto rowHeight = m_rowPos[rowIndex + cell->rowSpan()] - m_rowPos[rowIndex] - vspacing;

                relayoutCellIfFlexed(*cell, rowIndex, rowHeight);

                auto logicalHeightForIntrinsicPadding = !cell->isOrthogonal() ? rowHeight : cellLogicalWidthInTableDirectionIncludingColumnSpan(*cell, columnIndex, numberOfEffectiveColumns);
                if (cell->computeIntrinsicPadding(logicalHeightForIntrinsicPadding)) {
                    // FIXME: Changing an intrinsic padding shouldn't trigger a relayout as it only shifts the cell inside the row but doesn't change the logical height.
                    cell->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
                }

                LayoutRect oldCellRect = cell->borderBoxRectInContainer();

                setLogicalPositionForCell(cell, columnIndex);

                auto* layoutState = view().frameView().layoutContext().layoutState();
                if (!cell->needsLayout() && layoutState->pageLogicalHeight() && layoutState->pageLogicalOffset(cell, cell->logicalTop()) != cell->pageLogicalOffset())
                    cell->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

                if (cell->isOrthogonal()) {
                    cell->setNeedsLayout(MarkingBehavior::MarkOnlyThis);
                    cell->setOverridingBorderBoxLogicalWidth(rowHeight);
                }
                cell->layoutIfNeeded();

                // FIXME: Make pagination work with vertical tables.
                if (layoutState->pageLogicalHeight() && cell->logicalHeight() != rowHeight) {
                    // FIXME: Pagination might have made us change size. For now just shrink or grow the cell to fit without doing a relayout.
                    // We'll also do a basic increase of the row height to accommodate the cell if it's bigger, but this isn't quite right
                    // either. It's at least stable though and won't result in an infinite # of relayouts that may never stabilize.
                    if (cell->logicalHeight() > rowHeight)
                        rowHeightIncreaseForPagination = std::max(rowHeightIncreaseForPagination, cell->logicalHeight() - rowHeight);
                    cell->setLogicalHeight(rowHeight);
                }

                LayoutSize childOffset(cell->location() - oldCellRect.location());
                if (childOffset.width() || childOffset.height()) {
                    view().frameView().layoutContext().addLayoutDelta(childOffset);

                    // If the child moved, we have to repaint it as well as any floating/positioned
                    // descendants. An exception is if we need a layout. In this case, we know we're going to
                    // repaint ourselves (and the child) anyway.
                    if (!table()->selfNeedsLayout() && cell->checkForRepaintDuringLayout())
                        cell->repaintDuringLayoutIfMoved(oldCellRect);
                }
            }
            if (rowHeightIncreaseForPagination) {
                for (size_t index = rowIndex + 1; index <= numberOfRows; ++index)
                    m_rowPos[index] += rowHeightIncreaseForPagination;
                for (size_t index = 0; index < numberOfEffectiveColumns; ++index) {
                    Vector<RenderTableCell*, 1>& cells = cellAt(rowIndex, index).cells;
                    for (size_t cellIndex = 0; cellIndex < cells.size(); ++cellIndex)
                        cells[cellIndex]->setLogicalHeight(cells[cellIndex]->logicalHeight() + rowHeightIncreaseForPagination);
                }
            }
        };

        if (CheckedPtr rowRenderer = m_grid[rowIndex].rowRenderer) {
            // FIXME: the x() position of the row should be table()->hBorderSpacing() so that it can
            // report the correct offsetLeft. However, that will require a lot of rebaselining of test results.
            auto oldRowRect = rowRenderer->borderBoxRectInContainer();
            rowRenderer->setLogicalLocation({ 0_lu, m_rowPos[rowIndex] });
            rowRenderer->setLogicalWidth(logicalWidth());

            LayoutUnit rowLogicalHeight;
            auto rowHasVisibilityCollapse = (m_grid[rowIndex].rowRenderer && m_grid[rowIndex].rowRenderer->style().visibility() == Visibility::Collapse) || style().visibility() == Visibility::Collapse;
            if (!rowHasVisibilityCollapse)
                rowLogicalHeight = m_rowPos[rowIndex + 1] - m_rowPos[rowIndex] - vspacing;

            ASSERT(rowLogicalHeight >= 0);
            rowRenderer->setLogicalHeight(rowLogicalHeight);
            rowRenderer->updateLayerTransform();

            if (rowRenderer->borderBoxRectInContainer() != oldRowRect && !table()->selfNeedsLayout() && rowRenderer->checkForRepaintDuringLayout())
                rowRenderer->repaintDuringLayoutIfMoved(oldRowRect);

            // Push the row's offset onto the layout state so that pagination offsets
            // are consistent with what RenderTableRow::layout() pushes.
            LayoutStateMaintainer rowStatePusher(*rowRenderer, rowRenderer->locationOffset());
            layoutCells();

            rowRenderer->clearOverflow();
            rowRenderer->addVisualEffectOverflow();
            rowRenderer->addOverflowFromInFlowChildren();
            rowRenderer->layoutOutOfFlowBoxes(RelayoutChildren::Yes);
            rowRenderer->clearNeedsLayout();
        } else
            layoutCells();
    }

    ASSERT(!needsLayout());

    // Distribute any extra height from an explicit section height to the rows before
    // committing the final logical height.
    auto distributeExplicitSectionHeightToRows = [&] {
        auto fixedHeight = style().logicalHeight().tryFixed();
        if (!fixedHeight)
            return;
        LayoutUnit specifiedHeight = Style::evaluate<LayoutUnit>(*fixedHeight, style().usedZoomForLength());
        if (specifiedHeight <= m_rowPos[numberOfRows])
            return;
        distributeExtraLogicalHeightToRows(specifiedHeight - m_rowPos[numberOfRows]);
    };
    distributeExplicitSectionHeightToRows();

    setLogicalHeight(m_rowPos[numberOfRows]);

    updateLayerTransform();

    // The overflow of the section includes these boxes, so they come first.
    layoutOutOfFlowBoxes(RelayoutChildren::Yes);
    computeOverflowFromCells(numberOfRows, numberOfEffectiveColumns);
}

void RenderTableSection::computeOverflowFromCells()
{
    unsigned totalRows = m_grid.size();
    unsigned nEffCols = table()->numEffCols();
    computeOverflowFromCells(totalRows, nEffCols);
}

void RenderTableSection::computeOverflowFromCells(unsigned totalRows, unsigned nEffCols)
{
    clearOverflow();
    m_overflowingCells.clear();
    unsigned totalCellsCount = nEffCols * totalRows;
    unsigned maxAllowedOverflowingCellsCount = totalCellsCount < gMinTableSizeToUseFastPaintPathWithOverflowingCell ? 0 : gMaxAllowedOverflowingCellRatioForFastPaintPath * totalCellsCount;

#if ASSERT_ENABLED
    bool hasOverflowingCell = false;
#endif
    // Now that our height has been determined, add in overflow from rows (which
    // already include cell overflow from addOverflowFromInFlowChildren in layoutRows).
    for (unsigned r = 0; r < totalRows; r++) {
        if (CheckedPtr row = m_grid[r].rowRenderer)
            addOverflowFromContainedBox(*row);
        for (unsigned c = 0; c < nEffCols; c++) {
            CellStruct& cs = cellAt(r, c);
            RenderTableCell* cell = cs.primaryCell();
            if (!cell || cs.inColSpan)
                continue;
            if (r < totalRows - 1 && cell == primaryCellAt(r + 1, c))
                continue;
#if ASSERT_ENABLED
            hasOverflowingCell |= cell->hasVisualOverflow();
#endif
            if (cell->hasVisualOverflow() && !m_forceSlowPaintPathWithOverflowingCell) {
                m_overflowingCells.add(*cell);
                if (m_overflowingCells.computeSize() > maxAllowedOverflowingCellsCount) {
                    // We need to set m_forcesSlowPaintPath only if there is a least one overflowing cells as the hit testing code rely on this information.
                    m_forceSlowPaintPathWithOverflowingCell = true;
                    // The slow path does not make any use of the overflowing cells info, don't hold on to the memory.
                    m_overflowingCells.clear();
                }
            }
        }
    }
    ASSERT(hasOverflowingCell == this->hasOverflowingCell());
    addOverflowFromOutOfFlowBoxes();
}

void RenderTableSection::setLogicalPositionForCell(RenderTableCell* cell, unsigned effectiveColumn) const
{
    LayoutPoint oldCellLocation = cell->location();

    LayoutPoint cellLocation(0_lu, 0_lu);
    LayoutUnit horizontalBorderSpacing = table()->hBorderSpacing();

    // The table's writing mode determines in which direction the rows flow.
    if (table()->writingMode().isInlineFlipped())
        cellLocation.setX(table()->columnPositions()[table()->numEffCols()] - table()->columnPositions()[table()->colToEffCol(cell->col() + cell->colSpan())] + horizontalBorderSpacing);
    else
        cellLocation.setX(table()->columnPositions()[effectiveColumn] + horizontalBorderSpacing);

    if (cell->isOrthogonal())
        cellLocation = cellLocation.transposedPoint();
    cell->setLogicalLocation(cellLocation);
    view().frameView().layoutContext().addLayoutDelta(oldCellLocation - cell->location());
}

} // namespace WebCore
