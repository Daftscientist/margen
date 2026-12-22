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
#pragma once

#include "GridArea.h"
#include "GridTrackSizingAlgorithm.h"
#include "LayoutUnit.h"
#include "RenderBox.h"
#include <wtf/CheckedRef.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

namespace Style {
enum class GridTrackSizingDirection : bool;
}

class RenderGrid;

// How a grid lanes container (display: grid-lanes) fills its tracks.
struct GridLanesFlow {
    // Backfill the openings that items spanning several tracks leave before them.
    bool isDense { false };
    // Fill from the end edge of the stacking axis towards its start edge.
    bool isFillReversed { false };
    // Prefer the tracks at the end edge of the grid axis to those at its start edge.
    bool isTrackReversed { false };
};

class GridMasonryLayout {
public:
    GridMasonryLayout(RenderGrid& renderGrid)
        : m_renderGrid(renderGrid)
    {
    }

    enum class MasonryLayoutPhase : uint8_t {
        LayoutPhase,
        MinContentPhase,
        MaxContentPhase
    };

    // The part of the stacking axis an item is aligned in: its margin box and the gap that follows it.
    // The start edge of the stacking range (the first grid line of the stacking axis) is 0.
    struct AlignmentArea {
        LayoutUnit start;
        LayoutUnit end;
    };

    // Forgets the last placement. Until the next computeAlignmentAreas() no item has an alignment area, and
    // RenderGrid then treats every item as start-aligned in the stacking axis: how far an item can stretch
    // is only known once all the items are placed.
    void clearPlacement();

    void initializeMasonry(unsigned gridAxisTracks, Style::GridTrackSizingDirection masonryAxisDirection);
    void performMasonryPlacement(const GridTrackSizingAlgorithm&, unsigned gridAxisTracks, Style::GridTrackSizingDirection masonryAxisDirection, GridMasonryLayout::MasonryLayoutPhase);

    // https://drafts.csswg.org/css-grid-3/#stacking-axis-alignment
    // Computes the alignment area of every placed item. The last items of the tracks are aligned in the
    // space up to stackingRangeEnd, which is at least gridContentSize().
    void computeAlignmentAreas(LayoutUnit stackingRangeEnd);
    std::optional<AlignmentArea> alignmentAreaForGridItem(const RenderBox&) const;

    // https://drafts.csswg.org/css-grid-3/#masonry-baseline-alignment
    // The baselines of the container when its rows are the stacking axis: the highest baseline among the
    // first items of the tracks, and the lowest one among the last items. Items without a baseline of their
    // own are passed over. Only for use after computeAlignmentAreas().
    std::optional<LayoutUnit> firstLineBaseline() const;
    std::optional<LayoutUnit> lastLineBaseline() const;

    LayoutUnit gridContentSize() const { return m_gridContentSize; };
    LayoutUnit gridGap() const { return m_masonryAxisGridGap; };

private:
    // Tracks are numbered twice. The grid numbers them from its start edge. Placement numbers them in the
    // order in which it prefers them, which is the opposite one when the lanes are filled from the last
    // track. A "flow span" is a span of the second kind.
    struct FlowSpan {
        unsigned start;
        unsigned length;
        unsigned end() const { return start + length; }
    };

    // An empty part of a track that has items after it: [start, end) in the stacking axis. The gap after
    // the previous item is not part of it, the gap before the next item is.
    struct TrackOpening {
        LayoutUnit start;
        LayoutUnit end;
    };

    struct PlacedItem {
        SingleThreadWeakPtr<RenderBox> item;
        FlowSpan span;
        LayoutUnit start;
        LayoutUnit end;
    };

    struct ItemPlacement {
        FlowSpan span;
        LayoutUnit start;
    };

    FlowSpan flowSpanFromGridAxisSpan(const GridSpan&) const;
    GridSpan gridAxisSpanFromFlowSpan(FlowSpan) const;

    FlowSpan flowSpanForAutoPlacedItem(const RenderBox& item) const;
    FlowSpan flowSpanForDefiniteGridAxisItem(const RenderBox&) const;
    std::optional<ItemPlacement> findOpeningForItem(const GridTrackSizingAlgorithm&, ItemPlacement placementAfterOtherItems, LayoutUnit itemSize, bool hasDefinitePosition) const;
    std::optional<LayoutUnit> firstOpeningPosition(FlowSpan, LayoutUnit itemSize) const;
    LayoutUnit usedSizeOfTracks(const GridTrackSizingAlgorithm&, FlowSpan) const;
    bool canAutoPlaceInTracks(FlowSpan) const;
    LayoutUnit gridAxisContentBoxSize(const GridTrackSizingAlgorithm&) const;
    LayoutUnit computePlacementTolerance(const GridTrackSizingAlgorithm&) const;

    void placeMasonryItems(const GridTrackSizingAlgorithm&, GridMasonryLayout::MasonryLayoutPhase);
    void placeItem(const GridTrackSizingAlgorithm&, RenderBox&, GridMasonryLayout::MasonryLayoutPhase);
    void setItemContainingBlockToGridArea(const GridTrackSizingAlgorithm&, RenderBox&);
    void layoutItemInTracks(const GridTrackSizingAlgorithm&, RenderBox&, FlowSpan, GridMasonryLayout::MasonryLayoutPhase);
    void stretchToTracksIfWidthDependsOnHeight(RenderBox&) const;
    LayoutUnit calculateMasonryIntrinsicLogicalWidth(RenderBox&, GridMasonryLayout::MasonryLayoutPhase);

    void resizeAndResetRunningPositions();
    LayoutUnit masonryAxisMarginBoxForItem(const RenderBox& gridItem);
    LayoutUnit spaceTakenByItem(LayoutUnit itemSize) const;
    void occupyTracks(ItemPlacement, LayoutUnit itemSize);
    template<typename Baseline> Vector<LayoutUnit> outermostBaselines(auto placedItems, NOESCAPE const Baseline&) const;
    LayoutUnit maxRunningPositionForSpan(FlowSpan) const;
    inline Style::GridTrackSizingDirection NODELETE gridAxisDirection() const;

    bool hasDefiniteGridAxisPosition(const RenderBox& gridItem, Style::GridTrackSizingDirection masonryDirection) const;
    GridArea NODELETE masonryGridAreaFromGridAxisSpan(const GridSpan&) const;

    unsigned m_gridAxisTracksCount { 0 };

    // Both are indexed by flow track. The openings are only recorded for dense packing.
    Vector<LayoutUnit> m_runningPositions;
    Vector<Vector<TrackOpening>> m_openings;

    Vector<PlacedItem> m_placedItems;
    HashMap<SingleThreadWeakRef<const RenderBox>, AlignmentArea> m_alignmentAreas;
    const CheckedRef<RenderGrid> m_renderGrid;
    LayoutUnit m_masonryAxisGridGap;
    LayoutUnit m_gridContentSize;
    LayoutUnit m_placementTolerance; // The used value of fit-tolerance.

    Style::GridTrackSizingDirection m_masonryAxisDirection { };
    const GridSpan m_masonryAxisSpan = GridSpan::masonryAxisTranslatedDefiniteGridSpan();

    // The flow track after the last auto-placed item that was not packed into an opening.
    unsigned m_autoFlowNextCursor { 0 };
    GridLanesFlow m_flow;
};

} // end namespace WebCore
