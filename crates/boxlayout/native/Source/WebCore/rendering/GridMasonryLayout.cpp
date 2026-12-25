/*
 * Copyright (C) 2022 Apple Inc. All rights reserved.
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
#include "GridMasonryLayout.h"

#include "GridLayoutFunctions.h"
#include "RenderBoxInlines.h"
#include "RenderGrid.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleFlowTolerance.h"
#include <WebCore/G4GridPositionsResolver.h>
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "WritingMode.h"
#include <algorithm>
#include <ranges>

namespace WebCore {

void GridMasonryLayout::clearPlacement()
{
    m_gridContentSize = 0;
    m_placedItems.clear();
    m_alignmentAreas.clear();
}

void GridMasonryLayout::initializeMasonry(unsigned gridAxisTracks, Style::GridTrackSizingDirection masonryAxisDirection)
{
    // Reset global variables as they may contain state from previous runs of Masonry.
    m_masonryAxisDirection = masonryAxisDirection;
    m_masonryAxisGridGap = m_renderGrid->gridGap(m_masonryAxisDirection);
    m_gridAxisTracksCount = gridAxisTracks;
    m_flow = m_renderGrid->gridLanesFlow();
    clearPlacement();

    m_renderGrid->currentGrid().setupGridForMasonryLayout();
    m_renderGrid->populateExplicitGridAndOrderIterator();

    resizeAndResetRunningPositions();
}

void GridMasonryLayout::performMasonryPlacement(const GridTrackSizingAlgorithm& algorithm, unsigned gridAxisTracks, Style::GridTrackSizingDirection masonryAxisDirection, GridMasonryLayout::MasonryLayoutPhase layoutPhase)
{
    initializeMasonry(gridAxisTracks, masonryAxisDirection);

    m_renderGrid->populateGridPositionsForDirection(algorithm, Style::GridTrackSizingDirection::Columns);
    m_renderGrid->populateGridPositionsForDirection(algorithm, Style::GridTrackSizingDirection::Rows);

    // 2.3 Masonry Layout Algorithm
    // https://drafts.csswg.org/css-grid-3/#masonry-layout-algorithm
    
    // placeItem() will modify the m_autoFlowNextCursor, so m_autoFlowNextCursor needs to be reset.
    m_autoFlowNextCursor = 0;
    m_placementTolerance = computePlacementTolerance(algorithm);

    placeMasonryItems(algorithm, layoutPhase);
}

void GridMasonryLayout::resizeAndResetRunningPositions()
{
    m_runningPositions.fill(LayoutUnit(), m_gridAxisTracksCount);
    m_openings.clear();
    m_openings.resize(m_flow.isDense ? m_gridAxisTracksCount : 0);
}

void GridMasonryLayout::placeMasonryItems(const GridTrackSizingAlgorithm& algorithm, GridMasonryLayout::MasonryLayoutPhase layoutPhase)
{
    if (!m_gridAxisTracksCount)
        return;

    auto& grid = m_renderGrid->currentGrid();
    for (CheckedPtr gridItem = grid.orderIterator().first(); gridItem; gridItem = grid.orderIterator().next()) {
        if (grid.orderIterator().shouldSkipChild(*gridItem))
            continue;

        placeItem(algorithm, *gridItem, layoutPhase);
    }
}

// https://drafts.csswg.org/css-grid-3/#grid-lanes-layout-algorithm
void GridMasonryLayout::placeItem(const GridTrackSizingAlgorithm& algorithm, RenderBox& gridItem, GridMasonryLayout::MasonryLayoutPhase layoutPhase)
{
    bool hasDefinitePosition = hasDefiniteGridAxisPosition(gridItem, gridAxisDirection());
    auto span = hasDefinitePosition ? flowSpanForDefiniteGridAxisItem(gridItem) : flowSpanForAutoPlacedItem(gridItem);
    auto placement = ItemPlacement { span, maxRunningPositionForSpan(span) };

    layoutItemInTracks(algorithm, gridItem, span, layoutPhase);

    auto itemSize = masonryAxisMarginBoxForItem(gridItem);
    if (auto opening = findOpeningForItem(algorithm, placement, itemSize, hasDefinitePosition))
        placement = *opening;
    else if (!hasDefinitePosition)
        m_autoFlowNextCursor = span.end() % m_gridAxisTracksCount;

    auto itemEnd = placement.start + itemSize;
    m_renderGrid->currentGrid().insert(gridItem, masonryGridAreaFromGridAxisSpan(gridAxisSpanFromFlowSpan(placement.span)));
    occupyTracks(placement, itemSize);
    m_placedItems.append({ gridItem, placement.span, placement.start, itemEnd });
    m_gridContentSize = std::max(m_gridContentSize, itemEnd);
}

GridMasonryLayout::FlowSpan GridMasonryLayout::flowSpanFromGridAxisSpan(const GridSpan& span) const
{
    ASSERT(span.endLine() <= m_gridAxisTracksCount);
    return { m_flow.isTrackReversed ? m_gridAxisTracksCount - span.endLine() : span.startLine(), span.integerSpan() };
}

GridSpan GridMasonryLayout::gridAxisSpanFromFlowSpan(FlowSpan span) const
{
    auto startLine = m_flow.isTrackReversed ? m_gridAxisTracksCount - span.end() : span.start;
    return GridSpan::translatedDefiniteGridSpan(startLine, startLine + span.length);
}

GridMasonryLayout::FlowSpan GridMasonryLayout::flowSpanForDefiniteGridAxisItem(const RenderBox& gridItem) const
{
    auto itemSpan = m_renderGrid->currentGrid().gridItemSpan(gridItem, gridAxisDirection());
    ASSERT(!itemSpan.isIndefinite());
    itemSpan.translate(m_renderGrid->currentGrid().explicitGridStart(gridAxisDirection()));
    itemSpan.clamp(m_gridAxisTracksCount);
    return flowSpanFromGridAxisSpan(itemSpan);
}

LayoutUnit GridMasonryLayout::calculateMasonryIntrinsicLogicalWidth(RenderBox& gridItem, GridMasonryLayout::MasonryLayoutPhase layoutPhase)
{
    switch (layoutPhase) {
    case MasonryLayoutPhase::MinContentPhase:
        return gridItem.computeSizingKeywordLogicalWidthUsing(CSS::Keyword::MinContent { }, { }, gridItem.borderAndPaddingLogicalWidth());
    case MasonryLayoutPhase::MaxContentPhase:
        return gridItem.computeSizingKeywordLogicalWidthUsing(CSS::Keyword::MaxContent { }, { }, gridItem.borderAndPaddingLogicalWidth());
    case MasonryLayoutPhase::LayoutPhase:
        ASSERT_NOT_REACHED();
        return { };
    }

    return { };
}

void GridMasonryLayout::setItemContainingBlockToGridArea(const GridTrackSizingAlgorithm& algorithm, RenderBox& gridItem)
{
    CheckedPtr<RenderGrid> containingBlock = dynamicDowncast<RenderGrid>(gridItem.containingBlock());
    if (!containingBlock) {
        ASSERT_NOT_REACHED();
        return;
    }

    // FIXME: We need to set both axes here because RenderGrid sets and expects them all over the place.
    // Ideally we untangle all that and only set the grid axis that we need. webkit.org/b/305136
    auto direction = gridAxisDirection();
    if (direction == Style::GridTrackSizingDirection::Columns) {
        gridItem.setGridAreaContentLogicalWidth(algorithm.gridAreaBreadthForGridItem(gridItem, direction));
        gridItem.setGridAreaContentLogicalHeight(containingBlock->availableLogicalHeightForContentBox());
    } else {
        gridItem.setGridAreaContentLogicalHeight(algorithm.gridAreaBreadthForGridItem(gridItem, direction));
        gridItem.setGridAreaContentLogicalWidth(containingBlock->contentBoxLogicalWidth());
    }

    // The width of a subgrid with the rows of this grid can depend on the size of these rows, which are only known now.
    if (CheckedPtr subgrid = dynamicDowncast<RenderGrid>(gridItem); subgrid && subgrid->isSubgridRows())
        subgrid->invalidateContentLogicalWidths();

    // FIXME(249230): Try to cache masonry layout sizes
    gridItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
}

void GridMasonryLayout::layoutItemInTracks(const GridTrackSizingAlgorithm& algorithm, RenderBox& gridItem, FlowSpan span, GridMasonryLayout::MasonryLayoutPhase layoutPhase)
{
    auto shouldOverrideLogicalWidth = [&](RenderBox& gridItem, GridMasonryLayout::MasonryLayoutPhase layoutPhase) {
        if (layoutPhase == MasonryLayoutPhase::LayoutPhase)
            return false;

        if (!(gridItem.style().logicalWidth().isAuto() || gridItem.style().logicalWidth().isPercent()))
            return false;

        ASSERT(m_renderGrid->isMasonry(Style::GridTrackSizingDirection::Columns));

        if (gridItem.style().writingMode().isOrthogonal(m_renderGrid->style().writingMode()))
            return false;

        return true;
    };

    // The sizing algorithm and subgrids read the tracks of the item from its area in the grid.
    m_renderGrid->currentGrid().setGridItemArea(gridItem, masonryGridAreaFromGridAxisSpan(gridAxisSpanFromFlowSpan(span)));
    setItemContainingBlockToGridArea(algorithm, gridItem);
    stretchToTracksIfWidthDependsOnHeight(gridItem);
    if (shouldOverrideLogicalWidth(gridItem, layoutPhase))
        gridItem.setOverridingBorderBoxLogicalWidth(calculateMasonryIntrinsicLogicalWidth(gridItem, layoutPhase));
    gridItem.layoutIfNeeded();
}

// Items are stretched to their tracks after the placement. If the item has an aspect ratio, the stretched size also
// changes its size in the stacking axis, so it is needed now.
void GridMasonryLayout::stretchToTracksIfWidthDependsOnHeight(RenderBox& gridItem) const
{
    auto itemBlockAxis = GridLayoutFunctions::flowAwareDirectionForGridItem(m_renderGrid, gridItem, Style::GridTrackSizingDirection::Rows);
    if (itemBlockAxis != gridAxisDirection() || !gridItem.style().aspectRatio().hasRatio() || !gridItem.style().logicalWidth().isAuto()
        || !m_renderGrid->willStretchItem(gridItem, Style::logicalAxis(itemBlockAxis)))
        return;

    auto areaSize = GridLayoutFunctions::overridingContainingBlockContentSizeForGridItem(gridItem, itemBlockAxis);
    if (!areaSize || !*areaSize)
        return;
    auto stretchedSize = GridLayoutFunctions::availableAlignmentSpaceForGridItemBeforeStretching(m_renderGrid, areaSize->value(), gridItem, Style::GridTrackSizingDirection::Rows);
    gridItem.setOverridingBorderBoxLogicalHeight(gridItem.constrainLogicalHeightByMinMax(stretchedSize, std::nullopt));
}

LayoutUnit GridMasonryLayout::masonryAxisMarginBoxForItem(const RenderBox& gridItem)
{
    LayoutUnit marginBoxSize;
    if (m_masonryAxisDirection == Style::GridTrackSizingDirection::Rows) {
        if (GridLayoutFunctions::isOrthogonalGridItem(m_renderGrid, gridItem))
            marginBoxSize = gridItem.isHorizontalWritingMode() ? gridItem.borderBoxWidth() + gridItem.horizontalMarginExtent() : gridItem.borderBoxHeight() + gridItem.verticalMarginExtent();
        else
            marginBoxSize = gridItem.logicalHeight() + gridItem.marginLogicalHeight();

    } else {
        if (GridLayoutFunctions::isOrthogonalGridItem(m_renderGrid, gridItem))
            marginBoxSize = gridItem.isHorizontalWritingMode() ? gridItem.borderBoxHeight() + gridItem.verticalMarginExtent() : gridItem.borderBoxWidth() + gridItem.horizontalMarginExtent();
        else
            marginBoxSize = gridItem.logicalWidth() + gridItem.marginLogicalWidth();
    }
    return marginBoxSize;
}

// The item and the gap after it. Negative margins can cancel both, but they never move the items after this one
// back over the items before it.
LayoutUnit GridMasonryLayout::spaceTakenByItem(LayoutUnit itemSize) const
{
    return std::max(0_lu, itemSize + m_masonryAxisGridGap);
}

void GridMasonryLayout::occupyTracks(ItemPlacement placement, LayoutUnit itemSize)
{
    auto nextItemStart = placement.start + spaceTakenByItem(itemSize);
    for (unsigned track = placement.span.start; track < placement.span.end(); ++track) {
        auto& runningPosition = m_runningPositions[track];

        if (placement.start >= runningPosition) {
            if (m_flow.isDense && placement.start > runningPosition)
                m_openings[track].append({ runningPosition, placement.start });
            runningPosition = nextItemStart;
            continue;
        }

        // The item was packed into an opening of this track: what is left of it is before and after the item.
        auto& openings = m_openings[track];
        auto index = openings.findIf([&](auto& opening) { return opening.start <= placement.start && nextItemStart <= opening.end; });
        ASSERT(index != notFound);
        if (index == notFound)
            continue;
        auto opening = openings[index];
        openings.removeAt(index);
        if (nextItemStart < opening.end)
            openings.insert(index, { nextItemStart, opening.end });
        if (opening.start < placement.start)
            openings.insert(index, { opening.start, placement.start });
    }
}

LayoutUnit GridMasonryLayout::maxRunningPositionForSpan(FlowSpan span) const
{
    LayoutUnit maxPosition;
    for (unsigned track = span.start; track < span.end(); ++track)
        maxPosition = std::max(maxPosition, m_runningPositions[track]);
    return maxPosition;
}

LayoutUnit GridMasonryLayout::gridAxisContentBoxSize(const GridTrackSizingAlgorithm& algorithm) const
{
    if (gridAxisDirection() == Style::GridTrackSizingDirection::Columns)
        return m_renderGrid->contentBoxLogicalWidth();
    // The height of the container is only set after the placement. If it depends on the content, it is the size of the rows.
    if (auto definiteHeight = m_renderGrid->availableLogicalHeightForContentBox())
        return *definiteHeight;
    if (!m_gridAxisTracksCount)
        return { };
    return m_renderGrid->constrainContentBoxLogicalHeightByMinMax(usedSizeOfTracks(algorithm, { 0, m_gridAxisTracksCount }), { });
}

LayoutUnit GridMasonryLayout::computePlacementTolerance(const GridTrackSizingAlgorithm& algorithm) const
{
    // Percentages refer to the content box size in the grid axis.
    return m_renderGrid->style().flowTolerance().switchOn(
        [&](const CSS::Keyword::Normal&) -> LayoutUnit {
            // Normal resolves to 1em
            return LayoutUnit { m_renderGrid->style().computedFontSize() };
        },
        [&](const typename Style::FlowTolerance::Fixed& fixed) -> LayoutUnit {
            return LayoutUnit { fixed.resolveZoom(m_renderGrid->style().usedZoomForLength()) };
        },
        [&](const typename Style::FlowTolerance::Percentage& percentage) -> LayoutUnit {
            return Style::evaluate<LayoutUnit>(percentage, gridAxisContentBoxSize(algorithm));
        },
        [&](const typename Style::FlowTolerance::Calc& calc) -> LayoutUnit {
            return Style::evaluate<LayoutUnit>(calc, gridAxisContentBoxSize(algorithm), m_renderGrid->style().usedZoomForLength());
        },
        [](const CSS::Keyword::Infinite&) -> LayoutUnit {
            return LayoutUnit::max();
        }
    );
}

// The tracks that repeat(auto-fit) collapsed take no auto-placed items.
bool GridMasonryLayout::canAutoPlaceInTracks(FlowSpan span) const
{
    auto& grid = m_renderGrid->currentGrid();
    if (!grid.hasAutoRepeatEmptyTracks(gridAxisDirection()))
        return true;
    for (auto track : gridAxisSpanFromFlowSpan(span)) {
        if (grid.isEmptyAutoRepeatTrack(gridAxisDirection(), track))
            return false;
    }
    return true;
}

GridMasonryLayout::FlowSpan GridMasonryLayout::flowSpanForAutoPlacedItem(const RenderBox& item) const
{
    auto spanLength = std::min<unsigned>(Style::G4GridPositionsResolver::spanSizeForAutoPlacedItem(item, gridAxisDirection()), m_gridAxisTracksCount);

    Vector<ItemPlacement> candidates;
    auto highestPosition = LayoutUnit::max();
    for (unsigned track = 0; track + spanLength <= m_gridAxisTracksCount; ++track) {
        auto span = FlowSpan { track, spanLength };
        if (!canAutoPlaceInTracks(span))
            continue;
        auto position = maxRunningPositionForSpan(span);
        candidates.append({ span, position });
        highestPosition = std::min(highestPosition, position);
    }

    // Of the positions that are about as high as the highest one, take the first after the previous item,
    // else the first.
    auto lowestAcceptedPosition = highestPosition + m_placementTolerance;
    std::optional<FlowSpan> firstAccepted;
    for (auto& candidate : candidates) {
        if (candidate.start > lowestAcceptedPosition)
            continue;
        if (candidate.span.start >= m_autoFlowNextCursor)
            return candidate.span;
        if (!firstAccepted)
            firstAccepted = candidate.span;
    }

    // Without a candidate the item spans more tracks than any run of tracks that are not collapsed.
    return firstAccepted.value_or(FlowSpan { 0, spanLength });
}

LayoutUnit GridMasonryLayout::usedSizeOfTracks(const GridTrackSizingAlgorithm& algorithm, FlowSpan span) const
{
    auto gridAxisSpan = gridAxisSpanFromFlowSpan(span);
    auto& tracks = algorithm.tracks(gridAxisDirection());
    auto size = m_renderGrid->guttersSize(gridAxisDirection(), gridAxisSpan.startLine(), gridAxisSpan.integerSpan(), m_renderGrid->availableSpaceForGutters(gridAxisDirection()));
    for (auto track : gridAxisSpan)
        size += tracks[track]->baseSize();
    return size;
}

// The highest position before the running positions where the tracks are empty for the size of the item and
// the gap after it.
std::optional<LayoutUnit> GridMasonryLayout::firstOpeningPosition(FlowSpan span, LayoutUnit itemSize) const
{
    auto neededSize = spaceTakenByItem(itemSize);
    LayoutUnit position;
    while (true) {
        auto previousPosition = position;
        bool isInOpening = false;
        for (unsigned track = span.start; track < span.end(); ++track) {
            auto& openings = m_openings[track];
            auto index = openings.findIf([&](auto& opening) { return std::max(position, opening.start) + neededSize <= opening.end; });
            if (index == notFound)
                position = std::max(position, m_runningPositions[track]);
            else {
                position = std::max(position, openings[index].start);
                isInOpening = true;
            }
        }
        if (position == previousPosition)
            return isInOpening ? std::make_optional(position) : std::nullopt;
    }
}

// https://drafts.csswg.org/css-grid-3/#grid-lanes-layout-algorithm, the dense packing step.
std::optional<GridMasonryLayout::ItemPlacement> GridMasonryLayout::findOpeningForItem(const GridTrackSizingAlgorithm& algorithm, ItemPlacement placementAfterOtherItems, LayoutUnit itemSize, bool hasDefinitePosition) const
{
    if (!m_flow.isDense)
        return { };

    // Of two positions that are equally high the one in the earlier tracks wins.
    auto isPreferred = [&](std::optional<LayoutUnit> position, FlowSpan span) {
        return position && (*position < placementAfterOtherItems.start || (*position == placementAfterOtherItems.start && span.start < placementAfterOtherItems.span.start));
    };

    if (hasDefinitePosition) {
        auto position = firstOpeningPosition(placementAfterOtherItems.span, itemSize);
        return isPreferred(position, placementAfterOtherItems.span) ? std::make_optional(ItemPlacement { placementAfterOtherItems.span, *position }) : std::nullopt;
    }

    // The item keeps the size it was laid out with, so it only moves to tracks that are as wide.
    auto usedSize = usedSizeOfTracks(algorithm, placementAfterOtherItems.span);
    Vector<ItemPlacement> candidates;
    auto highestPosition = LayoutUnit::max();
    for (unsigned track = 0; track + placementAfterOtherItems.span.length <= m_gridAxisTracksCount; ++track) {
        auto span = FlowSpan { track, placementAfterOtherItems.span.length };
        if (!canAutoPlaceInTracks(span) || usedSizeOfTracks(algorithm, span) != usedSize)
            continue;
        auto position = firstOpeningPosition(span, itemSize);
        if (!isPreferred(position, span))
            continue;
        candidates.append({ span, *position });
        highestPosition = std::min(highestPosition, *position);
    }

    auto lowestAcceptedPosition = highestPosition + m_placementTolerance;
    for (auto& candidate : candidates) {
        if (candidate.start <= lowestAcceptedPosition)
            return candidate;
    }
    return { };
}

void GridMasonryLayout::computeAlignmentAreas(LayoutUnit stackingRangeEnd)
{
    // Dense packing places items before earlier ones.
    std::ranges::stable_sort(m_placedItems, [](auto& a, auto& b) { return a.start < b.start; });

    // Going back from the last item, the end of the free space in each track.
    Vector<LayoutUnit> freeSpaceEnds;
    freeSpaceEnds.fill(stackingRangeEnd, m_gridAxisTracksCount);
    m_alignmentAreas.clear();
    for (auto& placedItem : std::views::reverse(m_placedItems)) {
        auto end = LayoutUnit::max();
        for (unsigned track = placedItem.span.start; track < placedItem.span.end(); ++track)
            end = std::min(end, freeSpaceEnds[track]);
        for (unsigned track = placedItem.span.start; track < placedItem.span.end(); ++track)
            freeSpaceEnds[track] = placedItem.start - m_masonryAxisGridGap;

        auto area = AlignmentArea { placedItem.start, std::max(end, placedItem.end) };
        if (m_flow.isFillReversed)
            area = { m_gridContentSize - area.end, m_gridContentSize - area.start };
        m_alignmentAreas.set(*placedItem.item, area);
    }
}

std::optional<GridMasonryLayout::AlignmentArea> GridMasonryLayout::alignmentAreaForGridItem(const RenderBox& gridItem) const
{
    auto area = m_alignmentAreas.find(gridItem);
    if (area == m_alignmentAreas.end())
        return { };
    return area->value;
}

// The baseline of the first of the items, in the given order, that has one: one per track.
template<typename Baseline>
Vector<LayoutUnit> GridMasonryLayout::outermostBaselines(auto placedItems, NOESCAPE const Baseline& baselineOfItem) const
{
    Vector<LayoutUnit> baselines;
    Vector<bool> isTrackDone;
    isTrackDone.fill(false, m_gridAxisTracksCount);
    for (auto& placedItem : placedItems) {
        CheckedPtr item = placedItem.item.get();
        if (!item || GridLayoutFunctions::isOrthogonalGridItem(m_renderGrid, *item))
            continue;
        auto baseline = baselineOfItem(*item);
        if (!baseline)
            continue;
        bool isOutermost = false;
        for (unsigned track = placedItem.span.start; track < placedItem.span.end(); ++track) {
            if (isTrackDone[track])
                continue;
            isTrackDone[track] = true;
            isOutermost = true;
        }
        if (isOutermost)
            baselines.append(m_renderGrid->logicalTopForChild(*item) + *baseline);
    }
    return baselines;
}

std::optional<LayoutUnit> GridMasonryLayout::firstLineBaseline() const
{
    auto baselineOfItem = [](const RenderBox& item) { return item.firstLineBaseline(); };
    auto baselines = m_flow.isFillReversed
        ? outermostBaselines(std::views::reverse(m_placedItems), baselineOfItem)
        : outermostBaselines(std::views::all(m_placedItems), baselineOfItem);
    if (baselines.isEmpty())
        return { };
    return std::ranges::min(baselines);
}

std::optional<LayoutUnit> GridMasonryLayout::lastLineBaseline() const
{
    auto baselineOfItem = [](const RenderBox& item) { return item.lastLineBaseline(); };
    auto baselines = m_flow.isFillReversed
        ? outermostBaselines(std::views::all(m_placedItems), baselineOfItem)
        : outermostBaselines(std::views::reverse(m_placedItems), baselineOfItem);
    if (baselines.isEmpty())
        return { };
    return std::ranges::max(baselines);
}

inline Style::GridTrackSizingDirection GridMasonryLayout::gridAxisDirection() const
{
    // The masonry axis and grid axis can never be the same. 
    // They are always perpendicular to each other.
    return orthogonalDirection(m_masonryAxisDirection);
}

bool GridMasonryLayout::hasDefiniteGridAxisPosition(const RenderBox& gridItem, Style::GridTrackSizingDirection gridAxisDirection) const
{
    return !Style::G4GridPositionsResolver::resolveGridPositionsFromStyle(m_renderGrid, gridItem, gridAxisDirection).isIndefinite();
}

GridArea GridMasonryLayout::masonryGridAreaFromGridAxisSpan(const GridSpan& gridAxisSpan) const
{
    return m_masonryAxisDirection == Style::GridTrackSizingDirection::Rows
        ? GridArea { m_masonryAxisSpan, gridAxisSpan }
        : GridArea { gridAxisSpan, m_masonryAxisSpan };
}
} // end namespace WebCore
