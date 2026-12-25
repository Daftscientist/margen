/*
 * Copyright (C) 2012-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// RenderMultiColumnSet's layout half (G5 M): column height balancing, forced and implicit breaks and the set's layout.
// These are RenderMultiColumnSet member definitions moved here unchanged from rendering/RenderMultiColumnSet.cpp. The members it forwards are defined
// here as RenderMultiColumnSet::<name>Implementation and reached through IntegratedRenderFragmentLayout; the ones only layout code calls keep
// their names.
// The integrated layout family of M (IntegratedRenderFragmentLayout) is at the end of this file.

#include "config.h"
#include "RenderMultiColumnSet.h"

#include "HitTestResult.h"
#include "InlineIteratorLineBoxInlines.h"
#include "LocalFrameViewBase.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBlockInlines.h"
#include "RenderBoxFragmentInfo.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderLayer.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/RenderFragmentStageClients.h>

namespace WebCore {

// Content with very many rows in a row (e.g. enclosing columns of one pixel) continues in overflowing columns.
static constexpr size_t maximumNumberOfRows = 1000;

std::optional<RenderMultiColumnSet::EnclosingColumns> RenderMultiColumnSet::currentEnclosingColumns() const
{
    // This is only for the usual columns. Columns that stack in the block direction are pages, and not inside other columns.
    if (!multiColumnFlow()->progressionIsInline())
        return { };
    CheckedPtr container = multiColumnBlockFlow();
    CheckedPtr enclosingFlow = container->enclosingFragmentedFlow();
    if (!enclosingFlow || !container->view().frameView().layoutContext().layoutState())
        return { };
    // Zero when the enclosing columns are not balanced yet, or when they cannot split the container.
    auto enclosingColumnHeight = container->pageLogicalHeightForOffset(logicalTop());
    if (!enclosingColumnHeight)
        return { };
    auto logicalTopInFlow = container->offsetFromLogicalTopOfFirstPage() + logicalTop();
    return EnclosingColumns { logicalTopInFlow, enclosingFlow->pageRemainingLogicalHeightForOffset(logicalTopInFlow, ExcludePageBoundary), enclosingColumnHeight };
}

std::optional<LayoutUnit> RenderMultiColumnSet::specifiedColumnHeight() const
{
    CheckedRef style = multiColumnBlockFlow()->style();
    if (auto columnHeight = style->columnHeight().tryLength())
        return Style::evaluate<LayoutUnit>(*columnHeight, style->usedZoomForLength());
    return { };
}

std::optional<RenderMultiColumnSet::WrappingRows> RenderMultiColumnSet::wrappingRows() const
{
    if (!multiColumnFlow()->progressionIsInline())
        return { };
    CheckedPtr container = multiColumnBlockFlow();
    CheckedRef style = container->style();
    auto columnHeight = specifiedColumnHeight();
    if (style->columnWrap() == ColumnWrap::Nowrap || (style->columnWrap() == ColumnWrap::Auto && !columnHeight))
        return { };
    // Without a column-height, the columns are as tall as the multi-column container when that has a height.
    if (!columnHeight && multiColumnFlow()->columnHeightAvailable())
        columnHeight = multiColumnFlow()->columnHeightAvailable();

    auto& rowGap = style->rowGap();
    // As for the gap between columns, the normal gap is 1em.
    auto gap = rowGap.isNormal() ? LayoutUnit { style->fontDescription().computedSize() }
        : Style::evaluate<LayoutUnit>(rowGap, multiColumnFlow()->columnHeightAvailable(), style->usedZoomForLength());
    return WrappingRows { columnHeight, gap, logicalTop() - container->borderAndPaddingBefore() };
}

RenderMultiColumnSet::WrappingRow RenderMultiColumnSet::wrappingRowAt(const WrappingRows& rows, const std::optional<EnclosingColumns>& enclosingColumns, LayoutUnit offset) const
{
    // There is always some progress from one row to the next.
    auto distanceBetweenRows = std::max(1_lu, *rows.columnHeight + rows.gap);
    CheckedPtr enclosingFlow = enclosingColumns ? multiColumnBlockFlow()->enclosingFragmentedFlow() : nullptr;
    if (!enclosingFlow) {
        auto rowLogicalTop = offset - intMod(rows.logicalTop + offset, distanceBetweenRows);
        return { rowLogicalTop, rowLogicalTop + distanceBetweenRows };
    }

    auto remainingHeightInEnclosingColumn = [&](LayoutUnit offset, PageBoundaryRule pageBoundaryRule) {
        return enclosingFlow->pageRemainingLogicalHeightForOffset(enclosingColumns->logicalTopInFlow + offset, pageBoundaryRule);
    };
    auto rowLogicalTop = -rows.logicalTop;
    while (true) {
        auto nextRowLogicalTop = rowLogicalTop + distanceBetweenRows;
        auto rowLogicalBottom = rowLogicalTop + *rows.columnHeight;
        if (auto remainingHeight = remainingHeightInEnclosingColumn(rowLogicalBottom, IncludePageBoundary); remainingHeight <= rows.gap) {
            // The gap ends with the enclosing column.
            nextRowLogicalTop = std::max(rowLogicalTop + 1_lu, rowLogicalBottom + remainingHeight);
        } else if (auto remainingHeight = remainingHeightInEnclosingColumn(nextRowLogicalTop, ExcludePageBoundary); remainingHeight < std::min(*rows.columnHeight, enclosingColumns->columnHeight)) {
            // A row goes to the next enclosing column rather than that it is split without need.
            nextRowLogicalTop += remainingHeight;
        }
        if (offset < nextRowLogicalTop)
            return { rowLogicalTop, nextRowLogicalTop };
        rowLogicalTop = nextRowLogicalTop;
    }
}

LayoutUnit RenderMultiColumnSet::logicalTopOfRowFrom(LayoutUnit offset) const
{
    if (!m_wrappingRows || !m_wrappingRows->columnHeight)
        return offset;
    auto row = wrappingRowAt(*m_wrappingRows, m_enclosingColumns, offset);
    return offset < row.logicalTop + std::max(1_lu, *m_wrappingRows->columnHeight) ? offset : row.logicalTopOfNextRow;
}

LayoutUnit RenderMultiColumnSet::logicalTopForSpannerInRows(LayoutUnit spannerLogicalTop, LayoutUnit spannerLogicalHeight) const
{
    auto rows = wrappingRows();
    if (!rows || !rows->columnHeight)
        return spannerLogicalTop;
    auto offset = spannerLogicalTop - logicalTop();
    auto row = wrappingRowAt(*rows, currentEnclosingColumns(), offset);
    if (offset == row.logicalTop || offset + spannerLogicalHeight <= row.logicalTop + *rows->columnHeight)
        return spannerLogicalTop;
    return logicalTop() + row.logicalTopOfNextRow;
}

std::optional<RenderMultiColumnSet::RowGap> RenderMultiColumnSet::rowGapBetween(LayoutUnit logicalBottomOfRow, LayoutUnit logicalTopOfNextRow) const
{
    if (!m_wrappingRows)
        return { };

    auto gapLogicalTop = logicalTopOfNextRow - m_wrappingRows->gap;
    if (m_wrappingRows->columnHeight) {
        // A row that ends with the enclosing column is followed by the next one right away, but the gap still counts.
        auto offsetInRow = logicalTopOfNextRow == logicalBottomOfRow ? logicalBottomOfRow - LayoutUnit::fromRawValue(1) : logicalBottomOfRow;
        auto row = wrappingRowAt(*m_wrappingRows, m_enclosingColumns, offsetInRow);
        if (logicalTopOfNextRow < row.logicalTopOfNextRow)
            return { };
        gapLogicalTop = row.logicalTop + std::max(1_lu, *m_wrappingRows->columnHeight);
    }
    if (gapLogicalTop < logicalBottomOfRow)
        return { };

    RowGap gap { gapLogicalTop, logicalTopOfNextRow };
    if (CheckedPtr enclosingFlow = m_enclosingColumns ? multiColumnBlockFlow()->enclosingFragmentedFlow() : nullptr) {
        auto remainingHeight = enclosingFlow->pageRemainingLogicalHeightForOffset(m_enclosingColumns->logicalTopInFlow + gapLogicalTop, IncludePageBoundary);
        gap.coincidesWithBreak = remainingHeight <= gap.logicalBottom - gap.logicalTop;
    }
    return gap;
}

void RenderMultiColumnSet::updateRowLimits(bool initial)
{
    auto enclosingColumns = currentEnclosingColumns();
    auto newWrappingRows = wrappingRows();
    if (!initial && enclosingColumns == m_enclosingColumns && newWrappingRows == m_wrappingRows)
        return;

    m_enclosingColumns = enclosingColumns;
    m_wrappingRows = newWrappingRows;
    m_fullRows.clear();
    m_lastRow = { logicalTopOfRowFrom(0_lu), { }, { } };
    m_repeatsLastRow = false;
    m_isMeasuringLastRow = false;
    m_spaceShortageInEnclosingColumn = { };
    if (!initial && requiresBalancing()) {
        // The set has moved. Start over with balancing.
        m_computedColumnHeight = 0;
        m_isMeasuringLastRow = true;
    }
}

LayoutUnit RenderMultiColumnSet::remainingHeightForRow(LayoutUnit offset) const
{
    LayoutUnit remainingHeight = RenderFragmentedFlow::maxLogicalHeight();
    if (m_wrappingRows && m_wrappingRows->columnHeight) {
        // The used value of column-height is at least 1px for the content that a column gets.
        auto rowLogicalBottom = wrappingRowAt(*m_wrappingRows, m_enclosingColumns, offset).logicalTop + std::max(1_lu, *m_wrappingRows->columnHeight);
        remainingHeight = std::max(0_lu, rowLogicalBottom - offset);
    }
    if (!m_enclosingColumns)
        return remainingHeight;
    if (!offset)
        return std::min(remainingHeight, m_enclosingColumns->remainingHeight);
    if (CheckedPtr enclosingFlow = multiColumnBlockFlow()->enclosingFragmentedFlow()) {
        auto remainingHeightInEnclosingColumn = enclosingFlow->pageRemainingLogicalHeightForOffset(m_enclosingColumns->logicalTopInFlow + offset, ExcludePageBoundary);
        if (remainingHeightInEnclosingColumn > 0)
            return std::min(remainingHeight, remainingHeightInEnclosingColumn);
    }
    return remainingHeight;
}

bool RenderMultiColumnSet::fillsRows() const
{
    auto hasRowHeight = m_enclosingColumns || (m_wrappingRows && m_wrappingRows->columnHeight);
    return hasRowHeight && multiColumnBlockFlow()->style().columnFill() == ColumnFill::Auto;
}

LayoutUnit RenderMultiColumnSet::maxHeightOfLastRow() const
{
    auto maxHeight = std::max(0_lu, m_maxColumnHeight - m_lastRow.logicalTop);
    return hasRowLimits() ? std::min(maxHeight, remainingHeightForRow(m_lastRow.logicalTop)) : maxHeight;
}

void RenderMultiColumnSet::createRowsToFill()
{
    m_fullRows.clear();
    m_lastRow = { logicalTopOfRowFrom(0_lu), { }, { } };
    m_repeatsLastRow = false;

    // Rows that wrap go on below the multi-column container when they do not fit.
    auto heightToFill = m_wrappingRows ? 0_lu : columnHeightToFill();
    auto totalHeight = heightToFill ? heightAdjustedForSetOffset(heightToFill) : RenderFragmentedFlow::maxLogicalHeight();
    while (true) {
        auto remainingHeight = totalHeight - m_lastRow.logicalTop;
        auto rowHeight = std::min(remainingHeight, remainingHeightForRow(m_lastRow.logicalTop));
        setAndConstrainColumnHeight(rowHeight);
        if (rowHeight >= remainingHeight || m_fullRows.size() >= maximumNumberOfRows)
            return;
        auto nextLogicalTop = logicalTopOfRowFrom(m_lastRow.logicalTop + rowHeight);
        auto hasOneLimit = !m_enclosingColumns || !m_wrappingRows;
        if (!heightToFill && hasOneLimit && remainingHeightForRow(nextLogicalTop) == rowHeight) {
            m_repeatsLastRow = true;
            m_repeatedRowDistance = nextLogicalTop - m_lastRow.logicalTop;
            return;
        }
        m_fullRows.append({ m_lastRow.logicalTop, m_lastRow.logicalTopInFlow, rowHeight });
        m_lastRow = { nextLogicalTop, m_lastRow.logicalTopInFlow + m_computedColumnCount * rowHeight, { } };
    }
}

void RenderMultiColumnSet::startNewRow()
{
    // The content that is in the overflowing columns would have fitted if the enclosing column was taller by the smallest shortage.
    if (m_enclosingColumns && m_minSpaceShortage > 0 && m_minSpaceShortage != RenderFragmentedFlow::maxLogicalHeight())
        m_spaceShortageInEnclosingColumn = std::min(m_minSpaceShortage, m_spaceShortageInEnclosingColumn.value_or(m_minSpaceShortage));

    m_fullRows.append({ m_lastRow.logicalTop, m_lastRow.logicalTopInFlow, m_computedColumnHeight });
    auto nextLogicalTop = m_lastRow.logicalTop + m_computedColumnHeight;
    if (m_wrappingRows) {
        // Columns that are shorter because of forced breaks do not make the row shorter.
        nextLogicalTop = m_wrappingRows->columnHeight ? logicalTopOfRowFrom(m_lastRow.logicalTop + remainingHeightForRow(m_lastRow.logicalTop))
            : nextLogicalTop + m_wrappingRows->gap;
    }
    m_lastRow = { nextLogicalTop, m_lastRow.logicalTopInFlow + m_computedColumnCount * m_computedColumnHeight, { } };
    m_computedColumnHeight = 0;
    m_isMeasuringLastRow = true;
}

// Finds the height of the tallest column of a column set whose columns are filled one after the other, after its content is
// laid out in columns of `columnHeight`. A column is as tall as the content up to the place where the next column begins, so the
// space that a break skips does not count. A box that can not be looked into and continues in the next column fills its column.
class TallestColumnFinder {
public:
    TallestColumnFinder(LayoutUnit setLogicalTop, LayoutUnit columnHeight)
        : m_setLogicalTop(setLogicalTop)
        , m_columnHeight(columnHeight)
    {
        ASSERT(columnHeight > 0);
    }

    // All offsets are in the block direction of the multi-column flow; blockOffset is where the block starts.
    void addContentsOf(const RenderBlockFlow& block, LayoutUnit blockOffset)
    {
        if (auto* floatingObjects = block.floatingObjectSet()) {
            for (auto& floatingObject : *floatingObjects) {
                if (floatingObject->isPlaced())
                    addRange(blockOffset + block.logicalTopForFloat(*floatingObject), blockOffset + block.logicalBottomForFloat(*floatingObject));
            }
        }

        if (block.childrenInline()) {
            for (auto lineBox = InlineIterator::firstLineBoxFor(block); lineBox; lineBox.traverseNext()) {
                addRange(blockOffset + LayoutUnit { lineBox->logicalTop() }, blockOffset + LayoutUnit { lineBox->logicalBottom() });
            }
            return;
        }

        CheckedPtr<const RenderBox> previousChild;
        for (CheckedPtr child = block.firstInFlowChildBox(); child; child = child->nextInFlowSiblingBox()) {
            if (previousChild) {
                // The next column begins after the margin between the two boxes.
                auto previousBottom = blockOffset + previousChild->logicalTop() + previousChild->logicalHeight();
                addRange(previousBottom, previousBottom + std::max({ 0_lu, previousChild->collapsedMarginAfter(), child->collapsedMarginBefore() }));
            }
            addBox(*child, blockOffset + child->logicalTop());
            previousChild = child.get();
        }
    }

    LayoutUnit height() const { return m_height; }

private:
    void addBox(const RenderBox& box, LayoutUnit boxTop)
    {
        auto boxBottom = boxTop + box.logicalHeight();
        CheckedPtr block = dynamicDowncast<RenderBlockFlow>(box);
        if (block && !contentsAreSplitBetweenColumns(*block))
            block = nullptr;

        if (block && continuesInNextColumn(boxTop, boxBottom) && isAsTallAsItsContents(*block)) {
            addRange(boxTop, boxTop + block->borderAndPaddingBefore());
            if (auto borderAndPaddingAfter = block->borderAndPaddingAfter(); borderAndPaddingAfter > 0)
                addRange(boxBottom - borderAndPaddingAfter, boxBottom);
        } else
            addRange(boxTop, boxBottom);

        // The contents can also be taller than the box.
        if (block)
            addContentsOf(*block, boxTop);
    }

    static bool contentsAreSplitBetweenColumns(const RenderBlockFlow& block)
    {
        return !block.isWritingModeRoot() && !block.hasNonVisibleOverflow() && !block.shouldApplySizeContainment() && !block.multiColumnFlow();
    }

    // Whether the block ends where its contents end, so that a break in the contents is the only reason for unused space in it.
    static bool isAsTallAsItsContents(const RenderBlockFlow& block)
    {
        auto& minHeight = block.style().logicalMinHeight();
        return block.style().logicalHeight().isAuto()
            && (minHeight.isAuto() || minHeight.isPossiblyZero())
            && !block.style().aspectRatio().hasRatio()
            && !block.isFieldset();
    }

    LayoutUnit logicalTopOfColumnAt(LayoutUnit offset) const
    {
        return offset - intMod(offset - m_setLogicalTop, m_columnHeight);
    }

    bool continuesInNextColumn(LayoutUnit top, LayoutUnit bottom) const
    {
        top = std::max(top, m_setLogicalTop);
        return bottom > logicalTopOfColumnAt(top) + m_columnHeight;
    }

    void addRange(LayoutUnit top, LayoutUnit bottom)
    {
        // The content of the column sets before this one.
        if (bottom <= m_setLogicalTop)
            return;
        top = std::max(top, m_setLogicalTop);
        m_height = std::max(m_height, std::min(bottom - logicalTopOfColumnAt(top), m_columnHeight));
    }

    LayoutUnit m_setLogicalTop;
    LayoutUnit m_columnHeight;
    LayoutUnit m_height;
};

void RenderMultiColumnSet::setAndConstrainColumnHeight(LayoutUnit newHeight)
{
    m_computedColumnHeight = std::min(newHeight, maxHeightOfLastRow());
    
    // FIXME: The available column height is not the same as the constrained height specified
    // by the pagination API. The column set in this case is allowed to be bigger than the
    // height of a single column. We cache available column height in order to use it
    // in computeLogicalHeight later. This is pretty gross, and maybe there's a better way
    // to formalize the idea of clamped column heights without having a view dependency
    // here.
    m_availableColumnHeight = m_computedColumnHeight;
    if (multiColumnFlow() && !multiColumnFlow()->progressionIsInline() && parent()->isRenderView()) {
        int pageLength = view().frameView().pagination().pageLength;
        if (pageLength)
            m_computedColumnHeight = pageLength;
    }
    
    m_columnHeightComputed = true;

    // FIXME: the height may also be affected by the enclosing pagination context, if any.
}

unsigned RenderMultiColumnSet::findRunWithTallestColumns() const
{
    unsigned indexWithLargestHeight = 0;
    LayoutUnit largestHeight;
    LayoutUnit previousOffset = logicalTopOfLastRowInFragmentedFlow();
    size_t runCount = m_contentRuns.size();
    ASSERT(runCount);
    for (size_t i = 0; i < runCount; i++) {
        const ContentRun& run = m_contentRuns[i];
        LayoutUnit height = run.columnLogicalHeight(previousOffset);
        if (largestHeight < height) {
            largestHeight = height;
            indexWithLargestHeight = i;
        }
        previousOffset = run.breakOffset();
    }
    return indexWithLargestHeight;
}

void RenderMultiColumnSet::distributeImplicitBreaks()
{
#ifndef NDEBUG
    // There should be no implicit breaks assumed at this point.
    for (unsigned i = 0; i < forcedBreaksCount(); i++)
        ASSERT(!m_contentRuns[i].assumedImplicitBreaks());
#endif // NDEBUG

    // Insert a final content run to encompass all content. This will include overflow if this is
    // the last set.
    addForcedBreak(logicalBottomInFragmentedFlow());
    // The columns of the content after the last break that fits in this row go to the next row.
    if (m_wrappingRows && forcedBreaksCount() > m_computedColumnCount)
        m_contentRuns.shrink(m_computedColumnCount);
    unsigned breakCount = forcedBreaksCount();

    // If there is room for more breaks (to reach the used value of column-count), imagine that we
    // insert implicit breaks at suitable locations. At any given time, the content run with the
    // currently tallest columns will get another implicit break "inserted", which will increase its
    // column count by one and shrink its columns' height. Repeat until we have the desired total
    // number of breaks. The largest column height among the runs will then be the initial column
    // height for the balancer to use.
    while (breakCount < m_computedColumnCount) {
        unsigned index = findRunWithTallestColumns();
        m_contentRuns[index].assumeAnotherImplicitBreak();
        breakCount++;
    }
}

LayoutUnit RenderMultiColumnSet::calculateBalancedHeight(bool initial) const
{
    if (initial) {
        // Start with the lowest imaginable column height.
        unsigned index = findRunWithTallestColumns();
        LayoutUnit startOffset = index > 0 ? m_contentRuns[index - 1].breakOffset() : logicalTopOfLastRowInFragmentedFlow();
        return std::max<LayoutUnit>(m_contentRuns[index].columnLogicalHeight(startOffset), m_minimumColumnHeight);
    }

    LayoutUnit sizeContainmentShortage = std::max<LayoutUnit>(LayoutUnit(), m_spaceShortageForSizeContainment);
    if (columnCount() - firstColumnOfLastRow() <= computedColumnCount()) {
        // With the current column height, the content fits without creating overflowing columns. We're done.
        return m_computedColumnHeight + sizeContainmentShortage;
    }

    if (forcedBreaksCount() >= computedColumnCount()) {
        // Too many forced breaks to allow any implicit breaks. Initial balancing should already
        // have set a good height. There's nothing more we should do.
        return m_computedColumnHeight + sizeContainmentShortage;
    }

    if (m_computedColumnHeight >= maxHeightOfLastRow()) {
        // We cannot stretch any further. We'll just have to live with the overflowing columns. This
        // typically happens if the max column height is less than the height of the tallest piece
        // of unbreakable content (e.g. lines).
        return m_computedColumnHeight;
    }

    // If the initial guessed column height wasn't enough, stretch it now. Stretch by the lowest
    // amount of space shortage found during layout.

    ASSERT(m_minSpaceShortage > 0); // We should never _shrink_ the height!
    // ASSERT(m_minSpaceShortage != RenderFragmentedFlow::maxLogicalHeight()); // If this happens, we probably have a bug.
    if (m_minSpaceShortage == RenderFragmentedFlow::maxLogicalHeight())
        return m_computedColumnHeight + sizeContainmentShortage; // So bail out rather than looping infinitely.

    auto toAdd = std::max<LayoutUnit>(sizeContainmentShortage, m_minSpaceShortage);
    return m_computedColumnHeight + toAdd;
}

void RenderMultiColumnSet::clearForcedBreaks()
{
    m_contentRuns.clear();
}

void RenderMultiColumnSet::addForcedBreak(LayoutUnit offsetFromFirstPage)
{
    if (!requiresBalancing())
        return;
    // Only the columns of the last row are being balanced.
    if (offsetFromFirstPage <= logicalTopOfLastRowInFragmentedFlow() && !m_fullRows.isEmpty())
        return;
    if (!m_contentRuns.isEmpty() && offsetFromFirstPage <= m_contentRuns.last().breakOffset())
        return;
    // Runs beyond the used column count end up in overflowing columns. These are as tall as the other
    // columns, so their content counts for the column height as well.
    m_contentRuns.append(ContentRun(offsetFromFirstPage));
}

bool RenderMultiColumnSet::recalculateColumnHeight(bool initial)
{
    LayoutUnit oldColumnHeight = m_computedColumnHeight;
    if (requiresBalancing()) {
        auto isMeasured = initial || m_isMeasuringLastRow;
        m_isMeasuringLastRow = false;
        if (isMeasured) {
            distributeImplicitBreaks();
            if (hasRowLimits()) {
                // Do not start in this enclosing column or row if not even the first line or unbreakable box fits.
                auto remainingHeight = remainingHeightForRow(m_lastRow.logicalTop);
                auto fullHeight = m_wrappingRows ? m_wrappingRows->columnHeight.value_or(RenderFragmentedFlow::maxLogicalHeight()) : m_enclosingColumns->columnHeight;
                if (m_minimumHeightAtTopOfLastRow > remainingHeight && remainingHeight < fullHeight && m_lastRow.logicalTop + remainingHeight < m_maxColumnHeight)
                    m_lastRow.logicalTop = logicalTopOfRowFrom(m_lastRow.logicalTop + remainingHeight);
            }
        }
        LayoutUnit newColumnHeight = calculateBalancedHeight(isMeasured);
        setAndConstrainColumnHeight(newColumnHeight);

        auto hasOverflowingColumns = columnCount() - firstColumnOfLastRow() > computedColumnCount();
        auto isLimitedByRow = hasRowLimits() && m_computedColumnHeight > 0 && m_lastRow.logicalTop + m_computedColumnHeight < m_maxColumnHeight
            && m_computedColumnHeight == remainingHeightForRow(m_lastRow.logicalTop);
        auto hasMoreForcedBreaksThanColumns = m_wrappingRows && forcedBreaksCount() >= computedColumnCount();
        if (!isMeasured && m_computedColumnHeight == oldColumnHeight && hasOverflowingColumns && (isLimitedByRow || hasMoreForcedBreaksThanColumns) && m_fullRows.size() < maximumNumberOfRows) {
            startNewRow();
            m_minSpaceShortage = RenderFragmentedFlow::maxLogicalHeight();
            return true;
        }
        // After having calculated an initial column height, the multicol container typically needs at
        // least one more layout pass with a new column height, but if a height was specified, we only
        // need to do this if we think that we need less space than specified. Conversely, if we
        // determined that the columns need to be as tall as the specified height of the container, we
        // have already laid it out correctly, and there's no need for another pass.
    } else if (hasRowLimits()) {
        // The rows are updated for the position of the column set before each layout pass.
        shortenColumnsToTallestColumn();
    } else {
        // The position of the column set may have changed, in which case height available for
        // columns may have changed as well.
        setAndConstrainColumnHeight(m_computedColumnHeight);
        if (m_computedColumnHeight == oldColumnHeight)
            shortenColumnsToTallestColumn();
    }
    if (m_computedColumnHeight == oldColumnHeight) {
        // No change. We're done, unless the columns before a spanner got another height in the last pass: the rows after the
        // spanner have to be where they would be without it. Boxes that move back and forth do not get any number of passes.
        constexpr unsigned maximumNumberOfPassesForMovedRows = 16;
        if (!m_wrappingRows || !m_wrappingRows->columnHeight || m_passesForMovedRows >= maximumNumberOfPassesForMovedRows)
            return false;
        if (m_wrappingRows->logicalTop == logicalTopAfterPreviousBox() - multiColumnBlockFlow()->borderAndPaddingBefore())
            return false;
        ++m_passesForMovedRows;
    }

    m_minSpaceShortage = RenderFragmentedFlow::maxLogicalHeight();
    return true; // Need another pass.
}

bool RenderMultiColumnSet::fillsMaxHeightOfContainer() const
{
    return multiColumnFlow()->progressionIsInline() && !multiColumnFlow()->columnHeightAvailable() && !requiresBalancing();
}

void RenderMultiColumnSet::shortenColumnsToTallestColumn()
{
    if (!fillsMaxHeightOfContainer() || !hasBeenFlowed())
        return;
    // Columns in rows, and columns with a column-height, have the height of the row or that height.
    if (hasRows() || m_wrappingRows || specifiedColumnHeight() || !columnHeightToFill())
        return;

    if (m_shortenedColumns) {
        // The shorter columns should hold the same content. If they do not, go back to the full height.
        if (columnCount() > m_shortenedColumns->columnCount) {
            m_shortenedColumns->height = m_shortenedColumns->fullHeight;
            setAndConstrainColumnHeight(m_shortenedColumns->height);
        }
        return;
    }

    TallestColumnFinder tallestColumn { logicalTopInFragmentedFlow(), m_computedColumnHeight };
    tallestColumn.addContentsOf(*multiColumnFlow(), 0_lu);
    // Columns without content keep their height, because zero stands for a height that is not known.
    auto height = tallestColumn.height() > 0 ? tallestColumn.height() : m_computedColumnHeight;
    m_shortenedColumns = ShortenedColumns { m_computedColumnHeight, columnCount(), height };
    setAndConstrainColumnHeight(height);
}

void RenderMultiColumnSet::recordSpaceShortage(LayoutUnit offsetInFragmentedFlow, LayoutUnit spaceShortage)
{
    if (spaceShortage >= m_minSpaceShortage)
        return;
    // Only the columns of the last row are being balanced.
    if (!m_fullRows.isEmpty() && offsetInFragmentedFlow < logicalTopOfLastRowInFragmentedFlow())
        return;

    // The space shortage is what we use as our stretch amount. We need a positive number here in
    // order to get anywhere. Some lines actually have zero height. Ignore them.
    if (spaceShortage > 0)
        m_minSpaceShortage = spaceShortage;
}

void RenderMultiColumnSet::updateLogicalWidthImplementation()
{
    setComputedColumnWidthAndCount(multiColumnFlow()->columnWidth(), multiColumnFlow()->columnCount()); // FIXME: This will eventually vary if we are contained inside fragments.
    
    // FIXME: When we add fragments support, we'll start it off at the width of the multi-column
    // block in that particular fragment.
    setLogicalWidth(multiColumnBlockFlow()->contentBoxLogicalWidth());
}

bool RenderMultiColumnSet::requiresBalancing() const
{
    if (!multiColumnFlow()->progressionIsInline())
        return false;

    if (auto* next = RenderMultiColumnFlow::nextColumnSetOrSpannerSiblingOf(this)) {
        if (!next->isRenderMultiColumnSet() && !next->isLegend()) {
            // If we're followed by a spanner, we need to balance.
            ASSERT(multiColumnFlow()->findColumnSpannerPlaceholder(*next));
            return true;
        }
    }
    RenderBlockFlow* container = multiColumnBlockFlow();
    if (container->style().columnFill() == ColumnFill::Balance)
        return true;
    return !columnHeightToFill() && !fillsRows();
}

std::optional<LayoutUnit> RenderMultiColumnSet::definiteMaxHeightOfContainer() const
{
    CheckedPtr container = multiColumnBlockFlow();
    auto& maxHeight = container->style().logicalMaxHeight();
    if (maxHeight.isNone())
        return { };
    return container->computeContentLogicalHeight(maxHeight, std::nullopt);
}

LayoutUnit RenderMultiColumnSet::columnHeightToFill() const
{
    if (auto columnHeight = specifiedColumnHeight())
        return std::max(1_lu, *columnHeight);
    if (auto availableHeight = multiColumnFlow()->columnHeightAvailable())
        return availableHeight;
    if (multiColumnBlockFlow()->style().columnFill() == ColumnFill::Balance)
        return { };
    return definiteMaxHeightOfContainer().value_or(0_lu);
}

LayoutUnit RenderMultiColumnSet::logicalTopAfterPreviousBox() const
{
    if (auto* previous = RenderMultiColumnFlow::previousColumnSetOrSpannerSiblingOf(this))
        return previous->logicalBottom() + previous->marginAfter();
    return multiColumnBlockFlow()->borderAndPaddingBefore();
}

void RenderMultiColumnSet::prepareForLayout(bool initial)
{
    // Guess box logical top. This might eliminate the need for another layout pass.
    setLogicalTop(logicalTopAfterPreviousBox());

    // Set box width. This also sets the number of columns in a row.
    updateLogicalWidth();

    if (initial) {
        m_passesForMovedRows = 0;
        m_maxColumnHeight = calculateMaxColumnHeight();
        m_shortenedColumns = { };
    }
    // The rows can only change when another layout pass can follow.
    if (initial || multiColumnFlow()->inBalancingPass())
        updateRowLimits(initial);

    if (requiresBalancing()) {
        if (initial) {
            m_computedColumnHeight = 0;
            m_availableColumnHeight = 0;
            m_columnHeightComputed = false;
        }
    } else {
        if (hasRowLimits())
            createRowsToFill();
        else
            setAndConstrainColumnHeight(heightAdjustedForSetOffset(columnHeightToFill()));
        if (m_shortenedColumns) {
            if (m_computedColumnHeight == m_shortenedColumns->fullHeight && !hasRows())
                setAndConstrainColumnHeight(m_shortenedColumns->height);
            else {
                // The set has moved, so there is a different height to fill. Find the tallest column again.
                m_shortenedColumns = { };
            }
        }
    }

    // Any breaks will be re-inserted during layout, so get rid of what we already have.
    clearForcedBreaks();

    // Nuke previously stored minimum column height. Contents may have changed for all we know.
    m_minimumColumnHeight = 0;
    m_minimumHeightAtTopOfLastRow = 0;

    m_spaceShortageForSizeContainment = 0;

    // Start with "infinite" flow thread portion height until height is known.
    setLogicalBottomInFragmentedFlow(RenderFragmentedFlow::maxLogicalHeight());

    setNeedsLayout(MarkingBehavior::MarkOnlyThis);
}

void RenderMultiColumnSet::beginFlow(RenderBlock* container)
{
    RenderMultiColumnFlow* fragmentedFlow = multiColumnFlow();

    // At this point layout is exactly at the beginning of this set. Store block offset from flow
    // thread start.
    LayoutUnit logicalTopInFragmentedFlow = fragmentedFlow->offsetFromLogicalTopOfFirstFragment(container) + container->logicalHeight();
    setLogicalTopInFragmentedFlow(logicalTopInFragmentedFlow);
}

void RenderMultiColumnSet::endFlow(RenderBlock* container, LayoutUnit bottomInContainer)
{
    RenderMultiColumnFlow* fragmentedFlow = multiColumnFlow();

    // At this point layout is exactly at the end of this set. Store block offset from flow thread
    // start. Also note that a new column height may have affected the height used in the flow
    // thread (because of struts), which may affect the number of columns. So we also need to update
    // the flow thread portion height in order to be able to calculate actual column-count.
    LayoutUnit logicalBottomInFragmentedFlow = fragmentedFlow->offsetFromLogicalTopOfFirstFragment(container) + bottomInContainer;
    setLogicalBottomInFragmentedFlow(logicalBottomInFragmentedFlow);
    container->setLogicalHeight(bottomInContainer);
}

void RenderMultiColumnSet::layoutImplementation()
{
    RenderBlockFlow::layout();

    // At this point the logical top and bottom of the column set are known. Update maximum column
    // height (multicol height may be constrained).
    m_maxColumnHeight = calculateMaxColumnHeight();

    if (m_enclosingColumns && m_spaceShortageInEnclosingColumn) {
        // Let the enclosing columns know how much taller they have to be to have less content move to the next one.
        CheckedPtr container = multiColumnBlockFlow();
        if (CheckedPtr enclosingFlow = container->enclosingFragmentedFlow())
            enclosingFlow->setPageBreak(container.get(), m_enclosingColumns->logicalTopInFlow, *m_spaceShortageInEnclosingColumn);
    }

    if (!nextSiblingMultiColumnSet()) {
        // This is the last set, i.e. the last fragment. Seize the opportunity to validate them.
        multiColumnFlow()->validateFragments();
    }
}

RenderBox::LogicalExtentComputedValues RenderMultiColumnSet::computeLogicalHeightImplementation(LayoutUnit, LayoutUnit logicalTop) const
{
    if (m_wrappingRows && m_wrappingRows->columnHeight && !RenderMultiColumnFlow::nextColumnSetOrSpannerSiblingOf(this)) {
        // A row is always as tall as its columns can be, unless a spanner ends it.
        auto lastRowLogicalTop = hasBeenFlowed() ? columnGeometry(columnCount() - 1).rowLogicalTop : m_lastRow.logicalTop;
        auto rowHeight = std::max(0_lu, std::min(*m_wrappingRows->columnHeight, remainingHeightForRow(lastRowLogicalTop)));
        return { lastRowLogicalTop + rowHeight, logicalTop, ComputedMarginValues() };
    }

    if (hasRowLimits()) {
        auto lastRowIsAsTallAsItsContent = !requiresBalancing() && !multiColumnFlow()->columnHeightAvailable() && hasBeenFlowed();
        if (!lastRowIsAsTallAsItsContent)
            return { m_lastRow.logicalTop + m_computedColumnHeight, logicalTop, ComputedMarginValues() };
        auto lastColumn = columnGeometry(columnCount() - 1);
        auto rowHeight = lastColumn.indexInRow ? lastColumn.logicalHeight : std::min(lastColumn.logicalHeight, logicalHeightInFragmentedFlow() - lastColumn.logicalTopInFlow);
        return { lastColumn.rowLogicalTop + rowHeight, logicalTop, ComputedMarginValues() };
    }

    auto logicalHeight = m_availableColumnHeight;
    // Columns that fill the max-height of the container are only as tall as the tallest of them (shortenColumnsToTallestColumn).
    // One column, and columns without content, end with the content.
    if (fillsMaxHeightOfContainer() && hasBeenFlowed())
        logicalHeight = std::min(logicalHeight, logicalHeightInFragmentedFlow());
    return { logicalHeight, logicalTop, ComputedMarginValues() };
}

LayoutUnit RenderMultiColumnSet::calculateMaxColumnHeight() const
{
    if (wrappingRows())
        return RenderFragmentedFlow::maxLogicalHeight();
    if (auto columnHeight = specifiedColumnHeight())
        return std::max(1_lu, *columnHeight);
    // The available height is already limited by the min-height and max-height of the container.
    if (auto availableHeight = multiColumnFlow()->columnHeightAvailable())
        return heightAdjustedForSetOffset(availableHeight);
    return heightAdjustedForSetOffset(definiteMaxHeightOfContainer().value_or(RenderFragmentedFlow::maxLogicalHeight()));
}

void RenderMultiColumnSet::addOverflowFromInFlowChildrenImplementation(OptionSet<ComputeOverflowOptions> options)
{
    UNUSED_PARAM(options);

    // FIXME: Need to do much better here.
    unsigned colCount = columnCount();
    if (!colCount)
        return;
    
    LayoutRect lastRect = columnRectAt(colCount - 1);
    addLayoutOverflow(lastRect);
    if (!hasNonVisibleOverflow())
        addVisualOverflow(lastRect);
    if (hasRenderOverflow())
        m_overflow->addContentOverflow(lastRect);
}

// The integrated layout family of M: each operation runs the original body.
class IntegratedRenderFragmentLayout final : public RenderFragmentLayoutClient, public RefCounted<IntegratedRenderFragmentLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void layout(RenderFragmentedFlow& renderer) final { renderer.layoutImplementation(); }
    void updateLogicalWidth(RenderFragmentedFlow& renderer) final { renderer.updateLogicalWidthImplementation(); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderFragmentedFlow& renderer, LayoutUnit unused, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(unused, logicalTop); }
    bool addForcedFragmentBreak(RenderFragmentedFlow& renderer, const RenderBlock* block, LayoutUnit offsetBreakInFragmentedFlow, RenderBox* unused, bool unused2, LayoutUnit* offsetBreakAdjustment) final { return renderer.addForcedFragmentBreakImplementation(block, offsetBreakInFragmentedFlow, unused, unused2, offsetBreakAdjustment); }
    void addFragmentsVisualEffectOverflow(RenderFragmentedFlow& renderer, const RenderBox& box) final { renderer.addFragmentsVisualEffectOverflowImplementation(box); }

    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFragmentContainer& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderFragmentContainer& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }

    void layout(RenderMultiColumnFlow& renderer) final { renderer.layoutImplementation(); }
    void fragmentedFlowDescendantBoxLaidOut(RenderMultiColumnFlow& renderer, RenderBox* descendant) final { renderer.fragmentedFlowDescendantBoxLaidOutImplementation(descendant); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMultiColumnFlow& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    void setPageBreak(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit spaceShortage) final { renderer.setPageBreakImplementation(block, offset, spaceShortage); }
    void updateMinimumPageHeight(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit minHeight) final { renderer.updateMinimumPageHeightImplementation(block, offset, minHeight); }
    void updateSpaceShortageForSizeContainment(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, LayoutUnit shortage) final { renderer.updateSpaceShortageForSizeContainmentImplementation(block, offset, shortage); }
    bool addForcedFragmentBreak(RenderMultiColumnFlow& renderer, const RenderBlock* block, LayoutUnit offset, RenderBox* unused, bool unused2, LayoutUnit* offsetBreakAdjustment) final { return renderer.addForcedFragmentBreakImplementation(block, offset, unused, unused2, offsetBreakAdjustment); }

    void updateLogicalWidth(RenderMultiColumnSet& renderer) final { renderer.updateLogicalWidthImplementation(); }
    void layout(RenderMultiColumnSet& renderer) final { renderer.layoutImplementation(); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMultiColumnSet& renderer, LayoutUnit unused, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(unused, logicalTop); }
    void addOverflowFromInFlowChildren(RenderMultiColumnSet& renderer, OptionSet<RenderBlock::ComputeOverflowOptions> options) final { renderer.addOverflowFromInFlowChildrenImplementation(options); }
};

void installRenderFragmentLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderFragmentLayoutClient>(adoptRef(*new IntegratedRenderFragmentLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
