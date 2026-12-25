// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Describes the columns, rows and spanners of a multi-column container to the code that works out the rules in the gaps.
// https://drafts.csswg.org/css-gaps-1/

#include "config.h"
#include "RenderMultiColumnFlow.h"

#include "RenderBlockFlow.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include <WebCore/RenderGapRules.h>
#include "RenderMultiColumnSet.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"

namespace WebCore {

using Margen::GapRules::RowBoundary;

// Content can need any number of columns in a container of a fixed height, and any number of rows in one without. Far
// outside of the container there are no more rules.
static constexpr size_t maximumTrackCount = 1 << 16;

namespace {

// A row of columns, or a spanner. Offsets count from the top of the multi-column container.
struct ColumnRow {
    LayoutUnit logicalTop;
    LayoutUnit logicalBottom;
    size_t columnCount { 0 };
    bool isSpanner { false };
    // The set that the row belongs to, or for a spanner the closest one.
    const RenderMultiColumnSet* columnSet { nullptr };
};

} // namespace

static Vector<ColumnRow> collectRows(const RenderMultiColumnFlow& flow)
{
    Vector<ColumnRow> rows;
    const RenderMultiColumnSet* currentSet = flow.firstMultiColumnSet();
    for (auto* box = flow.firstColumnSetOrSpanner(); box; box = RenderMultiColumnFlow::nextColumnSetOrSpannerSiblingOf(box)) {
        auto* columnSet = dynamicDowncast<RenderMultiColumnSet>(*box);
        if (!columnSet) {
            // The margins of a spanner and other spanners after it belong to it: there are no columns in between.
            if (rows.isEmpty() || !rows.last().isSpanner)
                rows.append({ box->logicalTop(), box->logicalBottom(), 0, true, currentSet });
            else
                rows.last().logicalBottom = box->logicalBottom();
            continue;
        }
        currentSet = columnSet;
        auto columnCount = columnSet->columnCount();
        for (auto [firstColumn, endColumn] : columnSet->columnRangesOfRows()) {
            auto geometry = columnSet->columnGeometry(firstColumn);
            auto logicalTop = columnSet->logicalTop() + geometry.rowLogicalTop;
            auto logicalHeight = endColumn < columnCount ? geometry.logicalHeight : columnSet->logicalHeightOfLastColumnRules();
            rows.append({ logicalTop, logicalTop + std::max(0_lu, logicalHeight), endColumn - firstColumn, false, columnSet });
            if (rows.size() >= maximumTrackCount)
                return rows;
        }
    }
    return rows;
}

void RenderMultiColumnFlow::updateGapRules()
{
    CheckedRef container = *multiColumnBlockFlow();
    CheckedPtr firstSet = firstMultiColumnSet();
    // Columns that stack in the block direction are pages. Their rules are worked out when they are painted.
    if (!GapRules::areNeeded(container) || !firstSet || !progressionIsInline())
        return GapRules::clear(container);

    auto rows = collectRows(*this);
    size_t columnCount = firstSet->computedColumnCount();
    size_t spannedColumnCount = columnCount;
    for (auto& row : rows)
        columnCount = std::max(columnCount, row.columnCount);
    columnCount = std::min(columnCount, maximumTrackCount);
    spannedColumnCount = std::min(spannedColumnCount, columnCount);

    Margen::GapRules::Grid grid;
    grid.joinsOverlappingRowPieces = true;

    // Columns count from where the first one is, also with a reversed progression.
    auto columnWidth = firstSet->computedColumnWidth();
    auto distanceBetweenColumns = columnWidth + firstSet->columnGap();
    auto contentStart = container->borderAndPaddingStart();
    grid.columns.reserve(columnCount);
    for (size_t i = 0; i < columnCount; ++i) {
        double start = contentStart.toDouble() + i * distanceBetweenColumns.toDouble();
        grid.columns.push_back({ start, start + columnWidth.toDouble() });
    }

    grid.rows.reserve(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        auto& row = rows[i];
        if (i) {
            auto& previousRow = rows[i - 1];
            auto setLogicalTop = previousRow.columnSet->logicalTop();
            auto gap = previousRow.columnSet->rowGapBetween(previousRow.logicalBottom - setLogicalTop, row.logicalTop - setLogicalTop);
            bool isNextToSpanner = previousRow.isSpanner || row.isSpanner;
            if (gap && isNextToSpanner && gap->logicalTop >= gap->logicalBottom)
                gap = { };

            if (gap) {
                grid.rows.back().end = (setLogicalTop + gap->logicalTop).toDouble();
                grid.rowBoundaries.push_back(gap->coincidesWithBreak ? RowBoundary::BrokenGap : RowBoundary::Gap);
            } else if (isNextToSpanner) {
                // The margins of the spanner are part of what interrupts the columns.
                if (previousRow.isSpanner)
                    grid.rows.back().end = row.logicalTop.toDouble();
                else
                    row.logicalTop = previousRow.logicalBottom;
                grid.rowBoundaries.push_back(RowBoundary::None);
            } else
                grid.rowBoundaries.push_back(RowBoundary::Break);
        }
        grid.rows.push_back({ row.logicalTop.toDouble(), row.logicalBottom.toDouble() });
    }

    // With more cells than that the items do not matter.
    if (columnCount * rows.size() <= Margen::GapRules::maximumCellCount) {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].isSpanner) {
                grid.items.push_back({ 0, spannedColumnCount, i, i + 1 });
                continue;
            }
            for (size_t column = 0; column < std::min(rows[i].columnCount, columnCount); ++column)
                grid.items.push_back({ column, column + 1, i, i + 1 });
        }
    }

    std::vector<Margen::GapRules::RulePiece> pieces;
    Margen::GapRules::appendPieces(grid, GapRuleStyle { container->style(), GapRuleStyle::Container::MultiColumn }, pieces);

    if (progressionIsReversed()) {
        double sizeToMirrorIn = 2 * contentStart.toDouble() + container->contentBoxLogicalWidth().toDouble();
        for (auto& piece : pieces) {
            auto& range = piece.axis == Margen::GapRules::GapAxis::Column ? piece.across : piece.along;
            range = { sizeToMirrorIn - range.end, sizeToMirrorIn - range.start };
        }
    }
    GapRules::set(container, WTF::move(pieces));
}

} // namespace WebCore
