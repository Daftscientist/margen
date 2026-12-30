/*
 * Copyright (C) 2011, 2022 Apple Inc. All rights reserved.
 * Copyright (C) 2013-2017 Igalia S.L.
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
#include "RenderGrid.h"

#include "ContentWidthMeasurement.h"
#include "GridArea.h"
#include "GridLayoutFunctions.h"
#include "HitTestLocation.h"
#include "RenderChildIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include <WebCore/G4GridPositionsResolver.h>
#include <WebCore/RenderGridStageClients.h>
#include <WebCore/RenderGridStageState.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderGrid);

RenderGrid::RenderGrid(Element& element, Style::ComputedStyle&& style)
    : RenderBlock(Type::Grid, element, WTF::move(style), { })
    , m_grid(*this)
{
    ASSERT(isRenderGrid());
    // All of our children must be block level.
    setChildrenInline(false);
}

Element& RenderGrid::element() const
{
    return downcast<Element>(nodeForNonAnonymous());
}

RenderGrid::~RenderGrid() = default;

RenderGridStageBundle::RenderGridStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<RenderGridLayoutClient>())
    , paint(services.family<RenderGridPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout or paint
// operation is never replaced by a silent default.
static RenderGridStageBundle& renderGridStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<RenderGridStageBundle>>> bundles;
    static RenderGridStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<RenderGridStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

static RenderGridLayoutClient* renderGridLayoutClientIfAvailable(const RenderGrid& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderGridStageBundle(*services).layout.get() : nullptr;
}

static RenderGridLayoutClient& renderGridLayoutClient(const RenderGrid& renderer)
{
    auto* client = renderGridLayoutClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderGrid layout capability is unavailable");
    return *client;
}

static RenderGridPaintClient& renderGridPaintClient(const RenderGrid& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? renderGridStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderGrid paint capability is unavailable");
    return *client;
}

// A grid's baseline is the baseline of an item in its first (or last) row, so it exists only after layout
// has placed the items. In a context that never had a layout service no item was ever placed, and the
// truthful answer is "no baseline", the answer the layout half itself gives for a grid without placed
// items. A context whose layout service was detached while the tree lives still holds placed items and
// nothing is left that can read them: that is a lifetime violation (a layout service must outlive the
// renderers it laid out), and it stops instead of answering wrongly. A renderer that left its context
// cannot be told apart from one that never had one; that happens only while the tree itself is destroyed.
static RenderGridLayoutClient* renderGridLayoutClientForBaseline(const RenderGrid& renderer)
{
    if (auto* client = renderGridLayoutClientIfAvailable(renderer))
        return client;
    auto* services = renderStageServices(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(!services || !services->wasDetached(RenderStageKind::Layout), "RenderGrid baselines need the layout service that was detached");
    return nullptr;
}

// Forwarding members: the original signatures stay here (vtable slots); the bodies are
// RenderGrid::<name>Implementation in layout/algorithms/g5/g/RenderGridLayout.cpp and
// paint/g5/g/RenderGridPaint.cpp.

void RenderGrid::layoutBlock(RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight)
{
    renderGridLayoutClient(*this).layoutBlock(*this, relayoutChildren, pageLogicalHeight);
}

std::pair<LayoutUnit, LayoutUnit> RenderGrid::computeIntrinsicLogicalWidths() const
{
    ContentWidthMeasurement measurement { *this };
    return renderGridLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

void RenderGrid::layoutOutOfFlowBox(RenderBox& gridItem, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly)
{
    renderGridLayoutClient(*this).layoutOutOfFlowBox(*this, gridItem, relayoutChildren, fixedPositionObjectsOnly);
}

bool RenderGrid::willStretchItem(const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) const
{
    return renderGridLayoutClient(*this).willStretchItem(*this, item, containingAxis, mode);
}

LayoutRange RenderGrid::gridAreaRangeForOutOfFlow(const RenderBox& gridItem, Style::GridTrackSizingDirection direction) const
{
    return renderGridLayoutClient(*this).gridAreaRangeForOutOfFlow(*this, gridItem, direction);
}

bool RenderGrid::isChildEligibleForMarginTrim(Style::MarginTrimSide marginTrimSide, const RenderBox& gridItem) const
{
    return renderGridLayoutClient(*this).isChildEligibleForMarginTrim(*this, marginTrimSide, gridItem);
}

std::optional<LayoutUnit> RenderGrid::firstLineBaseline() const
{
    auto* client = renderGridLayoutClientForBaseline(*this);
    return client ? client->firstLineBaseline(*this) : std::nullopt;
}

std::optional<LayoutUnit> RenderGrid::lastLineBaseline() const
{
    auto* client = renderGridLayoutClientForBaseline(*this);
    return client ? client->lastLineBaseline(*this) : std::nullopt;
}

void RenderGrid::paintChildren(PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& forChild, bool usePrintRect)
{
    renderGridPaintClient(*this).paintChildren(*this, paintInfo, paintOffset, forChild, usePrintRect);
}

bool RenderGrid::isExtrinsicallySized() const
{
    auto& gridStyle = style();
    auto allTracksAreExtrinsicallySized = [&] {
        for (auto& column : gridStyle.gridTemplateColumns().sizes) {
            if (column.isContentSized())
                return false;
        }

        for (auto& row : gridStyle.gridTemplateRows().sizes) {
            if (row.isContentSized())
                return false;
        }
        return true;
    };

    // Since we currently only check if the grid's logical width is auto, it being
    // extrinsically sized in this regard depends on the formatting context it
    // participates in. For now we only check and allow if it participates in block
    // layout since that is simple.
    auto participatesInBlockLayout = [&] {
        auto* containingBlock = this->containingBlock();
        return containingBlock && containingBlock->isBlockContainer() && !containingBlock->childrenInline();
    };

    if (!gridStyle.logicalWidth().isAuto()
        || !participatesInBlockLayout()
        || !gridStyle.logicalHeight().isFixed()
        || !allTracksAreExtrinsicallySized()
        || gridStyle.aspectRatio().hasRatio()
        || isSubgrid()
        || isMasonry())
        return false;

    for (auto& gridItem : childrenOfType<RenderBox>(*this)) {
        // FIXME: If we do not need to perform item placement we should be able
        // to check any implicitly created tracks as well.
        if (!isPlacedWithinExtrinsicallySizedExplicitTracks(gridItem))
            return false;
    }

    return true;
}

LayoutUnit RenderGrid::contentBaselineOffsetForGridItem(const RenderBox& gridItem) const
{
    return m_contentBaselineOffsets.getOptional(gridItem).value_or(0_lu);
}

LayoutUnit RenderGrid::selfBaselineOffsetFromContentAlignedItems(const RenderBox& gridItem, Style::GridTrackSizingDirection alignmentContext) const
{
    return selfBaselineOffsetsFromContentAlignedItems(alignmentContext).getOptional(gridItem).value_or(0_lu);
}

StyleSelfAlignmentData RenderGrid::selfAlignmentForGridItem(const RenderBox& gridItem, LogicalBoxAxis containingAxis, StretchingMode stretchingMode, const Style::ComputedStyle* gridStyle) const
{
    // The items of a grid lanes container are aligned in the space that placement left after them.
    bool isStackingAxis = isMasonry(containingAxis);
    if (isStackingAxis) {
        // Without a layout service no item was ever placed.
        auto* layoutClient = renderGridLayoutClientIfAvailable(*this);
        if (!layoutClient || !layoutClient->isPlacedInStackingAxis(*this, gridItem))
            return { ItemPosition::Start };
    }

    if (CheckedPtr renderGrid = dynamicDowncast<RenderGrid>(gridItem); renderGrid && renderGrid->isSubgridInParentDirection(Style::gridTrackSizingDirection(containingAxis)))
        return { ItemPosition::Stretch, OverflowAlignment::Default };

    if (!gridStyle)
        gridStyle = &style();
    auto alignment = containingAxis == LogicalBoxAxis::Inline
        ? gridItem.style().justifySelf().resolve(gridStyle) : gridItem.style().alignSelf().resolve(gridStyle);

    if (alignment.isNormal() && isStackingAxis)
        alignment.setPosition(ItemPosition::FlexStart);
    else if (alignment.isNormal() && StretchingMode::Explicit != stretchingMode)
        alignment.setPosition(gridItem.isRenderReplaced() ? ItemPosition::Start : ItemPosition::Stretch);

    if (isStackingAxis) {
        // There is no baseline alignment in the stacking axis, the fallback alignment is used.
        if (alignment.position() == ItemPosition::Baseline)
            return { ItemPosition::SelfStart, OverflowAlignment::Safe };
        if (alignment.position() == ItemPosition::LastBaseline)
            return { ItemPosition::SelfEnd, OverflowAlignment::Safe };
    }
    // flex-start and flex-end follow the direction in which the items are stacked or the tracks are laid out.
    if (isFlowReversed(containingAxis)) {
        if (alignment.position() == ItemPosition::FlexStart)
            alignment.setPosition(ItemPosition::End);
        else if (alignment.position() == ItemPosition::FlexEnd)
            alignment.setPosition(ItemPosition::Start);
    }
    return alignment;
}

bool RenderGrid::selfAlignmentChangedToStretch(LogicalBoxAxis containingAxis, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle, const RenderBox& gridItem) const
{
    return selfAlignmentForGridItem(gridItem, containingAxis, StretchingMode::Normal, &oldStyle).position() != ItemPosition::Stretch
        && selfAlignmentForGridItem(gridItem, containingAxis, StretchingMode::Normal, &newStyle).position() == ItemPosition::Stretch;
}

bool RenderGrid::selfAlignmentChangedFromStretch(LogicalBoxAxis containingAxis, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle, const RenderBox& gridItem) const
{
    return selfAlignmentForGridItem(gridItem, containingAxis, StretchingMode::Normal, &oldStyle).position() == ItemPosition::Stretch
        && selfAlignmentForGridItem(gridItem, containingAxis, StretchingMode::Normal, &newStyle).position() != ItemPosition::Stretch;
}

void RenderGrid::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBlock::styleDidChange(diff, oldStyle);
    if (!oldStyle || diff != Style::DifferenceResult::Layout)
        return;

    m_intrinsicLogicalHeightsForRowSizingFirstPass.reset();
    const Style::ComputedStyle& newStyle = this->style();

    auto hasDifferentTrackSizes = [&newStyle, &oldStyle](Style::GridTrackSizingDirection direction) {
        return newStyle.gridTemplateList(direction).sizes != oldStyle->gridTemplateList(direction).sizes;
    };

    if (oldStyle->writingMode().isOrthogonal(newStyle.writingMode())) {
        for (auto& gridItem : childrenOfType<RenderGrid>(*this)) {
            if (gridItem.isSubgrid())
                gridItem.setNeedsItemPlacement();
        }
    }

    if (hasDifferentTrackSizes(Style::GridTrackSizingDirection::Columns) || hasDifferentTrackSizes(Style::GridTrackSizingDirection::Rows)) {
        for (auto& gridItem : childrenOfType<RenderBox>(*this))
            gridItem.setChildNeedsLayout();
    }

    bool alignItemsStretchChanged = [&]() {
        auto oldAlignItems = oldStyle->alignItems().resolve().position();
        auto newAlignItems = style().alignItems().resolve().position();
        return oldAlignItems != newAlignItems && (oldAlignItems == ItemPosition::Normal || newAlignItems == ItemPosition::Normal || oldAlignItems == ItemPosition::Stretch || newAlignItems == ItemPosition::Stretch);
    }();
    bool justifyItemsStretchChanged = [&]() {
        auto oldJustifyItems = oldStyle->justifyItems().resolve().position();
        auto newJustifyItems = style().justifyItems().resolve().position();
        return oldJustifyItems != newJustifyItems && (oldJustifyItems == ItemPosition::Normal || newJustifyItems == ItemPosition::Normal || oldJustifyItems == ItemPosition::Stretch || newJustifyItems == ItemPosition::Stretch);
    }();
    if (alignItemsStretchChanged || justifyItemsStretchChanged) {
        // Style changes on the grid container implying stretching (to-stretch) or
        // shrinking (from-stretch) require the affected items to be laid out again.
        // These logic only applies to 'stretch' since the rest of the alignment
        // values don't change the size of the box.
        // In any case, the items' overrideSize will be cleared and recomputed (if
        // necessary)  as part of the Grid layout logic, triggered by this style
        // change.
        for (auto& gridItem : childrenOfType<RenderBox>(*this)) {
            if (gridItem.isOutOfFlowPositioned())
                continue;

            if (selfAlignmentChangedToStretch(LogicalBoxAxis::Block, *oldStyle, newStyle, gridItem)
                || selfAlignmentChangedFromStretch(LogicalBoxAxis::Block, *oldStyle, newStyle, gridItem)
                || selfAlignmentChangedToStretch(LogicalBoxAxis::Inline, *oldStyle, newStyle, gridItem)
                || selfAlignmentChangedFromStretch(LogicalBoxAxis::Inline, *oldStyle, newStyle, gridItem)) {
                gridItem.setNeedsLayout();
            }
        }
    }

    auto subgridDidChange = this->subgridDidChange(*oldStyle);
    auto isSubgridWithIndependentFormattingContextChange = [&] {
        if (newStyle.gridTemplateRows().subgrid || newStyle.gridTemplateColumns().subgrid)
            return establishesIndependentFormattingContextIgnoringDisplayType(*oldStyle) != establishesIndependentFormattingContextIgnoringDisplayType(style());
        return false;
    };
    if (explicitGridDidResize(*oldStyle)
        || namedGridLinesDefinitionDidChange(*oldStyle)
        || implicitGridLinesDefinitionDidChange(*oldStyle)
        || oldStyle->gridAutoFlow() != style().gridAutoFlow()
        || style().gridTemplateColumns().autoRepeatSizes.size()
        || style().gridTemplateRows().autoRepeatSizes.size()
        || subgridDidChange == SubgridDidChange::Yes
        || isSubgridWithIndependentFormattingContextChange())
        setNeedsItemPlacement(subgridDidChange);
}

SubgridDidChange RenderGrid::subgridDidChange(const Style::ComputedStyle& oldStyle) const
{
    if (oldStyle.gridTemplateRows().subgrid != style().gridTemplateRows().subgrid
        || oldStyle.gridTemplateColumns().subgrid != style().gridTemplateColumns().subgrid)
        return SubgridDidChange::Yes;
    return SubgridDidChange::No;
}

bool RenderGrid::explicitGridDidResize(const Style::ComputedStyle& oldStyle) const
{
    auto& oldGridTemplateColumns = oldStyle.gridTemplateColumns();
    auto& oldGridTemplateRows = oldStyle.gridTemplateRows();
    auto& oldGridTemplateAreas = oldStyle.gridTemplateAreas();
    auto& newGridTemplateColumns = style().gridTemplateColumns();
    auto& newGridTemplateRows = style().gridTemplateRows();
    auto& newGridTemplateAreas = style().gridTemplateAreas();

    return oldGridTemplateColumns.sizes.size() != newGridTemplateColumns.sizes.size()
        || oldGridTemplateColumns.autoRepeatSizes.size() != newGridTemplateColumns.autoRepeatSizes.size()
        || oldGridTemplateRows.sizes.size() != newGridTemplateRows.sizes.size()
        || oldGridTemplateRows.autoRepeatSizes.size() != newGridTemplateRows.autoRepeatSizes.size()
        || oldGridTemplateAreas.map.columnCount != newGridTemplateAreas.map.columnCount
        || oldGridTemplateAreas.map.rowCount != newGridTemplateAreas.map.rowCount;
}

bool RenderGrid::namedGridLinesDefinitionDidChange(const Style::ComputedStyle& oldStyle) const
{
    return oldStyle.gridTemplateRows().namedLines.map != style().gridTemplateRows().namedLines.map
        || oldStyle.gridTemplateColumns().namedLines.map != style().gridTemplateColumns().namedLines.map;
}

bool RenderGrid::implicitGridLinesDefinitionDidChange(const Style::ComputedStyle& oldStyle) const
{
    auto& oldGridTemplateAreas = oldStyle.gridTemplateAreas();
    auto& newGridTemplateAreas = style().gridTemplateAreas();

    return oldGridTemplateAreas.implicitNamedGridRowLines != newGridTemplateAreas.implicitNamedGridRowLines
        || oldGridTemplateAreas.implicitNamedGridColumnLines != newGridTemplateAreas.implicitNamedGridColumnLines;
}

bool RenderGrid::canPerformSimplifiedLayout() const
{
    // We cannot perform a simplified layout if we need to position the items and we have some
    // positioned items to be laid out.
    if (currentGrid().needsItemsPlacement() && outOfFlowChildNeedsLayout())
        return false;

    return RenderBlock::canPerformSimplifiedLayout();
}

bool RenderGrid::isMasonry() const
{
    return areMasonryRows() || areMasonryColumns();
}

// Masonry Spec Section 2
// "If masonry is specified for both grid-template-columns and grid-template-rows, then the used value for grid-template-columns is none,
// and thus the inline axis will be the grid axis."
bool RenderGrid::isMasonry(Style::GridTrackSizingDirection direction) const
{
    if (style().display() != Style::DisplayType::BlockGridLanes && style().display() != Style::DisplayType::InlineGridLanes)
        return false;
    // `grid-lanes-direction: row` makes rows the lanes, so the items stack along the columns.
    if (auto lanesDirection = style().gridLanesDirection(); !lanesDirection.isNormal())
        return (direction == Style::GridTrackSizingDirection::Columns) == lanesDirection.isRow();
    return (direction == Style::GridTrackSizingDirection::Columns) == style().gridAutoFlow().isColumn();
}

GridLanesFlow RenderGrid::gridLanesFlow() const
{
    auto direction = style().gridLanesDirection();
    return {
        .isDense = style().gridLanesPack() == GridLanesPack::Dense || style().gridAutoFlow().isDense(),
        .isFillReversed = direction.isFillReversed(),
        .isTrackReversed = direction.isTrackReversed()
    };
}

bool RenderGrid::isPlacedWithinExtrinsicallySizedExplicitTracks(const RenderBox& gridItem) const
{
    auto& currentGrid = this->currentGrid();
    if (currentGrid.needsItemsPlacement())
        return false;

    auto& gridStyle = style();
    auto gridItemArea = currentGrid.gridItemArea(gridItem);
    auto& gridColumnSizes = gridStyle.gridTemplateColumns().sizes;
    if (gridItemArea.columns.endLine() > gridColumnSizes.size())
        return false;

    for (auto columnIndex : gridItemArea.columns) {
        if (gridColumnSizes[columnIndex].isContentSized())
            return false;
    }

    auto& gridRowSizes = gridStyle.gridTemplateRows().sizes;
    if (gridItemArea.rows.endLine() > gridRowSizes.size())
        return false;

    for (auto rowIndex : gridItemArea.rows) {
        if (gridRowSizes[rowIndex].isContentSized())
            return false;
    }
    return true;
}

void RenderGrid::setNeedsItemPlacement(SubgridDidChange subgridDidChange)
{
    if (currentGrid().needsItemsPlacement())
        return;

    currentGrid().setNeedsItemsPlacement(true);

    auto currentChild = this;
    while (currentChild && (subgridDidChange == SubgridDidChange::Yes || currentChild->isSubgridRows() || currentChild->isSubgridColumns())) {
        currentChild = dynamicDowncast<RenderGrid>(currentChild->parent());
        if (currentChild)
            currentChild->currentGrid().setNeedsItemsPlacement(true);
        subgridDidChange = SubgridDidChange::No;
    }
}

const Vector<LayoutUnit>& RenderGrid::trackSizesForComputedStyle(Style::GridTrackSizingDirection direction) const
{
    ASSERT(m_resolvedTrackList.isValid);
    return m_resolvedTrackList.sizes(direction);
}

void RenderGrid::setResolvedTrackSizes(Vector<LayoutUnit>&& columnSizes, Vector<LayoutUnit>&& rowSizes)
{
    ASSERT(!m_resolvedTrackList.isValid);
    m_resolvedTrackList.columnSizes = WTF::move(columnSizes);
    m_resolvedTrackList.rowSizes = WTF::move(rowSizes);
    m_resolvedTrackList.isValid = true;
}

bool RenderGrid::isSubgrid() const
{
    return isSubgrid(Style::GridTrackSizingDirection::Rows) || isSubgrid(Style::GridTrackSizingDirection::Columns);
}

bool RenderGrid::canBeSubgrid(Style::GridTrackSizingDirection direction) const
{
    // If the grid container is forced to establish an independent formatting
    // context (like contain layout, or position:absolute), then the used value
    // of grid-template-rows/columns is 'none' and the container is not a subgrid.
    // https://drafts.csswg.org/css-grid-2/#subgrid-listing
    if (establishesIndependentFormattingContextIgnoringDisplayType(style()))
        return false;
    if (isExcludedFromNormalLayout())
        return false;
    return style().gridTemplateList(direction).subgrid;
}

bool RenderGrid::isSubgrid(Style::GridTrackSizingDirection direction) const
{
    if (!canBeSubgrid(direction))
        return false;
    auto* renderGrid = dynamicDowncast<RenderGrid>(parent());
    if (!renderGrid)
        return false;
    // The stacking axis of a grid lanes container has no tracks to inherit.
    return !renderGrid->isMasonry(GridLayoutFunctions::flowAwareDirectionForParent(*this, *renderGrid, direction));
}

bool RenderGrid::isSubgridInParentDirection(Style::GridTrackSizingDirection parentDirection) const
{
    auto* renderGrid = dynamicDowncast<RenderGrid>(parent());
    if (!renderGrid)
        return false;
    auto direction = GridLayoutFunctions::flowAwareDirectionForGridItem(*renderGrid, *this, parentDirection);
    return isSubgrid(direction);
}

bool RenderGrid::isSubgridOf(Style::GridTrackSizingDirection direction, const RenderGrid& ancestor) const
{
    if (!isSubgrid(direction))
        return false;
    if (parent() == &ancestor)
        return true;

    auto& parentGrid = *downcast<RenderGrid>(parent());
    auto parentDirection = GridLayoutFunctions::flowAwareDirectionForParent(parentGrid, *this, direction);
    return parentGrid.isSubgridOf(parentDirection, ancestor);
}

const Grid& RenderGrid::currentGrid() const
{
    return m_grid.m_currentGrid;
}

Grid& RenderGrid::currentGrid()
{
    return m_grid.m_currentGrid;
}

LayoutOptionalOutsets RenderGrid::allowedLayoutOverflow() const
{
    LayoutOptionalOutsets allowance = RenderBox::allowedLayoutOverflow();
    if (m_offsetBetweenColumns.positionOffset < 0)
        allowance.setStart(-m_offsetBetweenColumns.positionOffset, writingMode());

    if (m_offsetBetweenRows.positionOffset < 0) {
        if (isHorizontalWritingMode())
            allowance.setTop(-m_offsetBetweenRows.positionOffset);
        else
            allowance.setLeft(-m_offsetBetweenRows.positionOffset);
    }

    return allowance;
}

unsigned RenderGrid::numTracks(Style::GridTrackSizingDirection direction) const
{
    // Due to limitations in our internal representation, we cannot know the number of columns from
    // currentGrid *if* there is no row (because currentGrid would be empty). That's why in that case we need
    // to get it from the style. Note that we know for sure that there aren't any implicit tracks,
    // because not having rows implies that there are no "normal" grid items (out-of-flow grid items are
    // not stored in currentGrid).
    ASSERT(!currentGrid().needsItemsPlacement());
    if (direction == Style::GridTrackSizingDirection::Rows)
        return currentGrid().numTracks(Style::GridTrackSizingDirection::Rows);

    // FIXME: This still requires knowledge about currentGrid internals.
    return currentGrid().numTracks(Style::GridTrackSizingDirection::Rows)
        ? currentGrid().numTracks(Style::GridTrackSizingDirection::Columns)
        : Style::G4GridPositionsResolver::explicitGridCount(*this, Style::GridTrackSizingDirection::Columns);
}

bool RenderGrid::hitTestChildren(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& adjustedLocation, HitTestAction hitTestAction)
{
    if (hitTestAction != HitTestAction::Foreground)
        return false;

    LayoutPoint scrolledOffset = hasNonVisibleOverflow() ? adjustedLocation - toLayoutSize(scrollPosition()) : adjustedLocation;

    Vector<RenderBox*> reversedOrderIteratorForHitTesting;
    for (auto* gridItem = currentGrid().orderIterator().first(); gridItem; gridItem = currentGrid().orderIterator().next()) {
        if (gridItem->isOutOfFlowPositioned())
            continue;
        reversedOrderIteratorForHitTesting.append(gridItem);
    }
    reversedOrderIteratorForHitTesting.reverse();

    for (auto* gridItem : reversedOrderIteratorForHitTesting) {
        if (gridItem->hasSelfPaintingLayer())
            continue;
        auto location = flipForWritingModeForChild(*gridItem, scrolledOffset);
        if (gridItem->hitTest(request, result, locationInContainer, location)) {
            updateHitTestResult(result, flipForWritingMode(toLayoutPoint(locationInContainer.point() - adjustedLocation)));
            return true;
        }
    }

    return false;
}

ASCIILiteral RenderGrid::renderName() const
{
    if (isFloating())
        return "RenderGrid (floating)"_s;
    if (isOutOfFlowPositioned())
        return "RenderGrid (positioned)"_s;
    if (isAnonymous())
        return "RenderGrid (generated)"_s;
    if (isRelativelyPositioned())
        return "RenderGrid (relative positioned)"_s;
    return "RenderGrid"_s;
}

bool RenderGrid::computeGridPositionsForOutOfFlowGridItem(const RenderBox& gridItem, Style::GridTrackSizingDirection direction, int& startLine, bool& startIsAuto, int& endLine, bool& endIsAuto) const
{
    ASSERT(gridItem.isOutOfFlowPositioned());
    int lastLine = numTracks(direction);
    auto span = Style::G4GridPositionsResolver::resolveGridPositionsFromStyle(*this, gridItem, direction);
    if (span.isIndefinite())
        return false;

    unsigned explicitStart = currentGrid().explicitGridStart(direction);
    startLine = span.untranslatedStartLine() + explicitStart;
    endLine = span.untranslatedEndLine() + explicitStart;
    startIsAuto = gridItem.style().gridItemStart(direction).isAuto() || startLine < 0 || startLine > lastLine;
    endIsAuto = gridItem.style().gridItemEnd(direction).isAuto() || endLine < 0 || endLine > lastLine;
    return true;
}

GridSpan RenderGrid::gridSpanForOutOfFlowGridItem(const RenderBox& gridItem, Style::GridTrackSizingDirection direction) const
{
    int lastLine = numTracks(direction);
    int startLine, endLine;
    bool startIsAuto, endIsAuto;
    if (!computeGridPositionsForOutOfFlowGridItem(gridItem, direction, startLine, startIsAuto, endLine, endIsAuto))
        return GridSpan::translatedDefiniteGridSpan(0, lastLine);
    return GridSpan::translatedDefiniteGridSpan(startIsAuto ? 0 : startLine, endIsAuto ? lastLine : endLine);
}

GridSpan RenderGrid::gridSpanForGridItem(const RenderBox& gridItem, Style::GridTrackSizingDirection direction) const
{
    RenderGrid* renderGrid = downcast<RenderGrid>(gridItem.parent());
    // |direction| is specified relative to this grid, switch it if |gridItem|'s direct parent grid
    // is using a different writing mode.
    direction = GridLayoutFunctions::flowAwareDirectionForGridItem(*this, *renderGrid, direction);
    GridSpan span = gridItem.isOutOfFlowPositioned() ? renderGrid->gridSpanForOutOfFlowGridItem(gridItem, direction) : renderGrid->currentGrid().gridItemSpan(gridItem, direction);

    while (renderGrid != this) {
        RenderGrid* parent = downcast<RenderGrid>(renderGrid->parent());

        bool isSubgrid = renderGrid->isSubgrid(direction);

        direction = GridLayoutFunctions::flowAwareDirectionForGridItem(*parent, *renderGrid, direction);

        GridSpan parentSpan = renderGrid->isOutOfFlowPositioned() ? parent->gridSpanForOutOfFlowGridItem(*renderGrid, direction) :  parent->currentGrid().gridItemSpan(*renderGrid, direction);
        if (isSubgrid)
            span.translateTo(parentSpan, GridLayoutFunctions::isSubgridReversedDirection(*parent, direction, *renderGrid));
        else
            span = parentSpan;
        renderGrid = parent;
    }
    return span;
}

RenderGrid::GridWrapper::GridWrapper(RenderGrid& renderGrid)
    : m_layoutGrid(renderGrid)
{ }

void RenderGrid::GridWrapper::resetCurrentGrid() const
{
    m_currentGrid = std::ref(const_cast<Grid&>(m_layoutGrid));
}

} // namespace WebCore
