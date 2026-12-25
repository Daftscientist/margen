// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Describes the tracks and items of a grid or grid lanes container to the code that works out the rules in the gaps.
// https://drafts.csswg.org/css-gaps-1/

#include "config.h"
#include "RenderGrid.h"

#include "GridArea.h"
#include "GridLayoutFunctions.h"
#include "GridLayoutWork.h"
#include "GridMasonryLayout.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include <WebCore/RenderGapRules.h>
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

using Margen::GapRules::GapAxis;
using Direction = Style::GridTrackSizingDirection;

static Margen::GapRules::Range range(LayoutUnit start, LayoutUnit end)
{
    return { start.toDouble(), end.toDouble() };
}

namespace {

// The tracks of one axis without the collapsed ones. What is left between two of them is one gap, however many tracks
// collapsed there.
struct TracksWithGaps {
    std::vector<Margen::GapRules::Range> tracks;
    // For every line of the grid the number of remaining tracks before it.
    Vector<size_t> trackIndexOfLine;
};

} // namespace

static TracksWithGaps tracksWithGaps(const Grid& grid, Direction direction, const Vector<LayoutUnit>& positions, const Vector<LayoutUnit>& sizes)
{
    TracksWithGaps result;
    result.tracks.reserve(sizes.size());
    result.trackIndexOfLine.reserveInitialCapacity(sizes.size() + 1);
    bool hasCollapsedTracks = grid.hasAutoRepeatEmptyTracks(direction);
    for (size_t i = 0; i < sizes.size(); ++i) {
        result.trackIndexOfLine.append(result.tracks.size());
        if (!hasCollapsedTracks || !grid.isEmptyAutoRepeatTrack(direction, i))
            result.tracks.push_back(range(positions[i], positions[i] + sizes[i]));
    }
    result.trackIndexOfLine.append(result.tracks.size());
    return result;
}

template<typename Function> static void forEachGridItem(Grid& grid, NOESCAPE const Function& function)
{
    auto& iterator = grid.orderIterator();
    for (CheckedPtr item = iterator.first(); item; item = iterator.next()) {
        if (!iterator.shouldSkipChild(*item))
            function(*item);
    }
}

void RenderGrid::updateGapRules()
{
    if (!GapRules::areNeeded(*this))
        return GapRules::clear(*this);

    auto tracksOf = [&](Direction direction) {
        return tracksWithGaps(currentGrid(), direction, positions(direction), computeResolvedTrackList(direction));
    };
    GapRuleStyle ruleStyle { style(), GapRuleStyle::Container::Other };
    std::vector<Margen::GapRules::RulePiece> pieces;

    if (!isMasonry()) {
        auto columns = tracksOf(Direction::Columns);
        auto rows = tracksOf(Direction::Rows);

        Margen::GapRules::Grid grid;
        forEachGridItem(currentGrid(), [&](auto& item) {
            auto columnSpan = currentGrid().gridItemSpan(item, Direction::Columns);
            auto rowSpan = currentGrid().gridItemSpan(item, Direction::Rows);
            if (columnSpan.endLine() >= columns.trackIndexOfLine.size() || rowSpan.endLine() >= rows.trackIndexOfLine.size())
                return;
            grid.items.push_back({
                columns.trackIndexOfLine[columnSpan.startLine()], columns.trackIndexOfLine[columnSpan.endLine()],
                rows.trackIndexOfLine[rowSpan.startLine()], rows.trackIndexOfLine[rowSpan.endLine()]
            });
        });
        grid.columns = WTF::move(columns.tracks);
        grid.rows = WTF::move(rows.tracks);
        Margen::GapRules::applyBreaks(grid, EnclosingBreaks { *this }.all());
        Margen::GapRules::appendPieces(grid, ruleStyle, pieces);
        return GapRules::set(*this, WTF::move(pieces));
    }

    auto stackingAxis = areMasonryRows() ? Direction::Rows : Direction::Columns;
    auto gridAxis = areMasonryRows() ? Direction::Columns : Direction::Rows;
    auto tracks = tracksOf(gridAxis);
    auto flow = gridLanesFlow();

    Margen::GapRules::Lanes lanes;
    lanes.trackGapAxis = gridAxis == Direction::Columns ? GapAxis::Column : GapAxis::Row;
    lanes.stackingGap = gridGap(stackingAxis).toDouble();
    lanes.isFillReversed = flow.isFillReversed;
    lanes.isTrackReversed = flow.isTrackReversed;

    // The rules between the tracks are as long as the space the items are aligned in: up to the end of the container if
    // that is where the free space goes to, and else up to the end of the last item.
    auto start = positions(stackingAxis)[0];
    auto contentSize = masonryLayout().gridContentSize();
    auto usedSize = contentSize;
    if (contentAlignment(stackingAxis).distribution() == ContentDistribution::Stretch)
        usedSize = std::max(usedSize, stackingAxis == Direction::Rows ? contentBoxLogicalHeight() : contentBoxLogicalWidth());
    lanes.stackingExtent = flow.isFillReversed ? range(start + contentSize - usedSize, start + contentSize) : range(start, start + usedSize);

    forEachGridItem(currentGrid(), [&](auto& item) {
        auto span = currentGrid().gridItemSpan(item, gridAxis);
        auto area = masonryLayout().alignmentAreaForGridItem(item);
        if (!area || span.endLine() >= tracks.trackIndexOfLine.size())
            return;
        auto box = GapRules::flowRelativeRect(*this, item.borderBoxRectInContainer());
        lanes.items.push_back({
            tracks.trackIndexOfLine[span.startLine()], tracks.trackIndexOfLine[span.endLine()],
            (start + (flow.isFillReversed ? area->end : area->start)).toDouble(),
            stackingAxis == Direction::Rows ? range(box.y(), box.maxY()) : range(box.x(), box.maxX()),
            stackingAxis == Direction::Rows ? range(box.x(), box.maxX()) : range(box.y(), box.maxY())
        });
    });
    lanes.tracks = WTF::move(tracks.tracks);
    Margen::GapRules::appendPieces(lanes, ruleStyle, pieces);
    GapRules::set(*this, WTF::move(pieces));
}

} // namespace WebCore
