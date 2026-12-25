// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "GapRuleGeometry.h"

#include <algorithm>
#include <cstdint>

namespace Margen {
namespace GapRules {

static Range gapBetween(const Range& a, const Range& b)
{
    return { a.end, b.start };
}

namespace {

// A place where gaps of the other axis meet this one.
struct Junction {
    Range along;
    // Items on both sides reach across the junction, so nothing crosses the rule here.
    bool isFlankedByItems { false };
    // An item lies across the gap within the junction, which takes negative margins.
    bool isBlocked { false };
    // Whether a rule of the other axis is painted up to this junction.
    bool hasCrossingRule { false };
    double crossingRuleWidth { 0 };
    // Not a junction at all but a place where the container is broken. No rule goes on here, and its ends are caps.
    bool isBreak { false };
};

// What lies between two junctions.
struct Part {
    Range along;
    // An item reaches across the gap.
    bool isBlocked { false };
    // Where rule-visibility-items lets the rule be painted, in order and apart from each other.
    std::vector<Range> visible;
};

bool isPainted(const Part& part, Break breakBehavior)
{
    return !part.visible.empty() && (breakBehavior == Break::None || !part.isBlocked);
}

bool isJoined(const Junction& junction, Break breakBehavior)
{
    if (junction.isBreak)
        return false;
    if (breakBehavior == Break::None)
        return true;
    return !junction.isBlocked && (breakBehavior == Break::Normal || junction.isFlankedByItems);
}

// Appends the pieces of the rule in one gap. `parts` has one element more than `junctions`: the junction with the same
// index follows the part. A junction before the first part or after the last one is only there if the gap ends in one.
class GapRule {
public:
    enum class OverlappingPieces : bool { Keep, Join };

    GapRule(GapAxis axis, GapNumber gap, Range across, const RuleStyle& style, std::vector<RulePiece>& pieces, OverlappingPieces overlappingPieces = OverlappingPieces::Keep)
        : m_axis(axis)
        , m_gap(gap)
        , m_across(across)
        , m_style(style)
        , m_break(style.breakBehavior(axis))
        , m_pieces(pieces)
        , m_firstPiece(pieces.size())
        , m_overlappingPieces(overlappingPieces)
    {
    }

    void append(const std::vector<Part>& parts, const std::vector<Junction>& junctions, const Junction* first = nullptr, const Junction* last = nullptr)
    {
        std::optional<Range> piece;
        End start;

        for (size_t i = 0; i < parts.size(); ++i) {
            auto& part = parts[i];
            if (!isPainted(part, m_break))
                continue;

            auto* before = i ? &junctions[i - 1] : first;
            auto* after = i + 1 < parts.size() ? &junctions[i] : last;

            for (auto& visible : part.visible) {
                bool startsAtJunction = before && !before->isBreak && visible.start == part.along.start;
                bool endsAtJunction = after && !after->isBreak && visible.end == part.along.end;

                if (!piece) {
                    piece = visible;
                    start = { startsAtJunction ? before : nullptr, startsAtJunction && i && reachesEnd(parts[i - 1]) };
                } else
                    piece->end = visible.end;

                bool goesOn = endsAtJunction && i + 1 < parts.size() && reachesStart(parts[i + 1]);
                if (goesOn && isJoined(*after, m_break))
                    continue;

                appendPiece(*piece, start, { endsAtJunction ? after : nullptr, goesOn });
                piece = std::nullopt;
            }
        }
    }

private:
    struct End {
        const Junction* junction { nullptr };
        // The rule in this gap goes on at the other side of the junction.
        bool isFollowedByRule { false };
    };

    bool reachesStart(const Part& part) const { return isPainted(part, m_break) && part.visible.front().start == part.along.start; }
    bool reachesEnd(const Part& part) const { return isPainted(part, m_break) && part.visible.back().end == part.along.end; }

    // https://drafts.csswg.org/css-gaps-1/#inset
    double inset(PieceEnd which, const End& end) const
    {
        bool isJunction = end.junction && (end.junction->hasCrossingRule || end.isFollowedByRule);
        double crossingGapWidth = end.junction ? end.junction->along.size() : 0;
        if (auto inset = m_style.inset(m_axis, which, isJunction, crossingGapWidth))
            return *inset;
        return isJunction ? -(crossingGapWidth + end.junction->crossingRuleWidth) / 2 : 0;
    }

    void appendPiece(Range along, const End& start, const End& end)
    {
        along.start += inset(PieceEnd::Start, start);
        along.end -= inset(PieceEnd::End, end);
        if (along.isEmpty())
            return;
        // A piece can also reach back over several others.
        while (m_overlappingPieces == OverlappingPieces::Join && m_pieces.size() > m_firstPiece && along.start < m_pieces.back().along.end) {
            auto& previous = m_pieces.back().along;
            along = { std::min(previous.start, along.start), std::max(previous.end, along.end) };
            m_pieces.pop_back();
        }
        m_pieces.push_back({ m_axis, m_gap, m_across, along });
    }

    GapAxis m_axis;
    GapNumber m_gap;
    Range m_across;
    const RuleStyle& m_style;
    Break m_break;
    std::vector<RulePiece>& m_pieces;
    size_t m_firstPiece;
    OverlappingPieces m_overlappingPieces;
};

bool isVisible(VisibleItems visibleItems, bool hasItemBefore, bool hasItemAfter)
{
    switch (visibleItems) {
    case VisibleItems::All:
        return true;
    case VisibleItems::Around:
        return hasItemBefore || hasItemAfter;
    case VisibleItems::Between:
        return hasItemBefore && hasItemAfter;
    }
    return true;
}

// Sorts the ranges and joins the ones that touch or overlap.
void sortAndMerge(std::vector<Range>& ranges)
{
    std::ranges::sort(ranges, { }, &Range::start);
    size_t size = 0;
    for (auto& range : ranges) {
        if (size && range.start <= ranges[size - 1].end)
            ranges[size - 1].end = std::max(ranges[size - 1].end, range.end);
        else
            ranges[size++] = range;
    }
    ranges.resize(size);
}

// MARK: - Grid

// For every cell, whether there is an item in it, and whether one reaches into the next column or the next row.
class GridCells {
public:
    explicit GridCells(const Grid& grid)
        : m_columns(grid.columns.size())
        , m_rows(grid.rows.size())
        , m_cells(m_columns * m_rows, 0)
    {
        mark(grid, Occupied, 0, 0);
        mark(grid, ReachesNextColumn, 1, 0);
        mark(grid, ReachesNextRow, 0, 1);
    }

    bool isOccupied(size_t column, size_t row) const { return at(column, row) & Occupied; }
    bool reachesNextColumn(size_t column, size_t row) const { return at(column, row) & ReachesNextColumn; }
    bool reachesNextRow(size_t column, size_t row) const { return at(column, row) & ReachesNextRow; }

private:
    enum Flag : uint8_t {
        Occupied = 1 << 0,
        ReachesNextColumn = 1 << 1,
        ReachesNextRow = 1 << 2,
    };

    uint8_t at(size_t column, size_t row) const { return m_cells[row * m_columns + column]; }

    // Sets the flag in the cells of every item, except in its last column or row if `withoutColumns` or `withoutRows` say
    // so. Counts at the corners of the items and sums up once, so that many large items do not take more time than small ones.
    void mark(const Grid& grid, Flag flag, size_t withoutColumns, size_t withoutRows)
    {
        std::vector<int32_t> counts((m_columns + 1) * (m_rows + 1), 0);
        auto count = [&](size_t column, size_t row) -> int32_t& { return counts[row * (m_columns + 1) + column]; };

        for (auto& item : grid.items) {
            size_t endColumn = std::min(item.endColumn, m_columns);
            size_t endRow = std::min(item.endRow, m_rows);
            if (item.firstColumn + withoutColumns >= endColumn || item.firstRow + withoutRows >= endRow)
                continue;
            endColumn -= withoutColumns;
            endRow -= withoutRows;
            ++count(item.firstColumn, item.firstRow);
            --count(endColumn, item.firstRow);
            --count(item.firstColumn, endRow);
            ++count(endColumn, endRow);
        }

        for (size_t row = 0; row < m_rows; ++row) {
            int32_t sumOfRow = 0;
            for (size_t column = 0; column < m_columns; ++column) {
                sumOfRow += count(column, row);
                int32_t itemCount = sumOfRow + (row ? count(column, row - 1) : 0);
                count(column, row) = itemCount;
                if (itemCount)
                    m_cells[row * m_columns + column] |= flag;
            }
        }
    }

    size_t m_columns;
    size_t m_rows;
    std::vector<uint8_t> m_cells;
};

// Looks at a grid along the gaps of one axis. Tracks lie on both sides of these gaps, lines are what the gaps run through.
class GridGaps {
public:
    GridGaps(const Grid& grid, const GridCells* cells, const RuleStyle& style, GapAxis axis)
        : m_cells(cells)
        , m_axis(axis)
        , m_tracks(axis == GapAxis::Column ? grid.columns : grid.rows)
        , m_lines(axis == GapAxis::Column ? grid.rows : grid.columns)
        , m_break(cells ? style.breakBehavior(axis) : Break::None)
        , m_visibleItems(cells ? style.visibleItems(axis) : VisibleItems::All)
        , m_boundaries(grid.rowBoundaries)
        , m_overlappingPieces(axis == GapAxis::Row && grid.joinsOverlappingRowPieces ? GapRule::OverlappingPieces::Join : GapRule::OverlappingPieces::Keep)
        , m_gapCount(count())
    {
        if (!hasBoundaries())
            return;
        m_gapCount = 0;
        m_gapIndexes.reserve(count());
        for (auto boundary : m_boundaries) {
            m_gapIndexes.push_back(m_gapCount);
            if (boundary == RowBoundary::Gap || boundary == RowBoundary::BrokenGap)
                ++m_gapCount;
        }
    }

    size_t count() const { return m_tracks.empty() ? 0 : m_tracks.size() - 1; }
    RowBoundary boundary(size_t gap) const { return hasBoundaries() ? m_boundaries[gap] : RowBoundary::Gap; }
    bool isGap(size_t gap) const { return boundary(gap) == RowBoundary::Gap; }
    GapNumber number(size_t gap) const { return { m_gapIndexes.empty() ? gap : m_gapIndexes[gap], m_gapCount }; }
    Range across(size_t gap) const { return gapBetween(m_tracks[gap], m_tracks[gap + 1]); }

    bool isBlocked(size_t gap, size_t line) const
    {
        return m_axis == GapAxis::Column ? m_cells->reachesNextColumn(gap, line) : m_cells->reachesNextRow(line, gap);
    }
    bool isVisible(size_t gap, size_t line) const { return GapRules::isVisible(m_visibleItems, isOccupied(gap, line), isOccupied(gap + 1, line)); }
    bool isPainted(size_t gap, size_t line) const { return isGap(gap) && isVisible(gap, line) && (m_break == Break::None || !isBlocked(gap, line)); }

    // Whether items on both sides of the gap reach from this line into the next one.
    bool isFlanked(size_t gap, size_t line) const { return reachesNextLine(gap, line) && reachesNextLine(gap + 1, line); }

    void append(const GridGaps& crossing, const RuleStyle& style, std::vector<RulePiece>& pieces) const
    {
        if (m_lines.empty())
            return;

        std::vector<double> crossingRuleWidths;
        if (m_cells) {
            for (size_t line = 0; line + 1 < m_lines.size(); ++line)
                crossingRuleWidths.push_back(crossing.isGap(line) ? style.width(crossing.m_axis, crossing.number(line)) : 0);
        }

        if (!m_cells) {
            Range along { m_lines.front().start, m_lines.back().end };
            for (size_t gap = 0; gap < count(); ++gap) {
                if (isGap(gap))
                    GapRule { m_axis, number(gap), across(gap), style, pieces }.append({ { along, false, { along } } }, { });
            }
            return;
        }

        // Filled in again for every gap, which keeps the memory of the parts.
        std::vector<Part> parts(m_lines.size());
        std::vector<Junction> junctions(m_lines.size() - 1);
        for (size_t gap = 0; gap < count(); ++gap) {
            if (!isGap(gap))
                continue;
            for (size_t line = 0; line < m_lines.size(); ++line) {
                auto& part = parts[line];
                part.along = m_lines[line];
                part.isBlocked = isBlocked(gap, line);
                part.visible.clear();
                if (isVisible(gap, line))
                    part.visible.push_back(part.along);
            }
            for (size_t line = 0; line < junctions.size(); ++line) {
                auto boundary = crossing.boundary(line);
                junctions[line] = {
                    .along = gapBetween(m_lines[line], m_lines[line + 1]),
                    // Nothing crosses the rule where there is no gap, just as between two spanning items.
                    .isFlankedByItems = boundary == RowBoundary::None || isFlanked(gap, line),
                    .hasCrossingRule = crossing.isPainted(line, gap) || crossing.isPainted(line, gap + 1),
                    .crossingRuleWidth = crossingRuleWidths[line],
                    .isBreak = boundary == RowBoundary::Break || boundary == RowBoundary::BrokenGap,
                };
            }
            GapRule { m_axis, number(gap), across(gap), style, pieces, m_overlappingPieces }.append(parts, junctions);
        }
    }

private:
    // Only the boundaries between rows can be something else than gaps.
    bool hasBoundaries() const { return m_axis == GapAxis::Row && !m_boundaries.empty(); }

    bool isOccupied(size_t track, size_t line) const
    {
        return m_axis == GapAxis::Column ? m_cells->isOccupied(track, line) : m_cells->isOccupied(line, track);
    }
    bool reachesNextLine(size_t track, size_t line) const
    {
        return m_axis == GapAxis::Column ? m_cells->reachesNextRow(track, line) : m_cells->reachesNextColumn(line, track);
    }

    const GridCells* m_cells;
    GapAxis m_axis;
    const std::vector<Range>& m_tracks;
    const std::vector<Range>& m_lines;
    Break m_break;
    VisibleItems m_visibleItems;
    const std::vector<RowBoundary>& m_boundaries;
    GapRule::OverlappingPieces m_overlappingPieces;
    size_t m_gapCount;
    // The number of gaps before each boundary, if some of them are not gaps.
    std::vector<size_t> m_gapIndexes;
};

} // namespace

// Whether there is a break in the gap or at one of its edges.
static bool coincidesWithBreak(const Range& gap, const std::vector<double>& breaks)
{
    auto position = std::ranges::lower_bound(breaks, gap.start);
    return position != breaks.end() && *position <= gap.end;
}

void applyBreaks(Grid& grid, const std::vector<double>& breaks)
{
    if (breaks.empty() || grid.rows.empty())
        return;

    std::vector<Range> rows;
    std::vector<RowBoundary> boundaries;
    // For every row the index of its first part, and at the end the number of parts.
    std::vector<size_t> firstPart;
    auto nextBreak = breaks.begin();
    for (size_t i = 0; i < grid.rows.size(); ++i) {
        auto row = grid.rows[i];
        if (i) {
            auto gap = gapBetween(grid.rows[i - 1], row);
            bool isBroken = coincidesWithBreak(gap, breaks);
            boundaries.push_back(isBroken ? RowBoundary::BrokenGap : RowBoundary::Gap);
            if (isBroken) {
                // The gap is gone, so that both rows go on to the break.
                rows.back().end = *std::ranges::lower_bound(breaks, gap.start);
                row.start = *std::prev(std::ranges::upper_bound(breaks, gap.end));
            }
        }
        firstPart.push_back(rows.size());
        while (nextBreak != breaks.end() && *nextBreak <= row.start)
            ++nextBreak;
        for (; nextBreak != breaks.end() && *nextBreak < row.end; ++nextBreak) {
            rows.push_back({ row.start, *nextBreak });
            boundaries.push_back(RowBoundary::Break);
            row.start = *nextBreak;
        }
        rows.push_back(row);
    }
    firstPart.push_back(rows.size());

    for (auto& item : grid.items) {
        item.firstRow = firstPart[std::min(item.firstRow, grid.rows.size())];
        item.endRow = firstPart[std::min(item.endRow, grid.rows.size())];
    }
    grid.rows = std::move(rows);
    grid.rowBoundaries = std::move(boundaries);
}

void appendPieces(const Grid& grid, const RuleStyle& style, std::vector<RulePiece>& pieces)
{
    if (grid.columns.empty() || grid.rows.empty())
        return;

    std::optional<GridCells> cells;
    if (grid.columns.size() <= maximumCellCount / grid.rows.size())
        cells.emplace(grid);

    GridGaps columnGaps { grid, cells ? &*cells : nullptr, style, GapAxis::Column };
    GridGaps rowGaps { grid, cells ? &*cells : nullptr, style, GapAxis::Row };
    columnGaps.append(rowGaps, style, pieces);
    rowGaps.append(columnGaps, style, pieces);
}

// MARK: - Flex

void appendPieces(const FlexLines& container, const RuleStyle& style, std::vector<RulePiece>& pieces)
{
    auto& lines = container.lines;
    if (lines.empty())
        return;

    auto itemGapAxis = container.itemGapAxis;
    auto lineGapAxis = crossingAxis(itemGapAxis);
    size_t lineGapCount = lines.size() - 1;
    size_t itemGapCount = 0;
    for (auto& line : lines)
        itemGapCount += line.gaps.size();

    // Every rule can be cut at every break. Where that would be too many pieces the rules run on over the breaks.
    const std::vector<double> noBreaks;
    bool hasTooManyPieces = container.breaks.size() >= maximumCellCount / (itemGapCount + lineGapCount + 1);
    auto& breaks = hasTooManyPieces ? noBreaks : container.breaks;

    // With wrap-reverse the first line is the last one in the cross axis.
    bool isReversed = lines.size() > 1 && lines[1].cross.start < lines[0].cross.start;
    auto lineAt = [&](size_t position) -> const FlexLine& { return lines[isReversed ? lineGapCount - position : position]; };
    auto lineGapNumber = [&](size_t position) -> GapNumber { return { isReversed ? lineGapCount - 1 - position : position, lineGapCount }; };

    // The gaps between lines. They are cut where a gap between two items meets them from either side.
    std::vector<Range> crossingGaps;
    std::vector<std::pair<Range, double>> crossingRules;
    std::vector<size_t> precedingItemGaps;
    {
        size_t count = 0;
        for (auto& line : lines) {
            precedingItemGaps.push_back(count);
            count += line.gaps.size();
        }
    }

    // The rules that run along the block axis are split at the breaks, and the gaps between rows vanish there.
    auto isBroken = [&](GapAxis axis, const Range& gap) { return axis == GapAxis::Row && coincidesWithBreak(gap, breaks); };
    auto splitAtBreaks = [&](GapAxis axis, std::vector<Part>& parts, std::vector<Junction>& junctions) {
        if (axis == GapAxis::Row || breaks.empty())
            return;
        std::vector<Part> splitParts;
        std::vector<Junction> allJunctions;
        for (size_t i = 0; i < parts.size(); ++i) {
            if (i)
                allJunctions.push_back(junctions[i - 1]);
            auto along = parts[i].along;
            for (auto position = std::ranges::upper_bound(breaks, along.start); position != breaks.end() && *position < along.end; ++position) {
                Range part { along.start, *position };
                splitParts.push_back({ part, false, { part } });
                allJunctions.push_back({ .along = { *position, *position }, .isBreak = true });
                along.start = *position;
            }
            splitParts.push_back({ along, false, { along } });
        }
        parts = std::move(splitParts);
        junctions = std::move(allJunctions);
    };

    std::vector<Part> parts;
    std::vector<Junction> junctions;
    bool breaksAtJunctions = style.breakBehavior(lineGapAxis) == Break::Intersection;
    for (size_t position = 0; position < lineGapCount; ++position) {
        crossingRules.clear();
        if (breaksAtJunctions) {
            for (size_t side : { position, position + 1 }) {
                size_t lineIndex = isReversed ? lineGapCount - side : side;
                auto& gaps = lines[lineIndex].gaps;
                for (size_t i = 0; i < gaps.size(); ++i)
                    crossingRules.push_back({ gaps[i], style.width(itemGapAxis, { precedingItemGaps[lineIndex] + i, itemGapCount }) });
            }
            std::ranges::sort(crossingRules, { }, [](auto& rule) { return rule.first.start; });
        }

        parts.clear();
        junctions.clear();
        double start = container.mainExtent.start;
        for (auto& [gap, ruleWidth] : crossingRules) {
            // Items can stick out of the container. The gaps between them cut nothing there.
            if (gap.start < container.mainExtent.start || gap.end > container.mainExtent.end || gap.end < gap.start)
                continue;
            if (!junctions.empty() && gap.start <= junctions.back().along.end) {
                auto& junction = junctions.back();
                junction.along.end = std::max(junction.along.end, gap.end);
                junction.crossingRuleWidth = std::max(junction.crossingRuleWidth, ruleWidth);
                start = junction.along.end;
                continue;
            }
            parts.push_back({ { start, gap.start }, false, { { start, gap.start } } });
            junctions.push_back({ gap, false, false, true, ruleWidth });
            start = gap.end;
        }
        Range lastPart { start, container.mainExtent.end };
        parts.push_back({ lastPart, false, { lastPart } });

        auto across = gapBetween(lineAt(position).cross, lineAt(position + 1).cross);
        if (isBroken(lineGapAxis, across))
            continue;
        splitAtBreaks(lineGapAxis, parts, junctions);
        // The rule runs along the whole line, so that its pieces do not paint over each other.
        GapRule { lineGapAxis, lineGapNumber(position), across, style, pieces, GapRule::OverlappingPieces::Join }.append(parts, junctions);
    }

    // The gaps between the items of a line. They end at the gaps between lines, or at the edge of the container.
    for (size_t position = 0; position < lines.size(); ++position) {
        auto lineIndex = isReversed ? lineGapCount - position : position;
        auto& line = lines[lineIndex];

        auto junctionAt = [&](size_t gapPosition) -> Junction {
            auto across = gapBetween(lineAt(gapPosition).cross, lineAt(gapPosition + 1).cross);
            return {
                .along = across,
                .hasCrossingRule = true,
                .crossingRuleWidth = style.width(lineGapAxis, lineGapNumber(gapPosition)),
                .isBreak = isBroken(lineGapAxis, across),
            };
        };
        std::optional<Junction> before;
        std::optional<Junction> after;
        if (position)
            before = junctionAt(position - 1);
        if (position < lineGapCount)
            after = junctionAt(position);

        parts.clear();
        junctions.clear();
        parts.push_back({ line.cross, false, { line.cross } });
        splitAtBreaks(itemGapAxis, parts, junctions);
        for (size_t i = 0; i < line.gaps.size(); ++i) {
            GapNumber number { precedingItemGaps[lineIndex] + i, itemGapCount };
            if (isBroken(itemGapAxis, line.gaps[i]))
                continue;
            GapRule { itemGapAxis, number, line.gaps[i], style, pieces }.append(parts, junctions, before ? &*before : nullptr, after ? &*after : nullptr);
        }
    }
}

// MARK: - Grid lanes

namespace {

// The gutter before an item, in one of the tracks of the item.
struct Gutter {
    Range stacking;
    size_t track { 0 };
    GapNumber number;
    // Whether another rule is painted up to the gap at the start or the end edge of the track, where this gutter meets it.
    bool meetsRuleAtStart { false };
    bool meetsRuleAtEnd { false };
};

struct Track {
    std::vector<Gutter> gutters;
    // Where there are items, after alignment.
    std::vector<Range> occupied;
    // From the first item to the last one.
    Range filled { std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() };
};

std::vector<Range> intersection(const std::vector<Range>& a, const std::vector<Range>& b)
{
    std::vector<Range> result;
    for (size_t i = 0, j = 0; i < a.size() && j < b.size();) {
        Range common { std::max(a[i].start, b[j].start), std::min(a[i].end, b[j].end) };
        if (!common.isEmpty())
            result.push_back(common);
        if (a[i].end < b[j].end)
            ++i;
        else
            ++j;
    }
    return result;
}

std::vector<Track> collectTracks(const Lanes& lanes)
{
    std::vector<Track> tracks(lanes.tracks.size());

    // The items in the order in which they follow each other in the tracks.
    std::vector<const LanesItem*> items;
    items.reserve(lanes.items.size());
    for (auto& item : lanes.items)
        items.push_back(&item);
    std::ranges::stable_sort(items, [&](auto* a, auto* b) {
        return lanes.isFillReversed ? a->placedAt > b->placedAt : a->placedAt < b->placedAt;
    });

    std::vector<bool> hasItem(tracks.size(), false);
    for (auto* item : items) {
        // One gutter in every track the item spans, also in the ones that were still empty.
        bool hasGutter = false;
        for (size_t track = item->firstTrack; track < item->endTrack; ++track)
            hasGutter |= hasItem[track];
        for (size_t track = item->firstTrack; track < item->endTrack; ++track) {
            hasItem[track] = true;
            if (hasGutter) {
                auto stacking = lanes.isFillReversed ? Range { item->placedAt, item->placedAt + lanes.stackingGap } : Range { item->placedAt - lanes.stackingGap, item->placedAt };
                tracks[track].gutters.push_back({ stacking, track, { tracks[track].gutters.size(), 0 } });
            }
            auto& filled = tracks[track].filled;
            filled = { std::min({ filled.start, item->placedAt, item->box.start }), std::max({ filled.end, item->placedAt, item->box.end }) };
            // An item that spans tracks can be aligned away from some of them.
            bool isInTrack = item->endTrack - item->firstTrack == 1
                || (item->boxAcrossTracks.start < lanes.tracks[track].end && item->boxAcrossTracks.end > lanes.tracks[track].start);
            if (isInTrack && !item->box.isEmpty())
                tracks[track].occupied.push_back(item->box);
        }
    }

    for (auto& track : tracks) {
        for (auto& gutter : track.gutters)
            gutter.number.count = track.gutters.size();
        sortAndMerge(track.occupied);
    }
    return tracks;
}

// The rule in the gap between two tracks. It is cut by the gutters of both, and by the items that span the gap.
void appendTrackGapRule(const Lanes& lanes, const RuleStyle& style, std::vector<Track>& tracks, const std::vector<const LanesItem*>& spanners, size_t gap, std::vector<RulePiece>& pieces)
{
    auto axis = lanes.trackGapAxis;
    auto extent = lanes.stackingExtent;

    std::vector<Gutter*> gutters;
    for (auto* track : { &tracks[gap], &tracks[gap + 1] }) {
        for (auto& gutter : track->gutters)
            gutters.push_back(&gutter);
    }
    std::ranges::stable_sort(gutters, { }, [](auto* gutter) { return gutter->stacking.start; });

    std::vector<Junction> gutterJunctions;
    std::vector<size_t> junctionOfGutter;
    std::vector<size_t> gutterCounts;
    for (auto* gutter : gutters) {
        double ruleWidth = style.width(crossingAxis(axis), gutter->number);
        if (!gutterJunctions.empty() && gutter->stacking.start <= gutterJunctions.back().along.end) {
            auto& junction = gutterJunctions.back();
            junction.along.end = std::max(junction.along.end, gutter->stacking.end);
            junction.crossingRuleWidth = std::max(junction.crossingRuleWidth, ruleWidth);
            ++gutterCounts.back();
        } else {
            gutterJunctions.push_back({ gutter->stacking, false, false, true, ruleWidth });
            gutterCounts.push_back(1);
        }
        junctionOfGutter.push_back(gutterJunctions.size() - 1);
    }

    // A spanning item is kept clear by the size of the gap, wherever it was aligned to. That is no junction, only a cut.
    std::vector<Junction> cuts;
    std::vector<Range> blocked;
    for (auto* item : spanners) {
        cuts.push_back({ { item->box.start - lanes.stackingGap, item->box.start - lanes.stackingGap } });
        cuts.push_back({ { item->box.end + lanes.stackingGap, item->box.end + lanes.stackingGap } });
        if (!item->box.isEmpty())
            blocked.push_back(item->box);
    }
    sortAndMerge(blocked);
    std::ranges::sort(cuts, { }, [](auto& cut) { return cut.along.start; });

    // Both kinds in order, without the cuts that touch a junction or another cut.
    std::vector<Junction> junctions;
    std::vector<size_t> positionOfJunction;
    {
        size_t cut = 0;
        auto appendCutsUntil = [&](double end) {
            for (; cut < cuts.size() && cuts[cut].along.start < end; ++cut) {
                double position = cuts[cut].along.start;
                if (position <= extent.start || position >= extent.end)
                    continue;
                if (junctions.empty() || position > junctions.back().along.end)
                    junctions.push_back(cuts[cut]);
            }
        };
        for (auto& junction : gutterJunctions) {
            appendCutsUntil(junction.along.start);
            positionOfJunction.push_back(junctions.size());
            junctions.push_back(junction);
        }
        appendCutsUntil(std::numeric_limits<double>::infinity());
    }

    auto visibleItems = style.visibleItems(axis);
    std::vector<Range> visible;
    if (visibleItems == VisibleItems::Between)
        visible = intersection(tracks[gap].occupied, tracks[gap + 1].occupied);
    // `around` asks for every part of the gap whether it is next to items. The space between two items of a track counts.
    auto isVisibleAsWhole = [&](Range along) {
        if (visibleItems != VisibleItems::Around)
            return visibleItems == VisibleItems::All;
        auto isFilled = [&](const Track& track) { return track.filled.start < along.end && track.filled.end > along.start; };
        return isFilled(tracks[gap]) || isFilled(tracks[gap + 1]);
    };

    // Asked from the start of the gap to its end.
    auto isBlocked = [&, next = size_t { 0 }](Range along) mutable {
        while (next < blocked.size() && blocked[next].end <= along.start)
            ++next;
        return next < blocked.size() && blocked[next].start < along.end;
    };

    std::vector<Part> parts;
    size_t nextVisible = 0;
    for (size_t i = 0; i <= junctions.size(); ++i) {
        Range along { i ? junctions[i - 1].along.end : extent.start, i < junctions.size() ? junctions[i].along.start : extent.end };
        if (i)
            junctions[i - 1].isBlocked = isBlocked(junctions[i - 1].along);
        Part part { along, isBlocked(along), { } };
        if (isVisibleAsWhole(along))
            part.visible.push_back(along);
        else {
            while (nextVisible < visible.size() && visible[nextVisible].end <= along.start)
                ++nextVisible;
            for (size_t j = nextVisible; j < visible.size() && visible[j].start < along.end; ++j)
                part.visible.push_back({ std::max(visible[j].start, along.start), std::min(visible[j].end, along.end) });
        }
        parts.push_back(std::move(part));
    }

    size_t gapCount = tracks.size() - 1;
    GapNumber number { lanes.isTrackReversed ? gapCount - 1 - gap : gap, gapCount };
    GapRule { axis, number, gapBetween(lanes.tracks[gap], lanes.tracks[gap + 1]), style, pieces }.append(parts, junctions);

    // Tell the gutters what they meet in this gap.
    auto breakBehavior = style.breakBehavior(axis);
    for (size_t i = 0; i < gutters.size(); ++i) {
        size_t position = positionOfJunction[junctionOfGutter[i]];
        auto& before = parts[position];
        auto& after = parts[position + 1];
        bool meetsRule = gutterCounts[junctionOfGutter[i]] > 1
            || (isPainted(before, breakBehavior) && before.visible.back().end == before.along.end)
            || (isPainted(after, breakBehavior) && after.visible.front().start == after.along.start);
        if (gutters[i]->track == gap)
            gutters[i]->meetsRuleAtEnd = meetsRule;
        else
            gutters[i]->meetsRuleAtStart = meetsRule;
    }
}

} // namespace

void appendPieces(const Lanes& lanes, const RuleStyle& style, std::vector<RulePiece>& pieces)
{
    if (lanes.tracks.empty())
        return;

    size_t gapCount = lanes.tracks.size() - 1;
    size_t spannedTrackCount = 0;
    for (auto& item : lanes.items)
        spannedTrackCount += item.endTrack - item.firstTrack;
    if (spannedTrackCount > maximumCellCount) {
        for (size_t gap = 0; gap < gapCount; ++gap) {
            GapNumber number { lanes.isTrackReversed ? gapCount - 1 - gap : gap, gapCount };
            GapRule { lanes.trackGapAxis, number, gapBetween(lanes.tracks[gap], lanes.tracks[gap + 1]), style, pieces }.append({ { lanes.stackingExtent, false, { lanes.stackingExtent } } }, { });
        }
        return;
    }

    auto tracks = collectTracks(lanes);

    std::vector<std::vector<const LanesItem*>> spanners(gapCount);
    for (auto& item : lanes.items) {
        for (size_t track = item.firstTrack; track < item.endTrack; ++track) {
            if (track + 1 < item.endTrack)
                spanners[track].push_back(&item);
        }
    }

    for (size_t gap = 0; gap < gapCount; ++gap)
        appendTrackGapRule(lanes, style, tracks, spanners[gap], gap, pieces);

    // The gutters between the items of a track. Every one of them is a gap of its own.
    auto gutterAxis = crossingAxis(lanes.trackGapAxis);
    auto junctionAt = [&](size_t gap, bool meetsRule) -> Junction {
        GapNumber number { lanes.isTrackReversed ? gapCount - 1 - gap : gap, gapCount };
        return { gapBetween(lanes.tracks[gap], lanes.tracks[gap + 1]), false, false, meetsRule, style.width(lanes.trackGapAxis, number) };
    };
    std::vector<Part> parts;
    for (size_t index = 0; index < tracks.size(); ++index) {
        auto along = lanes.tracks[index];
        parts.clear();
        parts.push_back({ along, false, { along } });
        for (auto& gutter : tracks[index].gutters) {
            std::optional<Junction> before;
            std::optional<Junction> after;
            if (index)
                before = junctionAt(index - 1, gutter.meetsRuleAtStart);
            if (index < gapCount)
                after = junctionAt(index, gutter.meetsRuleAtEnd);
            GapRule { gutterAxis, gutter.number, gutter.stacking, style, pieces }.append(parts, { }, before ? &*before : nullptr, after ? &*after : nullptr);
        }
    }
}

} // namespace GapRules
} // namespace Margen
