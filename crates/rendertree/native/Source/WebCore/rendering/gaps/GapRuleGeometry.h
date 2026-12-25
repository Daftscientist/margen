// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

// Where the rules in the gaps of a container go: the geometry of CSS Gap Decorations, on its own.
// https://drafts.csswg.org/css-gaps-1/#geometry
//
// This knows nothing about boxes, styles or painting. Every kind of container describes its tracks, lines and items in
// plain numbers and gets back the same thing: a list of straight pieces of rules. All positions are flow relative: along
// the inline axis they grow from the start edge of the container to its end edge, along the block axis likewise. The
// caller turns the result around for right-to-left and vertical text.
//
// Three words of the specification are used throughout. A gap is cut into parts at the places where the gaps of the other
// axis meet it, which are its junctions. A piece of a rule covers one part or several joined ones.

namespace Margen {
namespace GapRules {

// The gaps between columns, whose rules run along the block axis, or the gaps between rows.
enum class GapAxis : bool { Column, Row };
constexpr GapAxis crossingAxis(GapAxis axis) { return axis == GapAxis::Column ? GapAxis::Row : GapAxis::Column; }

struct Range {
    double start { 0 };
    double end { 0 };

    double size() const { return end - start; }
    double center() const { return start + (end - start) / 2; }
    bool isEmpty() const { return end <= start; }
    bool operator==(const Range&) const = default;
};

// column-rule-break and row-rule-break.
enum class Break { None, Normal, Intersection };

// column-rule-visibility-items and row-rule-visibility-items, with `normal` replaced by what it means in the container.
enum class VisibleItems { All, Around, Between };

// The place of a gap in the list of gaps that rule widths, styles and colors are handed out to.
struct GapNumber {
    size_t index { 0 };
    size_t count { 0 };
    bool operator==(const GapNumber&) const = default;
};

enum class PieceEnd : bool { Start, End };

// The computed values the geometry depends on.
class RuleStyle {
public:
    virtual ~RuleStyle() = default;

    virtual Break breakBehavior(GapAxis) const = 0;
    virtual VisibleItems visibleItems(GapAxis) const = 0;
    virtual double width(GapAxis, GapNumber) const = 0;

    // The used inset, or nothing for `overlap-join`. Percentages refer to the width of the crossing gap. `isJunction` says
    // whether the rule meets another one there; if not, the end is a cap.
    virtual std::optional<double> inset(GapAxis, PieceEnd, bool isJunction, double crossingGapWidth) const = 0;
};

// One straight piece of a rule, insets included. The rule itself is centered in `across`.
struct RulePiece {
    GapAxis axis { GapAxis::Column };
    GapNumber gap;
    Range across;
    Range along;
    bool operator==(const RulePiece&) const = default;
};

// Containers that would need more cells, or items in more tracks, than this get their rules drawn from edge to edge
// without looking at the items. Flex containers whose rules would be cut into more pieces than this by the columns that
// enclose them get rules that run on over the breaks.
constexpr size_t maximumCellCount = 1 << 20;

// Grid containers. A multi-column container is one as well: its spanners are items that lie in all of its columns, and every
// column of a row is an item.

struct GridArea {
    size_t firstColumn { 0 };
    size_t endColumn { 0 };
    size_t firstRow { 0 };
    size_t endRow { 0 };
};

// What is between two neighboring rows.
enum class RowBoundary {
    Gap,
    // A gap that vanished because the container is broken there, for example between two columns of an enclosing
    // multi-column container. It has no rule, but it still counts: the next gap does not get the values meant for it.
    BrokenGap,
    // The container is broken within a row. The rules between the columns end there and start again, like at an edge.
    Break,
    // Nothing. A column spanner follows the row before it this way. The rules between the columns run on if they can.
    None,
};

struct Grid {
    // Without the collapsed tracks, in order. Each gap is what lies between two neighbors.
    std::vector<Range> columns;
    std::vector<Range> rows;
    // One less than there are rows, or none at all if there is a gap between all of them.
    std::vector<RowBoundary> rowBoundaries;
    std::vector<GridArea> items;
    // Insets can make the pieces of one rule overlap. For these containers the row rules do not paint over themselves.
    bool joinsOverlappingRowPieces { false };
};

// Marks the gaps that coincide with one of the breaks (offsets in the block axis, in order), and splits the rows in which
// there are breaks. Only for a grid without row boundaries.
void applyBreaks(Grid&, const std::vector<double>& breaks);

void appendPieces(const Grid&, const RuleStyle&, std::vector<RulePiece>&);

// Flex containers.

struct FlexLine {
    // The extent of the line in the cross axis.
    Range cross;
    // The gaps between its items, in the order in which the items were placed.
    std::vector<Range> gaps;
};

struct FlexLines {
    // The axis of the gaps between the items of a line: columns in a row container, and the other way around.
    GapAxis itemGapAxis { GapAxis::Column };
    Range mainExtent;
    // In the order in which the lines were placed.
    std::vector<FlexLine> lines;
    // Where the container is broken, as offsets in the block axis, in order.
    std::vector<double> breaks;
};

void appendPieces(const FlexLines&, const RuleStyle&, std::vector<RulePiece>&);

// Grid lanes containers.

struct LanesItem {
    size_t firstTrack { 0 };
    size_t endTrack { 0 };
    // Where the item was put in the stacking axis before it was aligned. The gutter before it ends here.
    double placedAt { 0 };
    // The box of the item in the stacking axis, after alignment.
    Range box;
    // Its box along the tracks. Items that span tracks do not always reach into all of them.
    Range boxAcrossTracks { -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity() };
};

struct Lanes {
    // The axis of the gaps between the tracks.
    GapAxis trackGapAxis { GapAxis::Column };
    // Without the collapsed ones, in order.
    std::vector<Range> tracks;
    // The extent of the tracks in the stacking axis.
    Range stackingExtent;
    double stackingGap { 0 };
    // Items are put into the tracks from the end of the stacking axis (fill-reverse), or into the last track first
    // (track-reverse). Rule values are handed out in that direction.
    bool isFillReversed { false };
    bool isTrackReversed { false };
    std::vector<LanesItem> items;
};

void appendPieces(const Lanes&, const RuleStyle&, std::vector<RulePiece>&);

} // namespace GapRules
} // namespace Margen
