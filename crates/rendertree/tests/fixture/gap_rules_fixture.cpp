// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The containers of tests/gap_rules.rs, described to the geometry code of CSS Gap Decorations
// (rendering/gaps/GapRuleGeometry.h) in plain numbers. Each case gives the pieces of the rules as text, one per line:
// the axis, the number of the gap, the middle of the rule and where it starts and ends.

#include "GapRuleGeometry.h"

#include <cstdio>
#include <string>
#include <string_view>

using namespace Margen::GapRules;

namespace {

// A length and a percentage of the crossing gap, or overlap-join.
struct Inset {
    double length { 0 };
    double percentage { 0 };
    bool isOverlapJoin { false };
};

struct AxisStyle {
    Break breakBehavior { Break::Normal };
    VisibleItems visibleItems { VisibleItems::All };
    double width { 4 };
    Inset cap;
    Inset junction;
};

struct Style final : RuleStyle {
    AxisStyle column;
    AxisStyle row;

    const AxisStyle& of(GapAxis axis) const { return axis == GapAxis::Column ? column : row; }
    Break breakBehavior(GapAxis axis) const final { return of(axis).breakBehavior; }
    VisibleItems visibleItems(GapAxis axis) const final { return of(axis).visibleItems; }
    double width(GapAxis axis, GapNumber) const final { return of(axis).width; }
    std::optional<double> inset(GapAxis axis, PieceEnd, bool isJunction, double crossingGapWidth) const final
    {
        auto& inset = isJunction ? of(axis).junction : of(axis).cap;
        if (inset.isOverlapJoin)
            return { };
        return inset.length + inset.percentage * crossingGapWidth / 100;
    }
};

std::vector<Range> tracks(size_t count, double size, double gap)
{
    std::vector<Range> result;
    for (size_t i = 0; i < count; ++i)
        result.push_back({ i * (size + gap), i * (size + gap) + size });
    return result;
}

// Fills rows with items of one cell each: `counts` says how many there are in each row, from the first column on. An item
// that spans all columns has the count 0.
std::vector<GridArea> itemsInRows(size_t columnCount, const std::vector<size_t>& counts)
{
    std::vector<GridArea> items;
    for (size_t row = 0; row < counts.size(); ++row) {
        if (!counts[row])
            items.push_back({ 0, columnCount, row, row + 1 });
        for (size_t column = 0; column < counts[row]; ++column)
            items.push_back({ column, column + 1, row, row + 1 });
    }
    return items;
}

// Two columns of 50 and three rows of 50, with gaps of 20 and an item in the middle row that spans both columns.
Grid gridWithSpanningItem()
{
    return { tracks(2, 50, 20), tracks(3, 50, 20), { }, itemsInRows(2, { 2, 0, 2 }) };
}

// Columns of 60 with gaps of 10: a row, a spanner, the last 2 pixels of a row, and two more rows.
Grid columnsWithSpanner()
{
    return {
        tracks(3, 60, 10),
        { { 0, 40 }, { 40, 58 }, { 58, 60 }, { 70, 130 }, { 140, 200 } },
        { RowBoundary::None, RowBoundary::None, RowBoundary::Gap, RowBoundary::Gap },
        itemsInRows(3, { 3, 0, 3, 3, 3 })
    };
}

std::vector<RulePiece> piecesOf(std::string_view name)
{
    std::vector<RulePiece> pieces;
    Style style;

    if (name == "grid: normal")
        appendPieces(gridWithSpanningItem(), style, pieces);
    else if (name == "grid: none") {
        style.column.breakBehavior = Break::None;
        appendPieces(gridWithSpanningItem(), style, pieces);
    } else if (name == "grid: intersection") {
        style.row.breakBehavior = Break::Intersection;
        appendPieces(gridWithSpanningItem(), style, pieces);
    } else if (name == "grid: insets") {
        style.column.cap.length = 5;
        style.column.junction.percentage = 50;
        appendPieces(gridWithSpanningItem(), style, pieces);
    } else if (name == "grid: overlap-join") {
        style.column.breakBehavior = style.row.breakBehavior = Break::Intersection;
        style.column.junction.isOverlapJoin = style.row.junction.isOverlapJoin = true;
        appendPieces(Grid { tracks(2, 50, 20), tracks(2, 50, 20), { }, itemsInRows(2, { 2, 2 }) }, style, pieces);
    } else if (name == "grid: around" || name == "grid: between") {
        style.column.visibleItems = style.row.visibleItems = name == "grid: around" ? VisibleItems::Around : VisibleItems::Between;
        appendPieces(Grid { tracks(3, 50, 20), tracks(2, 50, 20), { }, itemsInRows(3, { 2, 1 }) }, style, pieces);
    } else if (name == "grid: broken in a row and in a gap") {
        style.column.cap.length = 1;
        Grid grid { tracks(2, 45, 10), { { 0, 50 }, { 70, 120 }, { 140, 190 }, { 200, 250 } }, { }, itemsInRows(2, { 2, 2, 2, 2 }) };
        applyBreaks(grid, { 100, 200 });
        appendPieces(grid, style, pieces);
    } else if (name == "columns: normal") {
        style.column.breakBehavior = Break::Intersection;
        style.column.visibleItems = VisibleItems::Between;
        appendPieces(columnsWithSpanner(), style, pieces);
    } else if (name == "columns: none") {
        style.column.breakBehavior = Break::None;
        style.column.visibleItems = VisibleItems::Between;
        appendPieces(columnsWithSpanner(), style, pieces);
    } else if (name == "flex: rows") {
        style.row.breakBehavior = Break::Intersection;
        appendPieces(FlexLines { GapAxis::Column, { 0, 120 }, { { { 0, 50 }, { { 50, 70 } } }, { { 70, 120 }, { { 40, 55 } } } }, { } }, style, pieces);
    } else if (name == "flex: broken") {
        style.column.cap.length = 1;
        style.column.junction.length = 2;
        appendPieces(FlexLines { GapAxis::Column, { 0, 120 }, { { { 0, 50 }, { { 50, 70 } } }, { { 70, 120 }, { { 40, 55 } } } }, { 60, 100 } }, style, pieces);
    } else if (name == "lanes: aligned spanner") {
        // The item that spans both lanes was put at 60 and then moved to 120 by its alignment.
        appendPieces(Lanes { GapAxis::Column, tracks(2, 60, 20), { 0, 200 }, 20, false, false,
            { { 0, 1, 0, { 0, 40 } }, { 1, 2, 0, { 0, 40 } }, { 0, 2, 60, { 120, 140 } } } }, style, pieces);
    } else if (name == "lanes: around") {
        // The item that spans two lanes cuts the rule between them, and there is nothing after it.
        style.column.visibleItems = VisibleItems::Around;
        appendPieces(Lanes { GapAxis::Column, tracks(3, 60, 20), { 0, 200 }, 20, false, false,
            { { 0, 2, 0, { 40, 80 } }, { 2, 3, 0, { 0, 200 } } } }, style, pieces);
    } else if (name == "lanes: between, aligned across") {
        // The second item spans both lanes but is aligned to the first one.
        style.column.visibleItems = VisibleItems::Between;
        appendPieces(Lanes { GapAxis::Column, tracks(3, 60, 20), { 0, 100 }, 20, false, false,
            { { 1, 3, 0, { 0, 40 }, { 80, 120 } }, { 0, 1, 0, { 0, 100 } }, { 1, 2, 60, { 60, 100 } }, { 2, 3, 60, { 60, 100 } } } }, style, pieces);
    } else if (name == "flex: overlapping insets") {
        // The second piece would start before the first one.
        style.row.breakBehavior = Break::Intersection;
        style.row.junction.length = -90;
        appendPieces(FlexLines { GapAxis::Column, { 0, 120 }, { { { 0, 50 }, { { 50, 70 } } }, { { 70, 120 }, { { 50, 70 } } } }, { } }, style, pieces);
    } else if (name == "limit: grid" || name == "limit: grid with breaks") {
        // One more cell than the geometry code looks at, with an item over all of them.
        size_t rowCount = maximumCellCount / 2 + 1;
        Grid grid { tracks(2, 50, 20), tracks(rowCount, 1, 1), { }, { { 0, 2, 0, rowCount } } };
        if (name == "limit: grid with breaks")
            applyBreaks(grid, { 3 });
        appendPieces(grid, style, pieces);
        pieces.resize(std::min<size_t>(pieces.size(), 2));
    } else if (name == "limit: spanning items") {
        // Many items that each span the whole grid take no longer than the cells of the grid once.
        Grid grid { tracks(1000, 1, 1), tracks(1000, 1, 1), { }, { } };
        grid.items.assign(100000, { 0, 1000, 0, 1000 });
        appendPieces(grid, style, pieces);
    } else if (name == "limit: flex with breaks") {
        // A tall line of many items in columns that are one pixel high.
        FlexLine line { { 0, 100000 }, { } };
        for (size_t i = 0; i < 1000; ++i)
            line.gaps.push_back({ i * 10. + 5, i * 10. + 10 });
        std::vector<double> breaks;
        for (size_t i = 1; i < 65536; ++i)
            breaks.push_back(i);
        appendPieces(FlexLines { GapAxis::Column, { 0, 10005 }, { line }, breaks }, style, pieces);
        if (pieces.size() == 1000)
            pieces.resize(1);
    } else if (name == "limit: lanes") {
        Lanes lanes { GapAxis::Column, tracks(1000, 1, 1), { 0, 5000 }, 1, false, false, { } };
        for (size_t i = 0; i < maximumCellCount / 1000 + 1; ++i)
            lanes.items.push_back({ 0, 1000, i * 2., { i * 2., i * 2. + 1 } });
        appendPieces(lanes, style, pieces);
        pieces.resize(std::min<size_t>(pieces.size(), 1));
    }
    return pieces;
}

} // namespace

// Calls `write` once with the text of the pieces.
extern "C" void margen_test_gap_rules(const char* name, size_t length, void (*write)(void* context, const char*, size_t), void* context)
{
    std::string text;
    for (auto& piece : piecesOf({ name, length })) {
        char line[128];
        int size = snprintf(line, sizeof(line), "%s %zu/%zu at %g: %g to %g\n", piece.axis == GapAxis::Column ? "column" : "row",
            piece.gap.index, piece.gap.count, piece.across.center(), piece.along.start, piece.along.end);
        text.append(line, size);
    }
    write(context, text.data(), text.size());
}
