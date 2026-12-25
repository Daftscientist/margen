/*
 * Copyright (C) 2012 Apple Inc. All rights reserved.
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

#pragma once

#include "LayerFragment.h"
#include "RenderFragmentContainerSet.h"
#include "RenderMultiColumnFlow.h"
#include <wtf/Vector.h>

namespace WebCore {

// RenderMultiColumnSet represents a set of columns that all have the same width and height. By combining runs of same-size columns into a single
// object, we significantly reduce the number of unique RenderObjects required to represent columns.
//
// A simple multi-column block will have exactly one RenderMultiColumnSet child. A simple paginated multi-column block will have three
// RenderMultiColumnSet children: one for the content at the bottom of the first page (whose columns will have a shorter height), one
// for the 2nd to n-1 pages, and then one last column set that will hold the shorter columns on the final page (that may have to be balanced
// as well).
//
// Column spans result in the creation of new column sets as well, since a spanning fragment has to be placed in between the column sets that
// come before and after the span.
//
// A column set usually has one row of columns. When the multi-column container is itself inside a column of another one, the
// columns cannot be taller than what is left of that enclosing column. The content that does not fit continues in another row of
// columns, at the top of the next enclosing column. With column-height and column-wrap the author asks for rows (css-multicol-2).
class RenderMultiColumnSet final : public RenderFragmentContainerSet {
    WTF_MAKE_TZONE_ALLOCATED(RenderMultiColumnSet);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderMultiColumnSet);
public:
    RenderMultiColumnSet(RenderFragmentedFlow&, Style::ComputedStyle&&);
    virtual ~RenderMultiColumnSet();

    RenderBlockFlow* multiColumnBlockFlow() const { return downcast<RenderBlockFlow>(parent()); }
    RenderMultiColumnFlow* multiColumnFlow() const { return downcast<RenderMultiColumnFlow>(fragmentedFlow()); }

    RenderMultiColumnSet* nextSiblingMultiColumnSet() const;
    RenderMultiColumnSet* previousSiblingMultiColumnSet() const;

    // Return the first object in the flow thread that's rendered inside this set.
    RenderObject* firstRendererInFragmentedFlow() const;
    // Return the last object in the flow thread that's rendered inside this set.
    RenderObject* lastRendererInFragmentedFlow() const;

    // Return true if the specified renderer (descendant of the flow thread) is inside this column set.
    bool containsRendererInFragmentedFlow(const RenderObject&) const;

    void NODELETE setLogicalTopInFragmentedFlow(LayoutUnit);
    LayoutUnit logicalTopInFragmentedFlow() const { return isHorizontalWritingMode() ? fragmentedFlowPortionRect().y() : fragmentedFlowPortionRect().x(); }
    void setLogicalBottomInFragmentedFlow(LayoutUnit);
    LayoutUnit logicalBottomInFragmentedFlow() const { return isHorizontalWritingMode() ? fragmentedFlowPortionRect().maxY() : fragmentedFlowPortionRect().maxX(); }
    LayoutUnit logicalHeightInFragmentedFlow() const { return isHorizontalWritingMode() ? fragmentedFlowPortionRect().height() : fragmentedFlowPortionRect().width(); }

    unsigned computedColumnCount() const { return m_computedColumnCount; }
    LayoutUnit computedColumnWidth() const { return m_computedColumnWidth; }
    LayoutUnit computedColumnHeight() const { return m_computedColumnHeight; }
    bool columnHeightComputed() const { return m_columnHeightComputed; }

    void setComputedColumnWidthAndCount(LayoutUnit width, unsigned count)
    {
        m_computedColumnWidth = width;
        m_computedColumnCount = count;
    }

    LayoutUnit heightAdjustedForSetOffset(LayoutUnit height) const;

    void updateMinimumColumnHeight(LayoutUnit offsetInFragmentedFlow, LayoutUnit height)
    {
        m_minimumColumnHeight = std::max(height, m_minimumColumnHeight);
        if (offsetInFragmentedFlow == logicalTopOfLastRowInFragmentedFlow())
            m_minimumHeightAtTopOfLastRow = std::max(height, m_minimumHeightAtTopOfLastRow);
    }
    LayoutUnit minimumColumnHeight() const { return m_minimumColumnHeight; }

    void updateSpaceShortageForSizeContainment(LayoutUnit shortage)
    {
        if (m_spaceShortageForSizeContainment <= 0) {
            m_spaceShortageForSizeContainment = shortage;
            return;
        }
        m_spaceShortageForSizeContainment = std::min(shortage, m_spaceShortageForSizeContainment);
    }

    unsigned forcedBreaksCount() const { return m_contentRuns.size(); }
    void clearForcedBreaks();
    void addForcedBreak(LayoutUnit offsetFromFirstPage);

    // (Re-)calculate the column height. This is first and foremost needed by sets that are to
    // balance the column height, but even when it isn't to be balanced, this is necessary if the
    // multicol container's height is constrained. If |initial| is set, and we are to balance, guess
    // an initial column height; otherwise, stretch the column height a tad. Return true if column
    // height changed and another layout pass is required.
    bool recalculateColumnHeight(bool initial);

    // Record space shortage (the amount of space that would have been enough to prevent some
    // element from being moved to the next column) at a column break. The smallest amount of space
    // shortage we find is the amount with which we will stretch the column height, if it turns out
    // after layout that the columns weren't tall enough.
    void NODELETE recordSpaceShortage(LayoutUnit offsetInFragmentedFlow, LayoutUnit spaceShortage);

    void updateLogicalWidth() override;

    void prepareForLayout(bool initial);
    // Begin laying out content for this column set. This happens at the beginning of flow thread
    // layout, and when advancing from a previous column set or spanner to this one.
    void beginFlow(RenderBlock* container);
    // Finish laying out content for this column set. This happens at end of flow thread layout, and
    // when advancing to the next column set or spanner.
    void endFlow(RenderBlock* container, LayoutUnit bottomInContainer);
    // Has this set been flowed in this layout pass?
    bool hasBeenFlowed() const { return logicalBottomInFragmentedFlow() != RenderFragmentedFlow::maxLogicalHeight(); }

    bool requiresBalancing() const;

    std::optional<LayoutUnit> firstLineBaseline() const override;
    std::optional<LayoutUnit> lastLineBaseline() const override;

    LayoutPoint columnTranslationForOffset(const LayoutUnit&) const;

    // Map a logical position in the multi-column flow to the logical position of its column in the multi-column container.
    LayoutPoint logicalPositionInMultiColumnBlock(LayoutPoint positionInFlow) const;
    
    void paintColumnRules(PaintInfo&, const LayoutPoint& paintOffset) override;

    enum ColumnHitTestTranslationMode {
        ClampHitTestTranslationToColumns,
        DoNotClampHitTestTranslationToColumns
    };
    LayoutPoint translateFragmentPointToFragmentedFlow(const LayoutPoint & logicalPoint, ColumnHitTestTranslationMode = DoNotClampHitTestTranslationToColumns) const;

    void updateHitTestResult(HitTestResult&, const LayoutPoint&) const override;
    
    LayoutRect columnRectAt(unsigned index) const;
    unsigned NODELETE columnCount() const;

    LayoutUnit columnGap() const;

    // The gap between two rows that column-height and column-wrap ask for, with offsets from the top of this set. There is none
    // where rows follow each other because of the enclosing columns.
    struct RowGap {
        LayoutUnit logicalTop;
        LayoutUnit logicalBottom;
        bool coincidesWithBreak { false }; // An enclosing column ends in it.
    };
    // Looks between the end of a row (or spanner) and the start of the next one.
    std::optional<RowGap> rowGapBetween(LayoutUnit logicalBottomOfRow, LayoutUnit logicalTopOfNextRow) const;

    // Whether the space in the enclosing columns is different from what the rows of columns were made for. Only
    // meaningful while the multi-column container is being laid out.
    bool enclosingColumnsChanged() const { return m_enclosingColumns != currentEnclosingColumns(); }

    // Where a column spanner goes that would start at a position in the multi-column container, when that has rows of a certain
    // height: like the columns, it cannot be in a gap between rows, and it does not cross one if it can fit in a row.
    LayoutUnit logicalTopForSpannerInRows(LayoutUnit logicalTop, LayoutUnit logicalHeight) const;

    bool hasRows() const { return !m_fullRows.isEmpty() || m_repeatsLastRow; }

    // The space that a box that cannot be split gets at the top of the column at an offset in the flow. It is more than the height of
    // the column when the box can overflow it without reaching the end of the enclosing column.
    LayoutUnit heightForUnsplittableContentAtOffset(LayoutUnit) const;
    // The most space that such a box gets in this column or a later one.
    LayoutUnit maxHeightForUnsplittableContentFromOffset(LayoutUnit) const;

    // Where a column is.
    struct ColumnGeometry {
        unsigned indexInRow { 0 };
        LayoutUnit rowLogicalTop; // From the top of the set.
        LayoutUnit logicalTopInFlow; // From the top of the part of the multi-column flow that this set lays out.
        LayoutUnit logicalHeight;
    };
    ColumnGeometry columnGeometry(unsigned index) const;
    // The rules between the columns of the last row are at least as tall as the row.
    LayoutUnit logicalHeightOfLastColumnRules() const;
    // The rows from top to bottom, as the range of columns in each.
    Vector<std::pair<unsigned, unsigned>> columnRangesOfRows() const;

private:
    void addOverflowFromInFlowChildren(OptionSet<ComputeOverflowOptions> = { }) override;

    void layout() override;

    Node* nodeForHitTest() const override;

    LogicalExtentComputedValues computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const override;

    void paintObject(PaintInfo&, const LayoutPoint&) override { }

    LayoutUnit pageLogicalWidth() const override { return m_computedColumnWidth; }
    LayoutUnit pageLogicalHeight() const override { return m_computedColumnHeight; }
    LayoutUnit pageLogicalHeightForOffset(LayoutUnit) const override;
    bool hasUniformPageLogicalHeight() const override;

    LayoutUnit pageLogicalTopForOffset(LayoutUnit offset) const override;

    LayoutUnit logicalHeightOfAllFragmentedFlowContent() const override { return logicalHeightInFragmentedFlow(); }

    void repaintFragmentedFlowContent(const LayoutRect& repaintRect) const override;

    void collectLayerFragments(LayerFragments&, const LayoutRect& layerBoundingBox, const LayoutRect& dirtyRect) const override;

    Vector<LayoutRect> fragmentRectsForFlowContentRect(const LayoutRect&) const final;
    bool contentRectSpansFragments(const LayoutRect&) const final;

    PositionWithAffinity positionForPoint(const LayoutPoint&, HitTestSource, const RenderFragmentContainer*) override;

    ASCIILiteral renderName() const override;

    LayoutUnit calculateMaxColumnHeight() const;
    // The max-height of the multi-column container as a content height, when it is definite.
    std::optional<LayoutUnit> definiteMaxHeightOfContainer() const;
    // The height that `column-fill: auto` fills each column to: the height of the container, or its max-height
    // when the height depends on the content. Zero when neither is definite; the columns are balanced then.
    LayoutUnit columnHeightToFill() const;
    // Whether the columns are filled up to the max-height of the container, because its height depends on the content.
    bool fillsMaxHeightOfContainer() const;
    // Such a container is only as tall as its tallest column. After a layout pass with columns of the full height, this makes
    // the columns as short as their content allows.
    void shortenColumnsToTallestColumn();

    LayoutUnit columnLogicalLeft(unsigned) const;
    LayoutUnit columnLogicalTop(unsigned) const;

    LayoutRect NODELETE fragmentedFlowPortionRectAt(unsigned index) const;
    LayoutRect fragmentedFlowPortionOverflowRect(const LayoutRect& fragmentedFlowPortion, unsigned index, unsigned colCount, LayoutUnit colGap) const;

    LayoutUnit initialBlockOffsetForPainting() const;

    enum ColumnIndexCalculationMode {
        ClampToExistingColumns, // Stay within the range of already existing columns.
        AssumeNewColumns // Allow column indices outside the range of already existing columns.
    };
    unsigned NODELETE columnIndexAtOffset(LayoutUnit, ColumnIndexCalculationMode = ClampToExistingColumns) const;

    std::pair<unsigned, unsigned> firstAndLastColumnsFromOffsets(LayoutUnit topOffset, LayoutUnit bottomOffset) const;

    void NODELETE setAndConstrainColumnHeight(LayoutUnit);

    // The columns of an enclosing multi-column container, as seen from the top of this set.
    struct EnclosingColumns {
        LayoutUnit logicalTopInFlow; // The top of this set in the flow of the enclosing multi-column container.
        LayoutUnit remainingHeight; // What is left there of the enclosing column.
        LayoutUnit columnHeight;

        bool operator==(const EnclosingColumns&) const = default;
    };
    std::optional<EnclosingColumns> currentEnclosingColumns() const;

    // The rows that column-height and column-wrap ask for. Their positions depend on the multi-column container and the columns that
    // enclose it, not on the content, and what comes before and after a spanner can share a row.
    struct WrappingRows {
        std::optional<LayoutUnit> columnHeight; // Without a value, only forced breaks start a new row.
        LayoutUnit gap;
        LayoutUnit logicalTop; // The top of this set in the content box of the multi-column container.

        bool operator==(const WrappingRows&) const = default;
    };
    std::optional<WrappingRows> wrappingRows() const;
    // One of these rows, with offsets from the top of this set.
    struct WrappingRow {
        LayoutUnit logicalTop;
        LayoutUnit logicalTopOfNextRow;
    };
    // The row that an offset from the top of this set is in, or that it comes after when it is between two rows. For rows with a height.
    WrappingRow wrappingRowAt(const WrappingRows&, const std::optional<EnclosingColumns>&, LayoutUnit offset) const;
    // The value of column-height, unless it is auto.
    std::optional<LayoutUnit> specifiedColumnHeight() const;
    // The top of this set as the boxes before it are now. They can still have changed since its rows were worked out.
    LayoutUnit logicalTopAfterPreviousBox() const;
    bool hasRowLimits() const { return m_enclosingColumns || m_wrappingRows; }
    void updateRowLimits(bool initial);
    // How tall a row can be that starts at an offset from the top of this set.
    LayoutUnit remainingHeightForRow(LayoutUnit offset) const;
    // Where a row can start, at or after an offset from the top of this set.
    LayoutUnit logicalTopOfRowFrom(LayoutUnit offset) const;
    // Whether columns that do not need to be balanced are as tall as their row can be, since nothing else limits their height.
    bool fillsRows() const;
    void createRowsToFill();
    void startNewRow();
    LayoutUnit maxHeightOfLastRow() const;
    LayoutUnit logicalTopOfLastRowInFragmentedFlow() const { return logicalTopInFragmentedFlow() + m_lastRow.logicalTopInFlow; }
    unsigned firstColumnOfLastRow() const { return m_fullRows.size() * m_computedColumnCount; }
    // The index of the column that lays out an offset from the top of the part of the flow that this set lays out.
    unsigned columnIndexAtOffsetInSet(LayoutUnit) const;

    // Return the index of the content run with the currently tallest columns, taking all implicit
    // breaks assumed so far into account.
    unsigned findRunWithTallestColumns() const;

    // Given the current list of content runs, make assumptions about where we need to insert
    // implicit breaks (if there's room for any at all; depending on the number of explicit breaks),
    // and store the results. This is needed in order to balance the columns.
    void distributeImplicitBreaks();

    LayoutUnit calculateBalancedHeight(bool initial) const;

    unsigned m_computedColumnCount { 1 }; // Used column count (the resulting 'N' from the pseudo-algorithm in the multicol spec)
    LayoutUnit m_computedColumnWidth; // Used column width (the resulting 'W' from the pseudo-algorithm in the multicol spec)
    LayoutUnit m_computedColumnHeight;
    LayoutUnit m_availableColumnHeight;
    bool m_columnHeightComputed { false };

    // The rows of columns. Each row but the last one has m_computedColumnCount columns that are all used. The columns of the last row
    // are m_computedColumnHeight tall, and there are as many of them as the rest of the content needs.
    struct ColumnRow {
        LayoutUnit logicalTop; // From the top of the set.
        LayoutUnit logicalTopInFlow; // From the top of the part of the multi-column flow that this set lays out.
        LayoutUnit columnHeight;
    };
    Vector<ColumnRow> m_fullRows;
    ColumnRow m_lastRow;
    // Set when the columns that do not fit in the last row go to more rows like it, instead of overflowing it.
    bool m_repeatsLastRow { false };
    // Set when the content of the last row still has to be laid out in one piece, to find out how tall its columns have to be.
    bool m_isMeasuringLastRow { false };
    // How often another layout pass was needed only because the set had moved.
    unsigned m_passesForMovedRows { 0 };
    // The distance between the tops of the repeated rows.
    LayoutUnit m_repeatedRowDistance;
    std::optional<EnclosingColumns> m_enclosingColumns;
    std::optional<WrappingRows> m_wrappingRows;
    // The smallest amount of space that would have kept some content from moving to another row.
    std::optional<LayoutUnit> m_spaceShortageInEnclosingColumn;
    // The height that the content at the top of the last row needs in order to not be split.
    LayoutUnit m_minimumHeightAtTopOfLastRow;

    // What shortenColumnsToTallestColumn found.
    struct ShortenedColumns {
        LayoutUnit fullHeight; // The height that the columns had when their content was measured.
        unsigned columnCount; // The number of columns then.
        LayoutUnit height; // The height of the tallest column.
    };
    std::optional<ShortenedColumns> m_shortenedColumns;

    // The following variables are used when balancing the column set.
    LayoutUnit m_maxColumnHeight; // Maximum column height allowed.
    LayoutUnit m_minSpaceShortage; // The smallest amout of space shortage that caused a column break.
    LayoutUnit m_minimumColumnHeight;
    LayoutUnit m_spaceShortageForSizeContainment; // The shortage space that keeps size containment monolithic.

    // A run of content without explicit (forced) breaks; i.e. a flow thread portion between two
    // explicit breaks, between flow thread start and an explicit break, between an explicit break
    // and flow thread end, or, in cases when there are no explicit breaks at all: between flow flow
    // thread start and flow thread end. We need to know where the explicit breaks are, in order to
    // figure out where the implicit breaks will end up, so that we get the columns properly
    // balanced. A content run starts out as representing one single column, and will represent one
    // additional column for each implicit break "inserted" there.
    class ContentRun {
    public:
        ContentRun(LayoutUnit breakOffset)
            : m_breakOffset(breakOffset)
        { }

        unsigned assumedImplicitBreaks() const { return m_assumedImplicitBreaks; }
        void assumeAnotherImplicitBreak() { m_assumedImplicitBreaks++; }
        LayoutUnit breakOffset() const { return m_breakOffset; }

        // Return the column height that this content run would require, considering the implicit
        // breaks assumed so far.
        LayoutUnit columnLogicalHeight(LayoutUnit startOffset) const
        {
            // Round up to the next layout unit, so that the columns together are never shorter than the run.
            auto runHeight = (m_breakOffset - startOffset).rawValue();
            int columnCount = m_assumedImplicitBreaks + 1;
            return LayoutUnit::fromRawValue(runHeight / columnCount + (runHeight % columnCount > 0));
        }

    private:
        LayoutUnit m_breakOffset; // Flow thread offset where this run ends.
        unsigned m_assumedImplicitBreaks { 0 }; // Number of implicit breaks in this run assumed so far.
    };
    Vector<ContentRun, 1> m_contentRuns;

    // G5 M. The original bodies of the members above that RenderMultiColumnSet executes through the typed RenderFragment
    // families (rendering/stage/m/RenderFragmentStageClients.h). The members keep their signatures and forward to the
    // family; these bodies are defined in layout/algorithms/g5/m/ and paint/g5/m/ and called only by
    // IntegratedRenderFragmentLayout and IntegratedRenderFragmentPaint.
    friend class IntegratedRenderFragmentLayout;
    friend class IntegratedRenderFragmentPaint;

private:
    void updateLogicalWidthImplementation();
    void layoutImplementation();
    RenderBox::LogicalExtentComputedValues computeLogicalHeightImplementation(LayoutUnit, LayoutUnit logicalTop) const;
    void addOverflowFromInFlowChildrenImplementation(OptionSet<ComputeOverflowOptions> options);

    void paintColumnRulesImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset);
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_RENDER_OBJECT(RenderMultiColumnSet, isRenderMultiColumnSet())
