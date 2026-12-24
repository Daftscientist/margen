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

#include "config.h"
#include "RenderMultiColumnSet.h"

#include "HitTestResult.h"
#include "InlineIteratorLineBoxInlines.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <WebCore/RenderFragmentStageClients.h>
#include <WebCore/RenderFragmentStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderMultiColumnSet);

RenderMultiColumnSet::RenderMultiColumnSet(RenderFragmentedFlow& fragmentedFlow, Style::ComputedStyle&& style)
    : RenderFragmentContainerSet(Type::MultiColumnSet, fragmentedFlow.document(), WTF::move(style), fragmentedFlow)
    , m_maxColumnHeight(RenderFragmentedFlow::maxLogicalHeight())
    , m_minSpaceShortage(RenderFragmentedFlow::maxLogicalHeight())
{
    ASSERT(isRenderMultiColumnSet());
}

RenderMultiColumnSet::~RenderMultiColumnSet() = default;

// Forwarding members (G5 M): the original signatures stay here (vtable slots and every caller outside
// the halves). The bodies are RenderMultiColumnSet::<name>Implementation in layout/algorithms/g5/m/ and
// paint/g5/m/, reached through the typed families (rendering/stage/m/RenderFragmentStageClients.h).

void RenderMultiColumnSet::updateLogicalWidth()
{
    renderFragmentLayoutClient(*this).updateLogicalWidth(*this);
}

void RenderMultiColumnSet::layout()
{
    renderFragmentLayoutClient(*this).layout(*this);
}

RenderBox::LogicalExtentComputedValues RenderMultiColumnSet::computeLogicalHeight(LayoutUnit unused, LayoutUnit logicalTop) const
{
    return renderFragmentLayoutClient(*this).computeLogicalHeight(*this, unused, logicalTop);
}

void RenderMultiColumnSet::paintColumnRules(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderFragmentPaintClient(*this).paintColumnRules(*this, paintInfo, paintOffset);
}

void RenderMultiColumnSet::addOverflowFromInFlowChildren(OptionSet<ComputeOverflowOptions> options)
{
    renderFragmentLayoutClient(*this).addOverflowFromInFlowChildren(*this, options);
}

RenderMultiColumnSet* RenderMultiColumnSet::nextSiblingMultiColumnSet() const
{
    for (RenderObject* sibling = nextSibling(); sibling; sibling = sibling->nextSibling()) {
        if (auto multiColumnSet = dynamicDowncast<RenderMultiColumnSet>(*sibling))
            return multiColumnSet;
    }
    return nullptr;
}

RenderMultiColumnSet* RenderMultiColumnSet::previousSiblingMultiColumnSet() const
{
    for (RenderObject* sibling = previousSibling(); sibling; sibling = sibling->previousSibling()) {
        if (auto* multiColumnSet = dynamicDowncast<RenderMultiColumnSet>(*sibling))
            return multiColumnSet;
    }
    return nullptr;
}

RenderObject* RenderMultiColumnSet::firstRendererInFragmentedFlow() const
{
    if (auto* sibling = RenderMultiColumnFlow::previousColumnSetOrSpannerSiblingOf(this)) {
        // Adjacent sets should not occur. Currently we would have no way of figuring out what each
        // of them contains then.
        ASSERT(!sibling->isRenderMultiColumnSet());
        if (RenderMultiColumnSpannerPlaceholder* placeholder = multiColumnFlow()->findColumnSpannerPlaceholder(*sibling))
            return placeholder->nextInPreOrderAfterChildren();
        ASSERT_NOT_REACHED();
    }
    return fragmentedFlow()->firstChild();
}

RenderObject* RenderMultiColumnSet::lastRendererInFragmentedFlow() const
{
    if (auto* sibling = RenderMultiColumnFlow::nextColumnSetOrSpannerSiblingOf(this)) {
        // Adjacent sets should not occur. Currently we would have no way of figuring out what each
        // of them contains then.
        ASSERT(!sibling->isRenderMultiColumnSet());
        if (RenderMultiColumnSpannerPlaceholder* placeholder = multiColumnFlow()->findColumnSpannerPlaceholder(*sibling))
            return placeholder->previousInPreOrder();
        ASSERT_NOT_REACHED();
    }
    return fragmentedFlow()->lastLeafChild();
}

static bool precedesRenderer(const RenderObject* renderer, const RenderObject* boundary)
{
    for (; renderer; renderer = renderer->nextInPreOrder()) {
        if (renderer == boundary)
            return true;
    }
    return false;
}

bool RenderMultiColumnSet::containsRendererInFragmentedFlow(const RenderObject& renderer) const
{
    if (!previousSiblingMultiColumnSet() && !nextSiblingMultiColumnSet()) {
        // There is only one set. This is easy, then.
        return renderer.isDescendantOf(m_fragmentedFlow.get());
    }

    RenderObject* firstRenderer = firstRendererInFragmentedFlow();
    RenderObject* lastRenderer = lastRendererInFragmentedFlow();
    ASSERT(firstRenderer);
    ASSERT(lastRenderer);

    // This is SLOW! But luckily very uncommon.
    return precedesRenderer(firstRenderer, &renderer) && precedesRenderer(&renderer, lastRenderer);
}

void RenderMultiColumnSet::setLogicalTopInFragmentedFlow(LayoutUnit logicalTop)
{
    LayoutRect rect = fragmentedFlowPortionRect();
    if (isHorizontalWritingMode())
        rect.setY(logicalTop);
    else
        rect.setX(logicalTop);
    setFragmentedFlowPortionRect(rect);
}

void RenderMultiColumnSet::setLogicalBottomInFragmentedFlow(LayoutUnit logicalBottom)
{
    LayoutRect rect = fragmentedFlowPortionRect();
    if (isHorizontalWritingMode())
        rect.shiftMaxYEdgeTo(logicalBottom);
    else
        rect.shiftMaxXEdgeTo(logicalBottom);
    setFragmentedFlowPortionRect(rect);
}

LayoutUnit RenderMultiColumnSet::heightAdjustedForSetOffset(LayoutUnit height) const
{
    RenderBlockFlow& multicolBlock = downcast<RenderBlockFlow>(*parent());
    LayoutUnit contentLogicalTop = logicalTop() - multicolBlock.borderAndPaddingBefore();

    height -= contentLogicalTop;
    return std::max(height, 1_lu); // Let's avoid zero height, as that would probably cause an infinite amount of columns to be created.
}

LayoutUnit RenderMultiColumnSet::pageLogicalTopForOffset(LayoutUnit offset) const
{
    unsigned columnIndex = columnIndexAtOffset(offset, AssumeNewColumns);
    return logicalTopInFragmentedFlow() + columnGeometry(columnIndex).logicalTopInFlow;
}

LayoutUnit RenderMultiColumnSet::pageLogicalHeightForOffset(LayoutUnit offset) const
{
    if (m_fullRows.isEmpty())
        return m_computedColumnHeight;
    return columnGeometry(columnIndexAtOffset(offset, AssumeNewColumns)).logicalHeight;
}

bool RenderMultiColumnSet::hasUniformPageLogicalHeight() const
{
    return m_fullRows.isEmpty();
}

LayoutUnit RenderMultiColumnSet::heightForUnsplittableContentAtOffset(LayoutUnit offset) const
{
    auto offsetInSet = offset - logicalTopInFragmentedFlow();
    if (hasRowLimits() && !m_fullRows.isEmpty() && m_computedColumnHeight && offsetInSet >= m_lastRow.logicalTopInFlow)
        return std::max(m_computedColumnHeight, remainingHeightForRow(m_lastRow.logicalTop));
    return pageLogicalHeightForOffset(offset);
}

LayoutUnit RenderMultiColumnSet::maxHeightForUnsplittableContentFromOffset(LayoutUnit offset) const
{
    auto maxHeight = heightForUnsplittableContentAtOffset(offset);
    auto offsetInSet = offset - logicalTopInFragmentedFlow();
    if (offsetInSet >= m_lastRow.logicalTopInFlow)
        return maxHeight;
    for (auto& row : m_fullRows) {
        if (row.logicalTopInFlow > offsetInSet)
            maxHeight = std::max(maxHeight, row.columnHeight);
    }
    return std::max(maxHeight, heightForUnsplittableContentAtOffset(logicalTopOfLastRowInFragmentedFlow()));
}

RenderMultiColumnSet::ColumnGeometry RenderMultiColumnSet::columnGeometry(unsigned index) const
{
    auto rowIndex = index / m_computedColumnCount;
    if (rowIndex < m_fullRows.size()) {
        auto& row = m_fullRows[rowIndex];
        auto indexInRow = index % m_computedColumnCount;
        return { indexInRow, row.logicalTop, row.logicalTopInFlow + indexInRow * row.columnHeight, row.columnHeight };
    }

    auto indexInLastRow = index - firstColumnOfLastRow();
    auto logicalTopInFlow = m_lastRow.logicalTopInFlow + indexInLastRow * m_computedColumnHeight;
    if (!m_repeatsLastRow)
        return { indexInLastRow, m_lastRow.logicalTop, logicalTopInFlow, m_computedColumnHeight };
    auto repetition = indexInLastRow / m_computedColumnCount;
    return { indexInLastRow % m_computedColumnCount, m_lastRow.logicalTop + repetition * m_repeatedRowDistance, logicalTopInFlow, m_computedColumnHeight };
}

LayoutUnit RenderMultiColumnSet::logicalHeightOfLastColumnRules() const
{
    auto rowLogicalTop = columnGeometry(columnCount() - 1).rowLogicalTop;
    auto rowLogicalHeight = contentBoxLogicalHeight() - rowLogicalTop;
    // The set can be taller than the rows that have content.
    if (hasRowLimits())
        rowLogicalHeight = std::min(rowLogicalHeight, remainingHeightForRow(rowLogicalTop));
    if (RenderMultiColumnFlow::nextColumnSetOrSpannerSiblingOf(this))
        return rowLogicalHeight;

    // After the last spanner they go on to the end of the multi-column container, or of the enclosing column.
    CheckedPtr container = multiColumnBlockFlow();
    auto remainingHeight = container->borderAndPaddingBefore() + container->contentBoxLogicalHeight() - logicalTop() - rowLogicalTop;
    if (hasRowLimits())
        remainingHeight = std::min(remainingHeight, remainingHeightForRow(rowLogicalTop));
    return std::max(rowLogicalHeight, remainingHeight);
}

Vector<std::pair<unsigned, unsigned>> RenderMultiColumnSet::columnRangesOfRows() const
{
    Vector<std::pair<unsigned, unsigned>> ranges;
    auto count = columnCount();
    unsigned rowStart = 0;
    while (rowStart < count) {
        auto columnsAreInOneRow = !m_repeatsLastRow && rowStart >= firstColumnOfLastRow();
        auto rowEnd = columnsAreInOneRow ? count : std::min(count, rowStart + m_computedColumnCount);
        ranges.append({ rowStart, rowEnd });
        rowStart = rowEnd;
    }
    return ranges;
}

unsigned RenderMultiColumnSet::columnIndexAtOffsetInSet(LayoutUnit offset) const
{
    if (offset < m_lastRow.logicalTopInFlow) {
        for (unsigned rowIndex = m_fullRows.size(); rowIndex--;) {
            auto& row = m_fullRows[rowIndex];
            if (offset >= row.logicalTopInFlow)
                return rowIndex * m_computedColumnCount + ((offset - row.logicalTopInFlow) / row.columnHeight).toUnsigned();
        }
        return 0;
    }

    // Sometimes computedColumnHeight() is 0 here: see https://bugs.webkit.org/show_bug.cgi?id=132884
    if (!computedColumnHeight())
        return firstColumnOfLastRow();

    // Just divide by the column height to determine the correct column.
    return firstColumnOfLastRow() + static_cast<unsigned>(static_cast<float>(offset - m_lastRow.logicalTopInFlow) / computedColumnHeight().toFloat());
}

LayoutUnit RenderMultiColumnSet::columnGap() const
{
    // FIXME: Eventually we will cache the column gap when the widths of columns start varying, but for now we just
    // go to the parent block to get the gap.
    auto& parentBlock = downcast<RenderBlockFlow>(*parent());
    auto& parentBlockGap = parentBlock.style().columnGap();
    if (parentBlockGap.isNormal())
        return LayoutUnit(parentBlock.style().fontDescription().computedSize()); // "1em" is recommended as the normal gap setting. Matches <p> margins.
    return Style::evaluate<LayoutUnit>(parentBlockGap, parentBlock.contentBoxLogicalWidth(), parentBlock.style().usedZoomForLength());
}

unsigned RenderMultiColumnSet::columnCount() const
{
    // We must always return a value of 1 or greater. Column count = 0 is a meaningless situation,
    // and will confuse and cause problems in other parts of the code.
    auto computedColumnHeight = this->computedColumnHeight();
    if (computedColumnHeight <= 0)
        return firstColumnOfLastRow() + 1;

    // Our portion rect determines our column count. We have as many columns as needed to fit all the content.
    auto logicalHeightInColumns = fragmentedFlow()->isHorizontalWritingMode() ? fragmentedFlowPortionRect().height() : fragmentedFlowPortionRect().width();
    if (logicalHeightInColumns <= 0)
        return 1;
    if (!m_fullRows.isEmpty()) {
        if (logicalHeightInColumns <= m_lastRow.logicalTopInFlow)
            return columnIndexAtOffsetInSet(logicalHeightInColumns - LayoutUnit::fromRawValue(1)) + 1;
        logicalHeightInColumns -= m_lastRow.logicalTopInFlow;
    }

    unsigned count = (logicalHeightInColumns / computedColumnHeight).floor();
    // logicalHeightInColumns may be saturated, so detect the remainder manually.
    if (count * computedColumnHeight < logicalHeightInColumns)
        ++count;
    ASSERT(count >= 1);
    return firstColumnOfLastRow() + count;
}

LayoutUnit RenderMultiColumnSet::columnLogicalLeft(unsigned index) const
{
    LayoutUnit colLogicalWidth = computedColumnWidth();
    LayoutUnit colLogicalLeft = borderAndPaddingLogicalLeft();
    LayoutUnit colGap = columnGap();

    bool progressionReversed = multiColumnFlow()->progressionIsReversed();
    bool progressionInline = multiColumnFlow()->progressionIsInline();

    if (progressionInline) {
        index = columnGeometry(index).indexInRow;
        if (writingMode().isLogicalLeftInlineStart() ^ progressionReversed)
            colLogicalLeft += index * (colLogicalWidth + colGap);
        else
            colLogicalLeft += contentBoxLogicalWidth() - colLogicalWidth - index * (colLogicalWidth + colGap);
    }

    return colLogicalLeft;
}

LayoutUnit RenderMultiColumnSet::columnLogicalTop(unsigned index) const
{
    LayoutUnit colLogicalHeight = computedColumnHeight();
    LayoutUnit colLogicalTop = borderAndPaddingBefore();
    LayoutUnit colGap = columnGap();

    bool progressionReversed = multiColumnFlow()->progressionIsReversed();
    bool progressionInline = multiColumnFlow()->progressionIsInline();

    if (!progressionInline) {
        if (!progressionReversed)
            colLogicalTop += index * (colLogicalHeight + colGap);
        else
            colLogicalTop += contentBoxLogicalHeight() - colLogicalHeight - index * (colLogicalHeight + colGap);
    } else
        colLogicalTop += columnGeometry(index).rowLogicalTop;

    return colLogicalTop;
}

LayoutRect RenderMultiColumnSet::columnRectAt(unsigned index) const
{
    LayoutUnit colLogicalWidth = computedColumnWidth();
    LayoutUnit colLogicalHeight = columnGeometry(index).logicalHeight;

    if (isHorizontalWritingMode())
        return LayoutRect(columnLogicalLeft(index), columnLogicalTop(index), colLogicalWidth, colLogicalHeight);
    return LayoutRect(columnLogicalTop(index), columnLogicalLeft(index), colLogicalHeight, colLogicalWidth);
}

enum class BaselineSet : bool { First, Last };

static std::optional<LayoutUnit> baselineInColumn(const RenderBlockFlow&, BaselineSet, LayoutUnit columnStart, LayoutUnit columnEnd);

// The first or last baseline of a child box in the multi-column flow, if it is in the column that lays out columnStart to columnEnd
// of its parent's block axis.
static std::optional<LayoutUnit> baselineOfChildInColumn(const RenderBox& child, const RenderBlockFlow& parent, BaselineSet baselineSet, LayoutUnit columnStart, LayoutUnit columnEnd)
{
    if (child.isLegend() && child.isExcludedFromNormalLayout())
        return { };
    auto childStart = child.logicalTop();
    auto childEnd = childStart + child.logicalHeight();
    // An empty box (e.g. a zero height block with overflowing lines) is in the column it starts in.
    auto overlapsColumn = childStart < columnEnd && (childEnd > columnStart || childStart == columnStart);
    if (!overlapsColumn)
        return { };

    // A block container that is split across columns has its baseline in this column among its own content.
    CheckedPtr childBlockFlow = dynamicDowncast<RenderBlockFlow>(child);
    auto isSplit = childStart < columnStart || childEnd > columnEnd;
    if (isSplit && childBlockFlow && !childBlockFlow->isWritingModeRoot() && !childBlockFlow->hasNonVisibleOverflow() && !childBlockFlow->shouldApplyLayoutContainment() && !childBlockFlow->multiColumnFlow()) {
        if (auto baseline = baselineInColumn(*childBlockFlow, baselineSet, columnStart - childStart, columnEnd - childStart))
            return childStart + *baseline;
        return { };
    }

    // Any other box is in the column it starts in.
    if (childStart < columnStart)
        return { };
    if (baselineSet == BaselineSet::First) {
        if (auto baseline = child.firstLineBaseline())
            return childStart + *baseline;
        return { };
    }
    // CSS Align §9.1: for legacy reasons a block container that is a block-axis scroll container has its last baseline at its block-end margin edge.
    auto isBlockAxisScrollContainer = childBlockFlow && !child.isWritingModeRoot() && (child.isHorizontalWritingMode() ? child.isScrollContainerY() : child.isScrollContainerX());
    if (isBlockAxisScrollContainer)
        return childEnd + child.marginAfter(parent.writingMode());
    if (auto baseline = child.lastLineBaseline())
        return childStart + *baseline;
    return { };
}

// The first or last baseline of the lines of a block that start in the column that lays out columnStart to columnEnd of the
// block's block axis.
static std::optional<LayoutUnit> baselineOfLineInColumn(const RenderBlockFlow& block, BaselineSet baselineSet, LayoutUnit columnStart, LayoutUnit columnEnd)
{
    auto startsInColumn = [&](const InlineIterator::LineBox& lineBox) {
        auto lineStart = LayoutUnit { lineBox.logicalTop() };
        return lineStart >= columnStart && lineStart < columnEnd;
    };
    // RenderMultiColumnFlow hides its own baselines, so ask for those of the plain block here.
    // The baseline of the first (last) line of the block, moved by the distance to the line that is the first (last) in the column.
    // FIXME: Ask the line itself. The two baselines differ from their line tops by the same amount only when the lines are alike.
    if (baselineSet == BaselineSet::First) {
        auto firstLine = InlineIterator::firstLineBoxFor(block);
        for (auto lineBox = firstLine; lineBox; lineBox.traverseNext()) {
            if (!startsInColumn(*lineBox))
                continue;
            if (auto baseline = block.RenderBlockFlow::firstLineBaseline())
                return *baseline + LayoutUnit { lineBox->logicalTop() - firstLine->logicalTop() };
            return { };
        }
        return { };
    }
    auto lastLine = InlineIterator::lastLineBoxFor(block);
    for (auto lineBox = lastLine; lineBox; lineBox.traversePrevious()) {
        if (!startsInColumn(*lineBox))
            continue;
        if (auto baseline = block.RenderBlockFlow::lastLineBaseline())
            return *baseline + LayoutUnit { lineBox->logicalTop() - lastLine->logicalTop() };
        return { };
    }
    return { };
}

// The first or last baseline of the in-flow content of a block in the multi-column flow that is in the column that lays out
// columnStart to columnEnd of the block's block axis.
static std::optional<LayoutUnit> baselineInColumn(const RenderBlockFlow& block, BaselineSet baselineSet, LayoutUnit columnStart, LayoutUnit columnEnd)
{
    if (block.childrenInline())
        return baselineOfLineInColumn(block, baselineSet, columnStart, columnEnd);

    if (baselineSet == BaselineSet::First) {
        for (CheckedPtr child = block.firstInFlowChildBox(); child; child = child->nextInFlowSiblingBox()) {
            if (auto baseline = baselineOfChildInColumn(*child, block, baselineSet, columnStart, columnEnd))
                return baseline;
        }
        return { };
    }
    for (CheckedPtr child = block.lastInFlowChildBox(); child; child = child->previousInFlowSiblingBox()) {
        if (auto baseline = baselineOfChildInColumn(*child, block, baselineSet, columnStart, columnEnd))
            return baseline;
    }
    return { };
}

// CSS Align 9.1: the first baseline of a multi-column container is the block-start-most first baseline of its columns and spanners,
// and its last baseline the block-end-most last baseline. The container gets the spanners' baselines from the spanners and the
// columns' baselines from the column sets.
static std::optional<LayoutUnit> baselineOfColumns(const RenderMultiColumnSet& columnSet, BaselineSet baselineSet)
{
    CheckedPtr multiColumnFlow = columnSet.multiColumnFlow();
    if (!multiColumnFlow)
        return { };

    std::optional<LayoutUnit> result;
    auto columnCount = columnSet.columnCount();
    for (unsigned columnIndex = 0; columnIndex < columnCount; ++columnIndex) {
        // Each column lays out the next part of the multi-column flow, as tall as the column.
        auto column = columnSet.columnGeometry(columnIndex);
        auto columnStart = columnSet.logicalTopInFragmentedFlow() + column.logicalTopInFlow;
        auto columnEnd = columnIndex + 1 < columnCount ? columnStart + column.logicalHeight : columnSet.logicalBottomInFragmentedFlow();
        auto baseline = baselineInColumn(*multiColumnFlow, baselineSet, columnStart, columnEnd);
        if (!baseline)
            continue;
        auto columnRect = columnSet.columnRectAt(columnIndex);
        auto columnBaseline = (columnSet.isHorizontalWritingMode() ? columnRect.y() : columnRect.x()) + *baseline - columnStart;
        if (!result || (baselineSet == BaselineSet::First ? columnBaseline < *result : columnBaseline > *result))
            result = columnBaseline;
    }
    return result;
}

std::optional<LayoutUnit> RenderMultiColumnSet::firstLineBaseline() const
{
    return baselineOfColumns(*this, BaselineSet::First);
}

std::optional<LayoutUnit> RenderMultiColumnSet::lastLineBaseline() const
{
    return baselineOfColumns(*this, BaselineSet::Last);
}

unsigned RenderMultiColumnSet::columnIndexAtOffset(LayoutUnit offset, ColumnIndexCalculationMode mode) const
{
    LayoutRect portionRect(fragmentedFlowPortionRect());

    // Handle the offset being out of range.
    LayoutUnit fragmentedFlowLogicalTop = isHorizontalWritingMode() ? portionRect.y() : portionRect.x();
    if (offset < fragmentedFlowLogicalTop)
        return 0;
    // If we're laying out right now, we cannot constrain against some logical bottom, since it
    // isn't known yet. Otherwise, just return the last column if we're past the logical bottom.
    if (mode == ClampToExistingColumns) {
        LayoutUnit fragmentedFlowLogicalBottom = isHorizontalWritingMode() ? portionRect.maxY() : portionRect.maxX();
        if (offset >= fragmentedFlowLogicalBottom)
            return columnCount() - 1;
    }

    return columnIndexAtOffsetInSet(offset - fragmentedFlowLogicalTop);
}

std::pair<unsigned, unsigned> RenderMultiColumnSet::firstAndLastColumnsFromOffsets(LayoutUnit topOffset, LayoutUnit bottomOffset) const
{
    auto portionRect = fragmentedFlowPortionRect();

    // Handle the offset being out of range.
    auto fragmentedFlowLogicalTop = isHorizontalWritingMode() ? portionRect.y() : portionRect.x();
    auto fragmentedFlowLogicalBottom = isHorizontalWritingMode() ? portionRect.maxY() : portionRect.maxX();

    auto computeColumnIndex = [&](LayoutUnit offset, bool isBottom) -> unsigned {
        if (offset < fragmentedFlowLogicalTop)
            return 0;

        if (offset >= fragmentedFlowLogicalBottom)
            return columnCount() - 1;

        auto offsetInSet = offset - fragmentedFlowLogicalTop;
        auto columnIndex = columnIndexAtOffsetInSet(offsetInSet);
        auto isAtTopOfColumn = columnGeometry(columnIndex).logicalTopInFlow == offsetInSet;
        if (isBottom && isAtTopOfColumn && bottomOffset > topOffset && columnIndex > 0)
            return columnIndex - 1;
        return columnIndex;
    };

    return { computeColumnIndex(topOffset, false), computeColumnIndex(bottomOffset, true) };
}

LayoutRect RenderMultiColumnSet::fragmentedFlowPortionRectAt(unsigned index) const
{
    LayoutRect portionRect = fragmentedFlowPortionRect();
    auto column = columnGeometry(index);
    if (isHorizontalWritingMode())
        return { portionRect.x(), portionRect.y() + column.logicalTopInFlow, portionRect.width(), column.logicalHeight };
    return { portionRect.x() + column.logicalTopInFlow, portionRect.y(), column.logicalHeight, portionRect.height() };
}

LayoutRect RenderMultiColumnSet::fragmentedFlowPortionOverflowRect(const LayoutRect& portionRect, unsigned index, unsigned colCount, LayoutUnit colGap) const
{
    // This function determines the portion of the flow thread that paints for the column. Along the inline axis, columns are
    // unclipped at outside edges (i.e., the first and last column in the set), and they clip to half the column
    // gap along interior edges.
    //
    // In the block direction, we will not clip overflow out of the top of the first column, or out of the bottom of
    // the last column. This applies only to the true first column and last column across all column sets.
    //
    // FIXME: Eventually we will know overflow on a per-column basis, but we can't do this until we have a painting
    // mode that understands not to paint contents from a previous column in the overflow area of a following column.
    // This problem applies to fragments and pages as well and is not unique to columns.

    bool progressionReversed = multiColumnFlow()->progressionIsReversed();

    bool isFirstColumn = !index;
    bool isLastColumn = index == colCount - 1;
    bool isLeftmostColumn = writingMode().isLogicalLeftInlineStart() ^ progressionReversed ? isFirstColumn : isLastColumn;
    bool isRightmostColumn = writingMode().isLogicalLeftInlineStart() ^ progressionReversed ? isLastColumn : isFirstColumn;

    // Calculate the overflow rectangle, based on the flow thread's, clipped at column logical
    // top/bottom unless it's the first/last column.
    LayoutRect overflowRect = overflowRectForFragmentedFlowPortion(portionRect, isFirstColumn && isFirstFragment(), isLastColumn && isLastFragment());

    // For RenderViews only (i.e., Apple Books), avoid overflowing into neighboring columns, by clipping in the middle of adjacent column gaps. Also make sure that we avoid rounding errors.
    if (&view() == parent()) {
        if (isHorizontalWritingMode()) {
            if (!isLeftmostColumn)
                overflowRect.shiftXEdgeTo(portionRect.x() - colGap / 2);
            if (!isRightmostColumn)
                overflowRect.shiftMaxXEdgeTo(portionRect.maxX() + colGap - colGap / 2);
        } else {
            if (!isLeftmostColumn)
                overflowRect.shiftYEdgeTo(portionRect.y() - colGap / 2);
            if (!isRightmostColumn)
                overflowRect.shiftMaxYEdgeTo(portionRect.maxY() + colGap - colGap / 2);
        }
    }
    return overflowRect;
}

void RenderMultiColumnSet::repaintFragmentedFlowContent(const LayoutRect& repaintRect) const
{
    // Figure out the start and end columns and only check within that range so that we don't walk the
    // entire column set. Put the repaint rect into flow thread coordinates by flipping it first.
    LayoutRect fragmentedFlowRepaintRect(repaintRect);
    fragmentedFlow()->flipForWritingMode(fragmentedFlowRepaintRect);
    
    // Now we can compare this rect with the flow thread portions owned by each column. First let's
    // just see if the repaint rect intersects our flow thread portion at all.
    LayoutRect clippedRect(fragmentedFlowRepaintRect);
    clippedRect.intersect(RenderFragmentContainer::fragmentedFlowPortionOverflowRect());
    if (clippedRect.isEmpty())
        return;
    
    // Now we know we intersect at least one column. Let's figure out the logical top and logical
    // bottom of the area we're repainting.
    LayoutUnit repaintLogicalTop = isHorizontalWritingMode() ? fragmentedFlowRepaintRect.y() : fragmentedFlowRepaintRect.x();
    LayoutUnit repaintLogicalBottom = (isHorizontalWritingMode() ? fragmentedFlowRepaintRect.maxY() : fragmentedFlowRepaintRect.maxX()) - 1;
    
    // FIXME: this should use firstAndLastColumnsFromOffsets.
    unsigned startColumn = columnIndexAtOffset(repaintLogicalTop);
    unsigned endColumn = columnIndexAtOffset(repaintLogicalBottom);
    
    LayoutUnit colGap = columnGap();
    unsigned colCount = columnCount();
    for (unsigned i = startColumn; i <= endColumn; i++) {
        LayoutRect colRect = columnRectAt(i);
        
        // Get the portion of the flow thread that corresponds to this column.
        LayoutRect fragmentedFlowPortion = fragmentedFlowPortionRectAt(i);

        // Now get the overflow rect that corresponds to the column.
        LayoutRect fragmentedFlowOverflowPortion = fragmentedFlowPortionOverflowRect(fragmentedFlowPortion, i, colCount, colGap);

        // Do a repaint for this specific column.
        flipForWritingMode(colRect);
        repaintFragmentedFlowContentRectangle(repaintRect, fragmentedFlowPortion, colRect.location(), &fragmentedFlowOverflowPortion);
    }
}

Vector<LayoutRect> RenderMultiColumnSet::fragmentRectsForFlowContentRect(const LayoutRect& rect) const
{
    auto fragmentedFlowRect = rect;
    fragmentedFlow()->flipForWritingMode(fragmentedFlowRect);

    auto logicalTop = isHorizontalWritingMode() ? fragmentedFlowRect.y() : fragmentedFlowRect.x();
    auto logicalBottom = isHorizontalWritingMode() ? fragmentedFlowRect.maxY() : fragmentedFlowRect.maxX();

    auto startAndEndColumns = firstAndLastColumnsFromOffsets(logicalTop, logicalBottom);

    Vector<LayoutRect> perColumnRects;
    
    LayoutUnit colGap = columnGap();
    unsigned colCount = columnCount();
    for (unsigned i = startAndEndColumns.first; i <= startAndEndColumns.second; i++) {
        auto colRect = columnRectAt(i);
        flipForWritingMode(colRect);
        
        auto fragmentedFlowPortion = fragmentedFlowPortionRectAt(i);
        auto fragmentedFlowOverflowPortion = fragmentedFlowPortionOverflowRect(fragmentedFlowPortion, i, colCount, colGap);

        auto rectInColumn = fragmentedFlowContentRectangle(rect, fragmentedFlowPortion, colRect.location(), &fragmentedFlowOverflowPortion);
        flipForWritingMode(rectInColumn);
        perColumnRects.append(rectInColumn);
    }

    return perColumnRects;
}

bool RenderMultiColumnSet::contentRectSpansFragments(const LayoutRect& rect) const
{
    auto fragmentedFlowRect = rect;
    fragmentedFlow()->flipForWritingMode(fragmentedFlowRect);

    auto logicalTop = isHorizontalWritingMode() ? fragmentedFlowRect.y() : fragmentedFlowRect.x();
    auto logicalBottom = isHorizontalWritingMode() ? fragmentedFlowRect.maxY() : fragmentedFlowRect.maxX();

    auto startAndEndColumns = firstAndLastColumnsFromOffsets(logicalTop, logicalBottom);
    return startAndEndColumns.first != startAndEndColumns.second;
}

LayoutUnit RenderMultiColumnSet::initialBlockOffsetForPainting() const
{
    bool progressionReversed = multiColumnFlow()->progressionIsReversed();
    bool progressionIsInline = multiColumnFlow()->progressionIsInline();
    
    LayoutUnit result;
    if (!progressionIsInline && progressionReversed) {
        LayoutRect colRect = columnRectAt(0);
        result = isHorizontalWritingMode() ? colRect.y() : colRect.x();
    }
    return result;
}

void RenderMultiColumnSet::collectLayerFragments(LayerFragments& fragments, const LayoutRect& layerBoundingBox, const LayoutRect& dirtyRect) const
{
    static constexpr size_t maximumNumberOfFragments = 2500000;
    // Let's start by introducing the different coordinate systems involved here. They are different
    // in how they deal with writing modes and columns. RenderLayer rectangles tend to be more
    // physical than the rectangles used in RenderObject & co.
    //
    // The two rectangles passed to this method are physical, except that we pretend that there's
    // only one long column (that's the flow thread). They are relative to the top left corner of
    // the flow thread. All rectangles being compared to the dirty rect also need to be in this
    // coordinate system.
    //
    // Then there's the output from this method - the stuff we put into the list of fragments. The
    // translationOffset point is the actual physical translation required to get from a location in
    // the flow thread to a location in some column. The paginationClip rectangle is in the same
    // coordinate system as the two rectangles passed to this method (i.e. physical, in flow thread
    // coordinates, pretending that there's only one long column).
    //
    // All other rectangles in this method are slightly less physical, when it comes to how they are
    // used with different writing modes, but they aren't really logical either. They are just like
    // RenderBox::borderBoxRectInContainer(). More precisely, the sizes are physical, and the inline direction
    // coordinate is too, but the block direction coordinate is always "logical top". These
    // rectangles also pretend that there's only one long column, i.e. they are for the flow thread.
    //
    // To sum up: input and output from this method are "physical" RenderLayer-style rectangles and
    // points, while inside this method we mostly use the RenderObject-style rectangles (with the
    // block direction coordinate always being logical top).

    // Put the layer bounds into flow thread-local coordinates by flipping it first. Since we're in
    // a renderer, most rectangles are represented this way.
    LayoutRect layerBoundsInFragmentedFlow(layerBoundingBox);
    fragmentedFlow()->flipForWritingMode(layerBoundsInFragmentedFlow);

    // Now we can compare with the flow thread portions owned by each column. First let's
    // see if the rect intersects our flow thread portion at all.
    LayoutRect clippedRect(layerBoundsInFragmentedFlow);
    clippedRect.intersect(RenderFragmentContainer::fragmentedFlowPortionOverflowRect());
    if (clippedRect.isEmpty())
        return;
    
    // Now we know we intersect at least one column. Let's figure out the logical top and logical
    // bottom of the area we're checking.
    LayoutUnit layerLogicalTop = isHorizontalWritingMode() ? layerBoundsInFragmentedFlow.y() : layerBoundsInFragmentedFlow.x();
    LayoutUnit layerLogicalBottom = (isHorizontalWritingMode() ? layerBoundsInFragmentedFlow.maxY() : layerBoundsInFragmentedFlow.maxX()) - 1;
    
    // Figure out the start and end columns and only check within that range so that we don't walk the
    // entire column set.
    // FIXME: this should use firstAndLastColumnsFromOffsets.
    unsigned startColumn = columnIndexAtOffset(layerLogicalTop);
    unsigned endColumn = columnIndexAtOffset(layerLogicalBottom);
    
    LayoutUnit colLogicalWidth = computedColumnWidth();
    LayoutUnit colGap = columnGap();
    unsigned colCount = columnCount();

    bool progressionReversed = multiColumnFlow()->progressionIsReversed();
    bool progressionIsInline = multiColumnFlow()->progressionIsInline();

    LayoutUnit initialBlockOffset = initialBlockOffsetForPainting();
    
    for (unsigned i = startColumn; i <= endColumn; i++) {
        // Get the portion of the flow thread that corresponds to this column.
        LayoutRect fragmentedFlowPortion = fragmentedFlowPortionRectAt(i);
        
        // Now get the overflow rect that corresponds to the column.
        LayoutRect fragmentedFlowOverflowPortion = fragmentedFlowPortionOverflowRect(fragmentedFlowPortion, i, colCount, colGap);

        // In order to create a fragment we must intersect the portion painted by this column.
        LayoutRect clippedRect(layerBoundsInFragmentedFlow);
        clippedRect.intersect(fragmentedFlowOverflowPortion);
        if (clippedRect.isEmpty())
            continue;
        
        // We also need to intersect the dirty rect. We have to apply a translation and shift based off
        // our column index.
        LayoutSize translationOffset;
        auto column = columnGeometry(i);
        LayoutUnit inlineOffset = progressionIsInline ? column.indexInRow * (colLogicalWidth + colGap) : 0_lu;
        
        bool isLogicalLeftInlineStart = writingMode().isLogicalLeftInlineStart() ^ progressionReversed;
        if (!isLogicalLeftInlineStart) {
            inlineOffset = -inlineOffset;
            if (progressionReversed)
                inlineOffset += contentBoxLogicalWidth() - colLogicalWidth;
        }
        translationOffset.setWidth(inlineOffset);

        LayoutUnit blockOffset = initialBlockOffset + logicalTop() - fragmentedFlow()->logicalTop() + (isHorizontalWritingMode() ? -fragmentedFlowPortion.y() : -fragmentedFlowPortion.x());
        if (!progressionIsInline) {
            if (!progressionReversed)
                blockOffset = i * colGap;
            else
                blockOffset -= i * (computedColumnHeight() + colGap);
        } else
            blockOffset += column.rowLogicalTop;
        if (style().writingMode().isBlockFlipped())
            blockOffset = -blockOffset;
        translationOffset.setHeight(blockOffset);
        if (!isHorizontalWritingMode())
            translationOffset = translationOffset.transposedSize();
        
        // Shift the dirty rect to be in flow thread coordinates with this translation applied.
        LayoutRect translatedDirtyRect(dirtyRect);
        translatedDirtyRect.move(-translationOffset);
        
        // See if we intersect the dirty rect.
        clippedRect = layerBoundingBox;
        clippedRect.intersect(translatedDirtyRect);
        if (clippedRect.isEmpty())
            continue;
        
        // Something does need to paint in this column. Make a fragment now and supply the physical translation
        // offset and the clip rect for the column with that offset applied.
        LayerFragment fragment;
        fragment.paginationOffset = translationOffset;

        LayoutRect flippedFragmentedFlowOverflowPortion(fragmentedFlowOverflowPortion);
        // Flip it into more a physical (RenderLayer-style) rectangle.
        fragmentedFlow()->flipForWritingMode(flippedFragmentedFlowOverflowPortion);
        fragment.paginationClip = flippedFragmentedFlowOverflowPortion;
        if (fragments.size() < maximumNumberOfFragments)
            fragments.append(fragment);
        else
            break;
    }
}

LayoutPoint RenderMultiColumnSet::columnTranslationForOffset(const LayoutUnit& offset) const
{
    unsigned startColumn = columnIndexAtOffset(offset);
    
    LayoutUnit colGap = columnGap();
    
    LayoutRect fragmentedFlowPortion = fragmentedFlowPortionRectAt(startColumn);
    LayoutPoint translationOffset;
    
    bool progressionReversed = multiColumnFlow()->progressionIsReversed();
    bool progressionIsInline = multiColumnFlow()->progressionIsInline();

    LayoutUnit initialBlockOffset = initialBlockOffsetForPainting();
    
    translationOffset.setX(columnLogicalLeft(startColumn));

    LayoutUnit blockOffset = initialBlockOffset - (isHorizontalWritingMode() ? fragmentedFlowPortion.y() : fragmentedFlowPortion.x());
    if (!progressionIsInline) {
        if (!progressionReversed)
            blockOffset = startColumn * colGap;
        else
            blockOffset -= startColumn * (computedColumnHeight() + colGap);
    } else
        blockOffset += columnGeometry(startColumn).rowLogicalTop;
    if (style().writingMode().isBlockFlipped())
        blockOffset = -blockOffset;
    translationOffset.setY(blockOffset);
    
    if (!isHorizontalWritingMode())
        translationOffset = translationOffset.transposedPoint();
    
    return translationOffset;
}

LayoutPoint RenderMultiColumnSet::logicalPositionInMultiColumnBlock(LayoutPoint positionInFlow) const
{
    auto columnIndex = columnIndexAtOffset(positionInFlow.y());
    auto offsetInColumn = positionInFlow.y() - logicalTopOfFragmentedFlowContentRect(fragmentedFlowPortionRectAt(columnIndex));
    return { logicalLeft() + columnLogicalLeft(columnIndex) + positionInFlow.x(), logicalTop() + columnLogicalTop(columnIndex) + offsetInColumn };
}

PositionWithAffinity RenderMultiColumnSet::positionForPoint(const LayoutPoint& logicalPoint, HitTestSource source, const RenderFragmentContainer*)
{
    return multiColumnFlow()->positionForPoint(translateFragmentPointToFragmentedFlow(logicalPoint, ClampHitTestTranslationToColumns), source, this);
}

LayoutPoint RenderMultiColumnSet::translateFragmentPointToFragmentedFlow(const LayoutPoint & logicalPoint, ColumnHitTestTranslationMode clampMode) const
{
    // Determine which columns we intersect.
    LayoutUnit colGap = columnGap();
    LayoutUnit halfColGap = colGap / 2;

    bool progressionIsInline = multiColumnFlow()->progressionIsInline();

    LayoutPoint point = logicalPoint;

    // With more than one row, only look at the columns of the row that the point is in, or of the closest one.
    std::pair<unsigned, unsigned> columnRange { 0, columnCount() };
    if (hasRows()) {
        auto pointLogicalTop = (isHorizontalWritingMode() ? point.y() : point.x()) - borderAndPaddingBefore();
        for (auto rowRange : columnRangesOfRows()) {
            if (rowRange.first && pointLogicalTop < columnGeometry(rowRange.first).rowLogicalTop)
                break;
            columnRange = rowRange;
        }
    }

    for (unsigned i = columnRange.first; i < columnRange.second; i++) {
        // Add in half the column gap to the left and right of the rect.
        LayoutRect colRect = columnRectAt(i);
        if (isHorizontalWritingMode() == progressionIsInline) {
            LayoutRect gapAndColumnRect(colRect.x() - halfColGap, colRect.y(), colRect.width() + colGap, colRect.height());
            if (point.x() >= gapAndColumnRect.x() && point.x() < gapAndColumnRect.maxX()) {
                if (clampMode == ClampHitTestTranslationToColumns) {
                    if (progressionIsInline) {
                        // FIXME: The clamping that follows is not completely right for right-to-left
                        // content.
                        // Clamp everything above the column to its top left.
                        if (point.y() < gapAndColumnRect.y())
                            point = gapAndColumnRect.location();
                        // Clamp everything below the column to the next column's top left. If there is
                        // no next column, this still maps to just after this column.
                        else if (point.y() >= gapAndColumnRect.maxY()) {
                            point = gapAndColumnRect.location();
                            point.move(0_lu, gapAndColumnRect.height());
                        }
                    } else {
                        if (point.x() < colRect.x())
                            point.setX(colRect.x());
                        else if (point.x() >= colRect.maxX())
                            point.setX(colRect.maxX() - 1);
                    }
                }
                
                LayoutSize offsetInColumn = point - colRect.location();
                LayoutRect fragmentedFlowPortion = fragmentedFlowPortionRectAt(i);
                
                return fragmentedFlowPortion.location() + offsetInColumn;
            }
        } else {
            LayoutRect gapAndColumnRect(colRect.x(), colRect.y() - halfColGap, colRect.width(), colRect.height() + colGap);
            if (point.y() >= gapAndColumnRect.y() && point.y() < gapAndColumnRect.maxY()) {
                if (clampMode == ClampHitTestTranslationToColumns) {
                    if (progressionIsInline) {
                        // FIXME: The clamping that follows is not completely right for right-to-left
                        // content.
                        // Clamp everything above the column to its top left.
                        if (point.x() < gapAndColumnRect.x())
                            point = gapAndColumnRect.location();
                        // Clamp everything below the column to the next column's top left. If there is
                        // no next column, this still maps to just after this column.
                        else if (point.x() >= gapAndColumnRect.maxX()) {
                            point = gapAndColumnRect.location();
                            point.move(gapAndColumnRect.width(), 0_lu);
                        }
                    } else {
                        if (point.y() < colRect.y())
                            point.setY(colRect.y());
                        else if (point.y() >= colRect.maxY())
                            point.setY(colRect.maxY() - 1);
                    }
                }
                
                LayoutSize offsetInColumn = point - colRect.location();
                LayoutRect fragmentedFlowPortion = fragmentedFlowPortionRectAt(i);
                return fragmentedFlowPortion.location() + offsetInColumn;
            }
        }
    }

    return logicalPoint;
}

Node* RenderMultiColumnSet::nodeForHitTest() const
{
    return document().documentElement();
}

void RenderMultiColumnSet::updateHitTestResult(HitTestResult& result, const LayoutPoint& point) const
{
    if (result.innerNode() || !parent()->isRenderView())
        return;
    
    // Note this does not work with column spans, but once we implement RenderPageSet, we can move this code
    // over there instead (and spans of course won't be allowed on pages).
    if (RefPtr node = nodeForHitTest()) {
        result.setInnerNode(node.get());
        if (!result.innerNonSharedNode())
            result.setInnerNonSharedNode(node.get());
        LayoutPoint adjustedPoint = translateFragmentPointToFragmentedFlow(point);
        view().offsetForContents(adjustedPoint);
        result.setLocalPoint(adjustedPoint);
    }
}

ASCIILiteral RenderMultiColumnSet::renderName() const
{    
    return "RenderMultiColumnSet"_s;
}

}
