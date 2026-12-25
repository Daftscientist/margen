/*
 * Copyright (C) 2011 Google Inc. All rights reserved.
 * Copyright (C) 2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// RenderFlexibleBox's layout half (G5 F): the flex container's layout pass around the flex formatting
// context, the layout of single flex items the formatting context asks for (main size, stretched cross
// size, block-axis content size), the overriding-size scopes, the first and last line baselines,
// intrinsic widths, the stretch and margin-trim questions, percentage resolution against a flex item
// and the flex-container queries other layout code asks. These are RenderFlexibleBox member definitions
// moved here unchanged from rendering/RenderFlexibleBox.cpp, which keeps the tree, the flex item list,
// the cached sizes, style change and hit testing. The members RenderFlexibleBox.cpp forwards are defined
// here as RenderFlexibleBox::<name>Implementation and reached through IntegratedRenderFlexibleBoxLayout
// (end of file); the private members only the flex formatting context and this file call keep their
// names.

#include "config.h"
#include "RenderFlexibleBox.h"

#include "BaselineAlignment.h"
#include "FontBaseline.h"
#include "HitTestResult.h"
#include "LayoutIntegrationFlexLayout.h"
#include "LayoutRepainter.h"
#include "LayoutUnit.h"
#include "LineClampUpdater.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include <WebCore/RenderGapRules.h>
#include "FlexFormattingContext.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderObjectEnums.h"
#include "RenderObjectInlines.h"
#include "RenderReplaced.h"
#include "RenderSVGRoot.h"
#include "RenderTable.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "WritingMode.h"
#include <WebCore/RenderFlexibleBoxStageClients.h>
#include <algorithm>
#include <limits>
#include <wtf/MathExtras.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/TypeCasts.h>

namespace WebCore {

// The integration with the flex formatting context for one request. LayoutIntegration::FlexLayout keeps no
// state of its own, only the container it works on, so the container does not hold one: holding it would make
// creating a flex container need layout code. FlexLayout takes a mutable container, also for its baseline
// queries, which do not change it.
static LayoutIntegration::FlexLayout flexLayoutFor(const RenderFlexibleBox& flexBox)
{
    return LayoutIntegration::FlexLayout { const_cast<RenderFlexibleBox&>(flexBox) };
}

// Flow-aware geometry helpers used only by RenderFlexibleBox; the rest of flex's geometry queries live in
// FlexFormattingUtils (internal to the flex formatting context).
static LayoutUnit crossAxisExtent(const RenderFlexibleBox& flexBox)
{
    return FlexFormattingUtils::isHorizontalFlow(flexBox) ? flexBox.borderBoxSize().height() : flexBox.borderBoxSize().width();
}

static LayoutUnit mainAxisContentExtentForFlexItemIncludingScrollbar(const RenderFlexibleBox& flexBox, const RenderBox& flexItem)
{
    return FlexFormattingUtils::isHorizontalFlow(flexBox) ? flexItem.contentBoxWidth() + flexItem.verticalScrollbarWidth() : flexItem.contentBoxHeight() + flexItem.horizontalScrollbarHeight();
}

static LayoutUnit computeFlexItemMarginValue(const RenderFlexibleBox& flexBox, const Style::MarginEdge& margin)
{
    // When resolving the margins, we use the content size for resolving percent and calc (for percents in calc expressions) margins.
    // Fortunately, percent margins are always computed with respect to the block's width, even for margin-top and margin-bottom.
    return Style::evaluateMinimum<LayoutUnit>(margin, flexBox.contentBoxLogicalWidth(), flexBox.style().usedZoomForLength());
}

static void updateFlexItemDirtyBitsBeforeLayout(bool relayoutFlexItem, RenderBox& flexItem)
{
    if (flexItem.isOutOfFlowPositioned())
        return;

    // FIXME: Technically percentage height objects only need a relayout if their percentage isn't going to be turned into
    // an auto value. Add a method to determine this, so that we can avoid the relayout.
    if (relayoutFlexItem || flexItem.hasRelativeLogicalHeight())
        flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
}

#define SET_OR_CLEAR_OVERRIDING_SIZE(box, SizeType, size)       \
    {                                                           \
        if (size)                                               \
            box.setOverridingBorderBoxLogical##SizeType(*size); \
        else                                                    \
            box.clearOverridingBorderBoxLogical##SizeType();    \
    }

// RAII class which defines a scope in which overriding sizes of a box are either:
//   1) replaced by other size in one axis if size is specified
//   2) cleared in both axis if size == std::nullopt
//
// In any case the previous overriding sizes are restored on destruction (in case of
// not having a previous value it's simply cleared).
RenderFlexibleBox::OverridingSizesScope::OverridingSizesScope(RenderBox& box, Axis axis, std::optional<LayoutUnit> size)
    : m_box(box)
    , m_axis(axis)
{
    ASSERT(!size || (axis != Axis::Both));
    if (axis == Axis::Both || axis == Axis::Inline) {
        m_previousOverridingBorderBoxLogicalWidth = box.overridingBorderBoxLogicalWidth();
        SET_OR_CLEAR_OVERRIDING_SIZE(m_box, Width, size);
    }
    if (axis == Axis::Both || axis == Axis::Block) {
        m_previousOverridingBorderBoxLogicalHeight = box.overridingBorderBoxLogicalHeight();
        SET_OR_CLEAR_OVERRIDING_SIZE(m_box, Height, size);
    }
}

RenderFlexibleBox::OverridingSizesScope::~OverridingSizesScope()
{
    if (m_axis == Axis::Inline || m_axis == Axis::Both)
        SET_OR_CLEAR_OVERRIDING_SIZE(m_box, Width, m_previousOverridingBorderBoxLogicalWidth);

    if (m_axis == Axis::Block || m_axis == Axis::Both)
        SET_OR_CLEAR_OVERRIDING_SIZE(m_box, Height, m_previousOverridingBorderBoxLogicalHeight);
}

// Sets m_inFlexItemIntrinsicWidthComputation and applies the container's definite
// cross size as the flex item's cross-axis override when applicable. Clears all
// overrides otherwise.
//
// When invalidateContentLogicalWidths is true, the flex item's preferred widths are
// invalidated so that min/maxContentLogicalWidthContribution() will recompute them with the
// cross-axis override in place. The destructor ASSERTs the dirty flag was consumed.
RenderFlexibleBox::ScopedCrossAxisOverrideForFlexItem::ScopedCrossAxisOverrideForFlexItem(const RenderFlexibleBox& flexBox, RenderBox& flexItem, InvalidateContentWidths invalidateContentWidths)
    : m_intrinsicWidthComputation(flexBox.m_inFlexItemIntrinsicWidthComputation, true)
#if ASSERT_ENABLED
    , m_flexItem(flexItem)
#endif
{
    if (FlexFormattingUtils::hasDefiniteCrossSizeForFlexItem(flexBox, flexItem)) {
        auto axis = FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(flexBox, flexItem) ? OverridingSizesScope::Axis::Block : OverridingSizesScope::Axis::Inline;
        m_overridingScope.emplace(flexItem, axis, FlexFormattingUtils::innerCrossSizeForFlexItem(flexBox, flexItem));
        if (invalidateContentWidths == InvalidateContentWidths::Yes) {
            flexItem.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
#if ASSERT_ENABLED
            m_didInvalidateContentLogicalWidths = true;
#endif
        }
    } else
        m_overridingScope.emplace(flexItem, OverridingSizesScope::Axis::Both);
}

RenderFlexibleBox::ScopedCrossAxisOverrideForFlexItem::~ScopedCrossAxisOverrideForFlexItem()
{
#if ASSERT_ENABLED
    if (m_didInvalidateContentLogicalWidths)
        ASSERT(!m_flexItem.hasInvalidContentLogicalWidths());
#endif
}

// Moves an item along the block axis of the container after the layout, which can put its content into another column.
static void moveFlexItemInBlockAxis(const RenderFlexibleBox& flexBox, RenderBox& item, LayoutUnit distance)
{
    if (!distance)
        return;
    if (flexBox.isHorizontalWritingMode())
        item.setY(item.y() + distance);
    else
        item.setX(item.x() + distance);
    item.markForPaginationRelayoutIfNeeded();
    item.layoutIfNeeded();
}

// The gaps along the block axis end where the columns that enclose the container are broken: the next line or item starts at
// the top of its column.
static void closeGapsAtBreaks(RenderFlexibleBox& flexBox, Vector<FlexFormattingContext::UsedFlexLine>& lines)
{
    EnclosingBreaks breaks { flexBox };
    if (!breaks || lines.isEmpty())
        return;

    LayoutUnit distanceOfEnd;
    LayoutUnit end;
    if (FlexFormattingUtils::isColumnFlow(flexBox)) {
        auto gap = FlexFormattingUtils::computeGap(flexBox, FlexFormattingUtils::GapType::BetweenItems);
        auto writingMode = flexBox.writingMode();
        auto logicalTop = [&](const RenderBox& item) { return (flexBox.isHorizontalWritingMode() ? item.y() : item.x()) - item.marginBefore(writingMode); };
        auto logicalBottom = [&](const RenderBox& item) { return (flexBox.isHorizontalWritingMode() ? item.y() + item.borderBoxHeight() : item.x() + item.borderBoxWidth()) + item.marginAfter(writingMode); };

        auto oldEnd = LayoutUnit::min();
        auto newEnd = LayoutUnit::min();
        for (auto& line : lines) {
            // From the top to the bottom, also if the items were placed the other way around.
            Vector<CheckedRef<RenderBox>> items = line.items;
            if (FlexFormattingUtils { flexBox }.isColumnOrRowReverse())
                items.reverse();
            LayoutUnit distance;
            for (size_t i = 0; i < items.size(); ++i) {
                CheckedRef item = items[i];
                if (i) {
                    auto start = logicalTop(item) + distance;
                    distance += breaks.startAfterGap(logicalBottom(items[i - 1]), start, gap) - start;
                }
                oldEnd = std::max(oldEnd, logicalBottom(item));
                moveFlexItemInBlockAxis(flexBox, item, distance);
                newEnd = std::max(newEnd, logicalBottom(item));
            }
        }
        distanceOfEnd = newEnd - oldEnd;
        end = newEnd;
    } else {
        auto gap = FlexFormattingUtils::computeGap(flexBox, FlexFormattingUtils::GapType::BetweenLines);
        bool isReversed = lines.size() > 1 && lines[1].crossStart < lines[0].crossStart;
        for (size_t i = 0; i < lines.size(); ++i) {
            auto lineAt = [&](size_t position) -> auto& { return lines[isReversed ? lines.size() - 1 - position : position]; };
            auto& line = lineAt(i);
            line.crossStart += distanceOfEnd;
            if (i) {
                auto start = breaks.startAfterGap(lineAt(i - 1).crossStart + lineAt(i - 1).crossSize, line.crossStart, gap);
                distanceOfEnd += start - line.crossStart;
                line.crossStart = start;
            }
            for (auto& item : line.items)
                moveFlexItemInBlockAxis(flexBox, item, distanceOfEnd);
            end = line.crossStart + line.crossSize;
        }
    }

    if (distanceOfEnd) {
        // A height that does not depend on the content stays what it is, and so does one that is too small for it.
        flexBox.setLogicalHeight(std::max(flexBox.logicalHeight() + distanceOfEnd, end + flexBox.borderAndPaddingAfter()));
        flexBox.updateLogicalHeight();
    }
}

// Works out the rules in the gaps between the items of a line and between the lines.
// https://drafts.csswg.org/css-gaps-1/
static void updateGapRules(RenderFlexibleBox& flexBox, const Vector<FlexFormattingContext::UsedFlexLine>& usedLines)
{
    if (usedLines.isEmpty() || !GapRules::areNeeded(flexBox))
        return GapRules::clear(flexBox);

    using Margen::GapRules::GapAxis;
    using Margen::GapRules::Range;

    bool isColumnFlow = FlexFormattingUtils::isColumnFlow(flexBox);
    bool isReversed = FlexFormattingUtils { flexBox }.isColumnOrRowReverse();
    auto marginBoxInMainAxis = [&](const RenderBox& item) -> Range {
        auto box = GapRules::flowRelativeRect(flexBox, item.borderBoxRectInContainer());
        auto writingMode = flexBox.writingMode();
        if (isColumnFlow)
            return { (box.y() - item.marginBefore(writingMode)).toDouble(), (box.maxY() + item.marginAfter(writingMode)).toDouble() };
        return { (box.x() - item.marginStart(writingMode)).toDouble(), (box.maxX() + item.marginEnd(writingMode)).toDouble() };
    };

    Margen::GapRules::FlexLines lines;
    lines.itemGapAxis = isColumnFlow ? GapAxis::Row : GapAxis::Column;
    if (isColumnFlow) {
        auto start = flexBox.borderAndPaddingBefore();
        lines.mainExtent = { start.toDouble(), (start + flexBox.contentBoxLogicalHeight()).toDouble() };
    } else {
        auto start = flexBox.borderAndPaddingStart();
        lines.mainExtent = { start.toDouble(), (start + flexBox.contentBoxLogicalWidth()).toDouble() };
    }
    for (auto& usedLine : usedLines) {
        Margen::GapRules::FlexLine line { { usedLine.crossStart.toDouble(), (usedLine.crossStart + usedLine.crossSize).toDouble() }, { } };
        for (size_t i = 1; i < usedLine.items.size(); ++i) {
            auto first = marginBoxInMainAxis(usedLine.items[i - 1]);
            auto second = marginBoxInMainAxis(usedLine.items[i]);
            // In a reversed container the items follow each other from the end to the start.
            if (isReversed)
                std::swap(first, second);
            line.gaps.push_back({ first.end, second.start });
        }
        lines.lines.push_back(WTF::move(line));
    }

    lines.breaks = EnclosingBreaks { flexBox }.all();

    std::vector<Margen::GapRules::RulePiece> pieces;
    Margen::GapRules::appendPieces(lines, GapRuleStyle { flexBox.style(), GapRuleStyle::Container::Other }, pieces);
    GapRules::set(flexBox, WTF::move(pieces));
}

void RenderFlexibleBox::layoutBlockImplementation(RelayoutChildren relayoutChildren, LayoutUnit)
{
    ASSERT(needsLayout());

    if (relayoutChildren == RelayoutChildren::No) {
        auto simplifiedLayoutScope = SetForScope(m_inSimplifiedLayout, true);
        if (simplifiedLayout())
            return;
    }

    LayoutRepainter repainter(*this);

    resetLogicalHeightBeforeLayoutIfNeeded();
    m_flexItemsWithCompletedLayout.clear();

    bool oldInLayout = m_inLayout;
    m_inLayout = true;

    if (!style().marginTrim().isNone())
        initializeMarginTrimState();

    clearFlexItemOverridingSizes();

    if (recomputeLogicalWidth())
        relayoutChildren = RelayoutChildren::Yes;

    LayoutUnit previousHeight = logicalHeight();
    setLogicalHeight(borderAndPaddingLogicalHeight() + scrollbarLogicalHeight());
    {
        auto lineClampUpdater = LineClampUpdater { *this };
        LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());

        preparePaginationBeforeBlockLayout(relayoutChildren);

        m_numberOfFlexItemsOnFirstLine = { };
        m_numberOfFlexItemsOnLastLine = { };
        m_justifyContentStartOverflow = 0;

        beginUpdateScrollInfoAfterLayoutTransaction();

        // Fieldsets need to find their legend and position it inside the border of the object.
        // The legend then gets skipped during normal layout. The same is true for ruby text.
        // It doesn't get included in the normal layout process but is instead skipped.
        // This must run before prepareFlexItemsAndMargins so the legend's isExcludedFromNormalLayout
        // bit is set before we collect the flex items (the excluded legend is not a flex item).
        layoutExcludedChildren(relayoutChildren);

        prepareFlexItemsAndMargins();

        FlexItemBorderBoxRects oldFlexItemRects;
        appendFlexItemBorderBoxRects(oldFlexItemRects);

        auto usedFlexLines = flexLayoutFor(*this).layout(relayoutChildren);
        closeGapsAtBreaks(*this, usedFlexLines);

        {
            auto scrollbarLayout = SetForScope(m_inPostFlexUpdateScrollbarLayout, true);
            endAndCommitUpdateScrollInfoAfterLayoutTransaction();
        }

        updateGapRules(*this, usedFlexLines);

        repaintFlexItemsDuringLayoutIfMoved(oldFlexItemRects);
        // FIXME: css3/flexbox/repaint-rtl-column.html seems to repaint more overflow than it needs to.
        updateInFlowDescendantTransformsAfterLayout();
        computeInFlowOverflow(flippedContentBoxRect(),  { ComputeOverflowOptions::MarginsExtendContentAreaX, ComputeOverflowOptions::MarginsExtendContentAreaY });
        // FIXME: Only the items at the edges should contribute to the content area. But this distinction only matters in some weird cases with extreme negative margins.

        if (isDocumentElementRenderer() || logicalHeight() != previousHeight)
            layoutOutOfFlowBoxes(RelayoutChildren::Yes);
        else
            layoutOutOfFlowBoxes(relayoutChildren);
        updateOutOfFlowDescendantTransformsAfterLayout();
        addOverflowFromOutOfFlowBoxes();
    }

    updateLayerTransform();

    // We have to reset this, because changes to our ancestors' style can affect
    // this value. Also, this needs to be before we call updateAfterLayout, as
    // that function may re-enter this one.
    resetHasDefiniteHeight();

    repainter.repaintAfterLayout();

    m_inLayout = oldInLayout;
}

std::optional<LayoutUnit> RenderFlexibleBox::firstLineBaselineImplementation() const
{
    return flexLayoutFor(*this).firstLineBaseline();
}

std::optional<LayoutUnit> RenderFlexibleBox::lastLineBaselineImplementation() const
{
    return flexLayoutFor(*this).lastLineBaseline();
}

bool RenderFlexibleBox::willStretchItemImplementation(const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) const
{
    auto physicalAxis = mapAxisLogicalToPhysical(writingMode(), containingAxis);
    if (FlexFormattingUtils::isHorizontalFlow(*this) == (BoxAxis::Horizontal == physicalAxis))
        return false;

    auto& itemStyle = item.style();
    bool isVerticalCrossAxis = physicalAxis == BoxAxis::Vertical;
    auto& crossSize = isVerticalCrossAxis ? itemStyle.height() : itemStyle.width();

    if (!crossSize.isStretch()) {
        if (!itemStyle.alignSelf().resolve(&style()).isStretchy(mode == StretchingMode::Explicit ? ItemPosition::Normal : ItemPosition::Stretch))
            return false;
        if (!crossSize.isAuto())
            return false;
    }

    return isVerticalCrossAxis
        ? !itemStyle.marginTop().isAuto() && !itemStyle.marginBottom().isAuto()
        : !itemStyle.marginLeft().isAuto() && !itemStyle.marginRight().isAuto();
}

// The border-box main size a fixed length gives a flex item; nothing for a percentage, a keyword or auto, which
// have no value while the container is being sized.
template<typename SizeType> static std::optional<LayoutUnit> fixedMainBorderBoxSize(const RenderBox& flexItem, const SizeType& size, bool mainAxisIsInlineAxis)
{
    auto fixedSize = size.tryFixed();
    if (!fixedSize)
        return { };
    if (mainAxisIsInlineAxis)
        return flexItem.adjustBorderBoxLogicalWidthForBoxSizing(*fixedSize);
    return flexItem.adjustBorderBoxLogicalHeightForBoxSizing(LayoutUnit { fixedSize->resolveZoom(flexItem.style().usedZoomForLength()) });
}

// The min-content size of a flex item whatever its width property says: the content size suggestion of its
// automatic minimum size (https://drafts.csswg.org/css-flexbox/#min-size-auto).
static LayoutUnit minContentLogicalWidthIgnoringSpecifiedWidth(RenderBox& flexItem)
{
    if (flexItem.style().logicalWidth().isAuto())
        return flexItem.minContentLogicalWidthContribution();

    flexItem.setOverridingBorderBoxLogicalWidthForFlexBasisComputation(Style::PreferredSize { CSS::Keyword::Auto { } });
    flexItem.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
    auto minContentLogicalWidth = flexItem.minContentLogicalWidthContribution();
    flexItem.clearOverridingLogicalWidthForFlexBasisComputation();
    flexItem.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
    return minContentLogicalWidth;
}

// The main-size contributions of a flex item to a row container: its min-content and max-content contributions,
// clamped by its flex base size as a maximum if it cannot grow and as a minimum if it cannot shrink, and then by
// its min and max main size (https://drafts.csswg.org/css-flexbox/#intrinsic-item-contributions).
static std::pair<LayoutUnit, LayoutUnit> mainSizeContributions(const RenderFlexibleBox& flexBox, RenderBox& flexItem, LayoutUnit minContentContribution, LayoutUnit maxContentContribution)
{
    auto unclamped = std::pair { minContentContribution, maxContentContribution };
    auto canGrow = flexItem.style().flexGrow().value > 0;
    auto canShrink = flexItem.style().flexShrink().value > 0;
    if (canGrow && canShrink)
        return unclamped;

    auto mainAxisIsInlineAxis = FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(flexBox, flexItem);
    // Only a flex basis that is a length clamps. A basis that depends on the content gives the max-content size as
    // the flex base size, and clamping the min-content contribution up to it would keep every `flex: none` item
    // from wrapping, which pages do not expect (css/css-flexbox/intrinsic-size/row-compat-001.html).
    auto flexBaseSize = fixedMainBorderBoxSize(flexItem, FlexFormattingUtils::flexBasisForFlexItem(flexBox, flexItem), mainAxisIsInlineAxis);
    if (!flexBaseSize)
        return unclamped;
    auto usedFlexBaseSize = std::max(*flexBaseSize, mainAxisIsInlineAxis ? flexItem.borderAndPaddingLogicalWidth() : flexItem.borderAndPaddingLogicalHeight());

    auto clampedContribution = [&](LayoutUnit contribution) {
        if (!canGrow)
            contribution = std::min(contribution, usedFlexBaseSize);
        if (!canShrink)
            contribution = std::max(contribution, usedFlexBaseSize);
        return contribution;
    };
    auto minContribution = clampedContribution(minContentContribution);
    auto maxContribution = clampedContribution(maxContentContribution);
    if (minContribution == minContentContribution && maxContribution == maxContentContribution)
        return unclamped;

    auto& maxMainSize = FlexFormattingUtils { flexBox }.maxMainSizeLengthForFlexItem(flexItem);
    if (auto maxSize = fixedMainBorderBoxSize(flexItem, maxMainSize, mainAxisIsInlineAxis)) {
        minContribution = std::min(minContribution, *maxSize);
        maxContribution = std::min(maxContribution, *maxSize);
    }

    auto minSize = [&] -> LayoutUnit {
        auto& minMainSize = FlexFormattingUtils::minMainSizeLengthForFlexItem(flexBox, flexItem);
        if (auto fixedMinSize = fixedMainBorderBoxSize(flexItem, minMainSize, mainAxisIsInlineAxis))
            return *fixedMinSize;
        if (!mainAxisIsInlineAxis || !FlexFormattingUtils::useContentBasedMinimumSize(flexBox, flexItem))
            return { };
        auto automaticMinimumSize = minContentLogicalWidthIgnoringSpecifiedWidth(flexItem);
        if (auto specifiedSize = fixedMainBorderBoxSize(flexItem, FlexFormattingUtils::preferredMainSizeLengthForFlexItem(flexBox, flexItem), mainAxisIsInlineAxis))
            automaticMinimumSize = std::min(automaticMinimumSize, *specifiedSize);
        if (auto maxSize = fixedMainBorderBoxSize(flexItem, maxMainSize, mainAxisIsInlineAxis))
            automaticMinimumSize = std::min(automaticMinimumSize, *maxSize);
        return automaticMinimumSize;
    }();
    return { std::max(minContribution, minSize), std::max(maxContribution, minSize) };
}

// The hypothetical main size (border box) of an item of a column container, when lengths alone give it. Nothing
// when it depends on the item's content, which has not been laid out while the container's width is computed.
static std::optional<LayoutUnit> hypotheticalMainSizeOfColumnItemFromLengths(const RenderFlexibleBox& flexBox, const RenderBox& flexItem)
{
    if (FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(flexBox, flexItem))
        return { };

    auto flexBaseSize = fixedMainBorderBoxSize(flexItem, FlexFormattingUtils::flexBasisForFlexItem(flexBox, flexItem), false);
    if (!flexBaseSize)
        return { };
    auto hypotheticalMainSize = std::max(*flexBaseSize, flexItem.borderAndPaddingLogicalHeight());

    auto& maxMainSize = FlexFormattingUtils { flexBox }.maxMainSizeLengthForFlexItem(flexItem);
    if (auto maxSize = fixedMainBorderBoxSize(flexItem, maxMainSize, false))
        hypotheticalMainSize = std::min(hypotheticalMainSize, *maxSize);
    else if (!maxMainSize.isNone())
        return { };

    if (auto minSize = fixedMainBorderBoxSize(flexItem, FlexFormattingUtils::minMainSizeLengthForFlexItem(flexBox, flexItem), false))
        return std::max(hypotheticalMainSize, *minSize);
    if (!FlexFormattingUtils::useContentBasedMinimumSize(flexBox, flexItem))
        return hypotheticalMainSize;
    // The automatic minimum size is at most the specified height, so it has no effect on an item at least that tall.
    auto specifiedSize = fixedMainBorderBoxSize(flexItem, FlexFormattingUtils::preferredMainSizeLengthForFlexItem(flexBox, flexItem), false);
    if (specifiedSize && *specifiedSize <= hypotheticalMainSize)
        return hypotheticalMainSize;
    return { };
}

LayoutUnit RenderFlexibleBox::maxContentLogicalWidthOfWrappedColumns(const Vector<ColumnItemContribution>& items) const
{
    // https://drafts.csswg.org/css-flexbox/#intrinsic-cross-sizes: the max-content cross size of a multi-line column
    // container is the sum of the line cross sizes that wrapping its items into the available height gives, each
    // item taking its max-content width.
    auto availableMainSize = computeLogicalHeight(LayoutUnit::max(), 0_lu).extent;
    if (availableMainSize != LayoutUnit::max())
        availableMainSize = std::max(0_lu, availableMainSize - borderAndPaddingLogicalHeight() - scrollbarLogicalHeight());
    auto gapBetweenItems = FlexFormattingUtils::computeGap(*this, FlexFormattingUtils::GapType::BetweenItems);
    auto gapBetweenLines = FlexFormattingUtils::computeGap(*this, FlexFormattingUtils::GapType::BetweenLines);

    LayoutUnit sumOfLineCrossSizes;
    LayoutUnit lineMainSize;
    LayoutUnit lineCrossSize;
    bool lineIsEmpty = true;
    for (auto& item : items) {
        if (!lineIsEmpty && lineMainSize + gapBetweenItems + item.hypotheticalMainSize > availableMainSize) {
            sumOfLineCrossSizes += lineCrossSize + gapBetweenLines;
            lineMainSize = { };
            lineCrossSize = { };
            lineIsEmpty = true;
        }
        lineMainSize += item.hypotheticalMainSize + (lineIsEmpty ? 0_lu : gapBetweenItems);
        lineCrossSize = std::max(lineCrossSize, item.maxContentContribution);
        lineIsEmpty = false;
    }
    return sumOfLineCrossSizes + lineCrossSize;
}

std::pair<LayoutUnit, LayoutUnit> RenderFlexibleBox::computeIntrinsicLogicalWidthsImplementation() const
{
    auto scrollbarWidth = scrollbarLogicalWidth();

    if (shouldApplySizeOrInlineSizeContainment()) {
        if (auto width = explicitIntrinsicInnerLogicalWidth())
            return { width.value() + scrollbarWidth, width.value() + scrollbarWidth };
        return { scrollbarWidth, scrollbarWidth };
    }

    auto [legendMinWidth, legendMaxWidth] = computeIntrinsicLogicalWidthsForFieldsetLegend();

    auto minLogicalWidth = LayoutUnit { };
    auto maxLogicalWidth = LayoutUnit { };

    auto isWrappingColumn = FlexFormattingUtils::isColumnFlow(*this) && FlexFormattingUtils::isMultiline(*this);
    Vector<ColumnItemContribution> columnItems;
    bool columnItemsHaveKnownMainSizes = isWrappingColumn;

    size_t numItemsWithNormalLayout = 0;
    for (RenderBox* flexItem = firstChildBox(); flexItem; flexItem = flexItem->nextSiblingBox()) {
        if (flexItem->isOutOfFlowPositioned() || flexItem->isExcludedFromNormalLayout())
            continue;
        // A collapsed item has no main size, but it still counts for the cross size of its line.
        if (!FlexFormattingUtils::isColumnFlow(*this) && FlexFormattingUtils::isCollapsedFlexItem(*this, *flexItem))
            continue;
        ++numItemsWithNormalLayout;

        // Pre-layout orthogonal children in order to get a valid value for the preferred width.
        if (writingMode().isOrthogonal(flexItem->writingMode()))
            flexItem->layoutIfNeeded();

        LayoutUnit margin = marginIntrinsicLogicalWidthForChild(*flexItem);

        auto [minContentLogicalWidth, maxContentLogicalWidth] = computeChildIntrinsicLogicalWidths(*flexItem);
        if (!FlexFormattingUtils::isColumnFlow(*this))
            std::tie(minContentLogicalWidth, maxContentLogicalWidth) = mainSizeContributions(*this, *flexItem, minContentLogicalWidth, maxContentLogicalWidth);

        minContentLogicalWidth += margin;
        maxContentLogicalWidth += margin;

        if (!FlexFormattingUtils::isColumnFlow(*this)) {
            maxLogicalWidth += maxContentLogicalWidth;
            if (FlexFormattingUtils::isMultiline(*this)) {
                // For multiline, the min preferred width is if you put a break between
                // each item.
                minLogicalWidth = std::max(minLogicalWidth, minContentLogicalWidth);
            } else
                minLogicalWidth += minContentLogicalWidth;
        } else {
            minLogicalWidth = std::max(minContentLogicalWidth, minLogicalWidth);
            maxLogicalWidth = std::max(maxContentLogicalWidth, maxLogicalWidth);
            if (columnItemsHaveKnownMainSizes) {
                if (auto hypotheticalMainSize = hypotheticalMainSizeOfColumnItemFromLengths(*this, *flexItem)) {
                    auto& itemStyle = flexItem->style();
                    auto mainAxisMargins = Style::evaluateMinimum<LayoutUnit>(itemStyle.marginBefore(writingMode()), 0_lu, itemStyle.usedZoomForLength())
                        + Style::evaluateMinimum<LayoutUnit>(itemStyle.marginAfter(writingMode()), 0_lu, itemStyle.usedZoomForLength());
                    columnItems.append({ itemStyle.order().value, *hypotheticalMainSize + mainAxisMargins, maxContentLogicalWidth });
                } else
                    columnItemsHaveKnownMainSizes = false;
            }
        }
    }

    // FIXME: An item whose height depends on its content would have to be laid out at its max-content width first.
    // Without that the columns cannot be counted, and the widest item alone sets the max-content width.
    if (columnItemsHaveKnownMainSizes && columnItems.size() > 1) {
        std::ranges::stable_sort(columnItems, { }, &ColumnItemContribution::order);
        maxLogicalWidth = std::max(maxLogicalWidth, maxContentLogicalWidthOfWrappedColumns(columnItems));
    }

    if (!FlexFormattingUtils::isColumnFlow(*this) && numItemsWithNormalLayout > 1) {
        LayoutUnit inlineGapSize = (numItemsWithNormalLayout - 1) * FlexFormattingUtils::computeGap(*this, FlexFormattingUtils::GapType::BetweenItems);
        maxLogicalWidth += inlineGapSize;
        if (!FlexFormattingUtils::isMultiline(*this))
            minLogicalWidth += inlineGapSize;
    }

    maxLogicalWidth = std::max(minLogicalWidth, maxLogicalWidth);

    // Due to negative margins, it is possible that we calculated a negative
    // intrinsic width. Make sure that we never return a negative width.
    minLogicalWidth = std::max(0_lu, minLogicalWidth);
    maxLogicalWidth = std::max(0_lu, maxLogicalWidth);

    minLogicalWidth = std::max(minLogicalWidth, legendMinWidth);
    maxLogicalWidth = std::max(maxLogicalWidth, legendMaxWidth);

    return { minLogicalWidth + scrollbarWidth, maxLogicalWidth + scrollbarWidth };
}

// This method is only called whenever a descendant of a flex item wants to resolve a percentage in its
// block axis (logical height). The key here is that percentages should be generally resolved before the
// flex item is flexed, meaning that they shouldn't be recomputed once the flex item has been flexed. There
// are some exceptions though that are implemented here, like the case of fully inflexible items with
// definite flex-basis, or whenever the flex container has a definite main size. See
// https://drafts.csswg.org/css-flexbox/#definite-sizes for additional details.
std::optional<LayoutUnit> RenderFlexibleBox::usedFlexItemOverridingLogicalHeightForPercentageResolutionImplementation(const RenderBox& flexItem)
{
    return canUseFlexItemForPercentageResolution(flexItem) ? flexItem.overridingBorderBoxLogicalHeight() : std::nullopt;
}

bool RenderFlexibleBox::canUseFlexItemForPercentageResolutionImplementation(const RenderBox& flexItem)
{
    ASSERT(flexItem.isFlexItem());

    auto canUseByLayoutPhase = [&] {
        if (m_inFlexItemIntrinsicWidthComputation)
            return FlexFormattingUtils::hasDefiniteCrossSizeForFlexItem(*this, flexItem);

        if (m_afterMainAxisItemSizing) {
            // Final sizes for flex items are available only along the main axis.
            // Percentages can be resolved only against those items when they are orthogonal to the flex container (i.e., their logical height is computed and final)
            return !FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem);
        }

        if (m_afterCrossAxisItemSizing) {
            // Final sizes for flex items are known in both the main and cross directions, so it's fine to resolve percentage heights using those final values.
            return true;
        }

        if (m_inPostFlexUpdateScrollbarLayout) {
            // We run layout on flex content _after_ performing flex layout (see endAndCommitUpdateScrollInfoAfterLayoutTransaction/updateScrollInfoAfterLayout).
            // Final sizes for flex items are known in both the main and cross directions.
            return true;
        }

        if (m_inSimplifiedLayout) {
            // While in simplified layout, we should only re-compute overflow and/or re-position out-of-flow boxes, some renderers (e.g. RenderReplaced and subclasses)
            // currently ignore this optimization and run regular layout.
            // Final sizes for flex items are known in both the main and cross directions, computed during previous layout(s).
            return true;
        }

        if (&flexItem == view().frameView().layoutContext().subtreeLayoutRoot())
            return !FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem);

        // Outside of layout (i.e. when using relative percentage positioning), base the decision on style.
        return !m_inLayout;
    };
    if (!canUseByLayoutPhase())
        return false;

    auto canUseByStyle = [&] {
        if (FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem))
            return FlexFormattingUtils::alignmentForFlexItem(*this, flexItem) == ItemPosition::Stretch;

        // Flexbox 9.8 rule 2: definite flex-basis makes post-flexing main size definite.
        if (flexItemMainSizeIsDefinite(flexItem, FlexFormattingUtils::flexBasisForFlexItem(*this, flexItem)))
            return true;

        // Flexbox 9.8 rule 1: definite container main size makes post-flexing sizes definite.
        return canComputePercentageFlexBasis(flexItem, Style::PreferredSize { 0_css_percentage }, UpdatePercentageHeightDescendants::Yes);
    };
    return canUseByStyle();
}

LayoutUnit RenderFlexibleBox::computeBlockAxisContentSizeForFlexItem(RenderBox& flexItem)
{
    // Reuse the size cached in a previous layout while the item stays clean.
    if (!flexItem.needsLayout()) {
        if (auto cachedBlockAxisContentSize = blockAxisSizeForFlexItem(flexItem))
            return *cachedBlockAxisContentSize;
    }

    // Don't resolve percentages in children. This is especially important for the min-height calculation,
    // where we want percentages to be treated as auto. For flex-basis itself, this is not a problem because
    // by definition we have an indefinite flex basis here and thus percentages should not resolve.
    auto percentResolveDisableScope = FlexPercentResolveDisabler { view().frameView().layoutContext(), flexItem };
    flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    flexItem.layoutIfNeeded();

    auto blockAxisContentSize = [&] {
        auto flexBasis = FlexFormattingUtils::flexBasisForFlexItem(*this, flexItem);
        if (flexBasis.isPercentOrCalculated() && !flexItemMainSizeIsDefinite(flexItem, flexBasis))
            return flexItemContentLogicalHeight(flexItem) + flexItem.scrollbarLogicalHeight();
        return flexItem.logicalHeight() - flexItem.borderAndPaddingLogicalHeight();
    }();

    // Cache it so a later layout can skip re-laying-out this item while it stays clean, and record that we laid it out this iteration.
    setBlockAxisSizeForFlexItem(flexItem, blockAxisContentSize);
    markFlexItemLayoutComplete(flexItem);
    return blockAxisContentSize;
}

void RenderFlexibleBox::stretchFlexItemLogicalHeight(RenderBox& flexItem, LayoutUnit desiredLogicalHeight, bool needsRelayout)
{
    if (needsRelayout || !flexItem.overridingBorderBoxLogicalHeight())
        flexItem.setOverridingBorderBoxLogicalHeight(desiredLogicalHeight);
    if (!needsRelayout)
        return;

    auto resetFlexItemLogicalHeight = scopedResetFlexItemLogicalHeightBeforeLayout();
    // We cache the child's content logical height to avoid it being reset to the stretched height.
    // FIXME: This is fragile. RenderBoxes should be smart enough to determine their content logical height
    // correctly even when there's an overrideHeight.
    LayoutUnit contentLogicalHeight = flexItemContentLogicalHeight(flexItem);
    flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    dirtyPercentHeightDescendantsWithinFlexItem(flexItem);

    // Don't use layoutChildIfNeeded to avoid setting cross axis cached size twice.
    flexItem.layoutIfNeeded();

    cacheFlexItemContentLogicalHeightIfAllowed(flexItem, contentLogicalHeight);
}

void RenderFlexibleBox::relayoutFlexItemForStretchedCrossSize(RenderBox& flexItem, LayoutUnit crossSize, LogicalBoxAxis crossAxis)
{
    if (crossAxis == LogicalBoxAxis::Block)
        flexItem.setOverridingBorderBoxLogicalHeight(crossSize);
    else
        flexItem.setOverridingBorderBoxLogicalWidth(crossSize);
    flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    flexItem.layoutIfNeeded();
}

void RenderFlexibleBox::dirtyPercentHeightDescendantsWithinFlexItem(RenderBox& flexItem)
{
    // In quirks mode, the percentage height walk may register descendants on the
    // flex container instead of the flex item. This method uses
    // dirtyForLayoutFromPercentageHeightDescendant to propagate layout through
    // intermediate auto-height ancestors down to those descendants.
    if (!hasPercentHeightDescendants())
        return;
    CheckedPtr flexItemBlockFlow = dynamicDowncast<RenderBlockFlow>(flexItem);
    if (!flexItemBlockFlow)
        return;
    for (auto& descendant : *percentHeightDescendants()) {
        if (descendant.parent() == this)
            continue;
        if (flexItemBlockFlow->isContainingBlockAncestorFor(descendant))
            flexItemBlockFlow->dirtyForLayoutFromPercentageHeightDescendant(descendant);
    }
}

void RenderFlexibleBox::layoutFlexItemWithMainSize(FlexLayoutItem& flexLayoutItem, LayoutUnit mainSize)
{
    auto& flexItem = flexLayoutItem.renderer.get();

    setOverridingMainSizeForFlexItem(flexItem, mainSize);
    // The flexed content size and the override size include the scrollbar
    // width, so we need to compare to the size including the scrollbar.
    // FIXME: Should it include the scrollbar?
    if (mainSize != mainAxisContentExtentForFlexItemIncludingScrollbar(*this, flexItem))
        flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    else {
        // To avoid double applying margin changes in
        // updateAutoMarginsInCrossAxis, we reset the margins here.
        resetAutoMarginsAndLogicalTopInCrossAxis(flexItem);
    }
    // We may have already forced relayout for orthogonal flowing children in
    // computeInnerFlexBaseSizeForFlexItem.
    bool forceFlexItemRelayout = flexLayoutItem.shouldInvalidateChildContent && !hasFlexItemCompletedLayout(flexItem);
    if (!forceFlexItemRelayout && flexItemHasPercentHeightDescendants(flexItem)) {
        // Have to force another relayout even though the child is sized
        // correctly, because its descendants are not sized correctly yet. Our
        // previous layout of the child was done without an override height set.
        // So, redo it here.
        forceFlexItemRelayout = true;
    }
    updateFlexItemDirtyBitsBeforeLayout(forceFlexItemRelayout, flexItem);
    if (!flexItem.needsLayout())
        flexItem.markForPaginationRelayoutIfNeeded();
    if (flexItem.needsLayout())
        markFlexItemLayoutComplete(flexItem);

    {
        auto flexLayoutScope = scopedAfterMainAxisItemSizing();
        flexItem.layoutIfNeeded();
    }

    if (!flexLayoutItem.everHadLayout && flexItem.checkForRepaintDuringLayout()) {
        flexItem.repaint();
        flexItem.repaintOverhangingFloats(true);
    }
}

void RenderFlexibleBox::setOverridingMainSizeForFlexItem(RenderBox& flexItem, LayoutUnit preferredSize)
{
    if (FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem))
        flexItem.setOverridingBorderBoxLogicalWidth(preferredSize + flexItem.borderAndPaddingLogicalWidth());
    else
        flexItem.setOverridingBorderBoxLogicalHeight(preferredSize + flexItem.borderAndPaddingLogicalHeight());
}

void RenderFlexibleBox::resetAutoMarginsAndLogicalTopInCrossAxis(RenderBox& flexItem)
{
    if (FlexFormattingUtils::hasAutoMarginsInCrossAxis(*this, flexItem)) {
        flexItem.updateLogicalHeight();
        if (FlexFormattingUtils::isHorizontalFlow(*this)) {
            if (flexItem.style().marginTop().isAuto())
                flexItem.setMarginTop(0_lu);
            if (flexItem.style().marginBottom().isAuto())
                flexItem.setMarginBottom(0_lu);
        } else {
            if (flexItem.style().marginLeft().isAuto())
                flexItem.setMarginLeft(0_lu);
            if (flexItem.style().marginRight().isAuto())
                flexItem.setMarginRight(0_lu);
        }
    }
}

bool RenderFlexibleBox::flexItemHasPercentHeightDescendants(const RenderBox& renderer) const
{
    // FIXME: This function can be removed soon after webkit.org/b/204318 is fixed. Evaluate whether the
    // skipContainingBlockForPercentHeightCalculation() check below should be moved to the caller in that case.
    CheckedPtr renderBlock = dynamicDowncast<RenderBlock>(renderer);
    if (!renderBlock)
        return false;

    // FlexibleBoxImpl's like RenderButton might wrap their children in anonymous blocks. Those anonymous blocks are
    // skipped for percentage height calculations in RenderBox::computePercentageLogicalHeight() and thus
    // addPercentHeightDescendant() is never called for them. This means that this method would always wrongly
    // return false for a child of a <button> with a percentage height.
    if (hasPercentHeightDescendants()) {
        for (auto& descendant : *percentHeightDescendants()) {
            if (renderBlock->isContainingBlockAncestorFor(descendant))
                return true;
        }
    }

    if (!renderBlock->hasPercentHeightDescendants())
        return false;

    auto* percentHeightDescendants = renderBlock->percentHeightDescendants();
    if (!percentHeightDescendants)
        return false;

    for (auto& descendant : *percentHeightDescendants) {
        bool hasOutOfFlowAncestor = false;
        for (auto* ancestor = descendant.containingBlock(); ancestor && ancestor != renderBlock.get(); ancestor = ancestor->containingBlock()) {
            if (ancestor->isOutOfFlowPositioned()) {
                hasOutOfFlowAncestor = true;
                break;
            }
        }
        if (!hasOutOfFlowAncestor)
            return true;
    }
    return false;
}

LayoutUnit RenderFlexibleBox::staticPositionOffsetForPositionedChildImplementation(const RenderBox& child, LogicalBoxAxis axis, LayoutUnit freeSpace) const
{
    return LayoutIntegration::FlexLayout::staticPositionOffsetForPositionedChild(*this, child, axis, freeSpace);
}

bool RenderFlexibleBox::hasSafeStaticPositionImplementation(const RenderBox& child, LogicalBoxAxis axis) const
{
    return LayoutIntegration::FlexLayout::hasSafeStaticPosition(*this, child, axis);
}

bool RenderFlexibleBox::useContentBasedMinimumBlockSizeImplementation(const RenderBox& flexItem) const
{
    return !FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem) && FlexFormattingUtils::useContentBasedMinimumSize(*this, flexItem);
}

bool RenderFlexibleBox::hasStretchedFlexItemWithAspectRatioImplementation() const
{
    for (CheckedRef flexItem : childrenOfType<RenderBox>(*this)) {
        if (flexItem->isOutOfFlowPositioned() || flexItem->isExcludedFromNormalLayout())
            continue;
        if (!FlexFormattingUtils::flexItemHasAspectRatio(flexItem))
            continue;
        if (FlexFormattingUtils::alignmentForFlexItem(*this, flexItem) == ItemPosition::Stretch
            && !FlexFormattingUtils::hasAutoMarginsInCrossAxis(*this, flexItem)
            && FlexFormattingUtils::preferredCrossSizeLengthForFlexItem(*this, flexItem).isAuto())
            return true;
    }
    return false;
}

bool RenderFlexibleBox::isHorizontalFlowImplementation() const
{
    return FlexFormattingUtils::isHorizontalFlow(*this);
}

bool RenderFlexibleBox::isMultilineImplementation() const
{
    return FlexFormattingUtils::isMultiline(*this);
}

bool RenderFlexibleBox::mainAxisIsFlexItemInlineAxisImplementation(const RenderBox& flexItem) const
{
    return FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem);
}

Style::FlexBasis RenderFlexibleBox::flexBasisForFlexItemImplementation(const RenderBox& flexItem) const
{
    return FlexFormattingUtils::flexBasisForFlexItem(*this, flexItem);
}

ItemPosition RenderFlexibleBox::alignmentForFlexItemImplementation(const RenderBox& flexItem) const
{
    return FlexFormattingUtils::alignmentForFlexItem(*this, flexItem);
}

bool RenderFlexibleBox::hasDefiniteCrossSizeForFlexItemImplementation(const RenderBox& flexItem) const
{
    return FlexFormattingUtils::hasDefiniteCrossSizeForFlexItem(*this, flexItem);
}

void RenderFlexibleBox::appendFlexItemBorderBoxRects(FlexItemBorderBoxRects& flexItemBorderBoxRects)
{
    for (auto& renderer : m_flexItems) {
        if (CheckedPtr flexItem = renderer.get())
            flexItemBorderBoxRects.append(flexItem->borderBoxRectInContainer());
    }
}

void RenderFlexibleBox::repaintFlexItemsDuringLayoutIfMoved(const FlexItemBorderBoxRects& oldFlexItemRects)
{
    size_t index = 0;
    for (auto& renderer : m_flexItems) {
        CheckedPtr flexItem = renderer.get();
        if (!flexItem)
            continue;

        // If the child moved, we have to repaint it as well as any floating/positioned
        // descendants. An exception is if we need a layout. In this case, we know we're going to
        // repaint ourselves (and the child) anyway.
        if (!selfNeedsLayout() && flexItem->checkForRepaintDuringLayout())
            flexItem->repaintDuringLayoutIfMoved(oldFlexItemRects[index]);
        ++index;
    }
    ASSERT(index == oldFlexItemRects.size());
}

// FIXME: consider adding this check to RenderBox::hasIntrinsicAspectRatio(). We could even make it
// virtual returning false by default. RenderReplaced will overwrite it with the current implementation
// plus this extra check. See wkb.ug/231955.

template<typename SizeType> bool RenderFlexibleBox::canComputePercentageFlexBasis(const RenderBox& flexItem, const SizeType& flexBasis, UpdatePercentageHeightDescendants updateDescendants)
{
    if (!FlexFormattingUtils::isColumnFlow(*this) || m_hasDefiniteHeight == SizeDefiniteness::Definite)
        return true;
    if (m_hasDefiniteHeight == SizeDefiniteness::Indefinite)
        return false;

    auto isPercentResolveSuspended = view().frameView().layoutContext().isPercentHeightResolveDisabledFor(flexItem);
    ASSERT(!isPercentResolveSuspended || is<RenderBlock>(flexItem));

    bool definite = !isPercentResolveSuspended && flexItem.computePercentageLogicalHeight(flexBasis, updateDescendants).has_value();
    if (m_inLayout && (isHorizontalWritingMode() == flexItem.isHorizontalWritingMode())) {
        // We can reach this code even while we're not laying ourselves out, such
        // as from mainSizeForPercentageResolution.
        m_hasDefiniteHeight = definite ? SizeDefiniteness::Definite : SizeDefiniteness::Indefinite;
    }
    return definite;
}

template<typename SizeType> bool RenderFlexibleBox::flexItemMainSizeIsDefinite(const RenderBox& flexItem, const SizeType& size)
{
    if constexpr (!std::same_as<SizeType, Style::MaximumSize>) {
        if (size.isAuto())
            return false;
    }
    if constexpr (std::same_as<SizeType, Style::FlexBasis>) {
        if (size.isContent())
            return false;
    }
    if (!FlexFormattingUtils::mainAxisIsFlexItemInlineAxis(*this, flexItem) && (size.isIntrinsic() || size.isIntrinsicKeyword()))
        return false;
    // Stretch is definite in the same cases as percentages, i.e., when the
    // container's cross size is definite. We use a dummy percentage since
    // canComputePercentageFlexBasis evaluates the value as a percentage.
    if (size.isStretch())
        return canComputePercentageFlexBasis(flexItem, Style::PreferredSize { 0_css_percentage }, UpdatePercentageHeightDescendants::No);
    if (size.isPercentOrCalculated())
        return canComputePercentageFlexBasis(flexItem, size, UpdatePercentageHeightDescendants::No);
    return true;
}

// Explicit instantiations for the SizeTypes FlexFormattingContext resolves through RenderFlexibleBox from a separate translation unit.
template bool RenderFlexibleBox::flexItemMainSizeIsDefinite<Style::FlexBasis>(const RenderBox&, const Style::FlexBasis&);
template bool RenderFlexibleBox::flexItemMainSizeIsDefinite<Style::MinimumSize>(const RenderBox&, const Style::MinimumSize&);
template bool RenderFlexibleBox::flexItemMainSizeIsDefinite<Style::MaximumSize>(const RenderBox&, const Style::MaximumSize&);
template bool RenderFlexibleBox::flexItemMainSizeIsDefinite<Style::PreferredSize>(const RenderBox&, const Style::PreferredSize&);

void RenderFlexibleBox::initializeMarginTrimState()
{
    // When computeIntrinsicLogicalWidth goes through each of the children, it
    // will include the margins when computing the flexbox's min and max widths.
    // We need to trim the margins of the first and last child early so that
    // these margins do not incorrectly constribute to the box's min/max width
    auto marginTrim = style().marginTrim();
    auto isRowsFlexbox = FlexFormattingUtils::isHorizontalFlow(*this);
    if (auto flexItem = firstInFlowChildBox(); flexItem && marginTrim.contains(Style::MarginTrimSide::InlineStart))
        isRowsFlexbox ? m_marginTrimItems.m_itemsAtFlexLineStart.add(*flexItem) : m_marginTrimItems.m_itemsOnFirstFlexLine.add(*flexItem);
    if (auto flexItem = lastInFlowChildBox(); flexItem && marginTrim.contains(Style::MarginTrimSide::InlineEnd))
        isRowsFlexbox ? m_marginTrimItems.m_itemsAtFlexLineEnd.add(*flexItem) : m_marginTrimItems.m_itemsOnLastFlexLine.add(*flexItem);
}

bool RenderFlexibleBox::isChildEligibleForMarginTrimImplementation(Style::MarginTrimSide marginTrimSide, const RenderBox& flexItem) const
{
    ASSERT(style().marginTrim().contains(marginTrimSide));
    auto isMarginParallelWithMainAxis = [this](Style::MarginTrimSide marginTrimSide) {
        if (FlexFormattingUtils::isHorizontalFlow(*this))
            return marginTrimSide == Style::MarginTrimSide::BlockStart || marginTrimSide == Style::MarginTrimSide::BlockEnd;
        return marginTrimSide == Style::MarginTrimSide::InlineStart || marginTrimSide == Style::MarginTrimSide::InlineEnd;
    };
    if (isMarginParallelWithMainAxis(marginTrimSide))
        return (marginTrimSide == Style::MarginTrimSide::BlockStart || marginTrimSide == Style::MarginTrimSide::InlineStart) ? m_marginTrimItems.m_itemsOnFirstFlexLine.contains(flexItem) : m_marginTrimItems.m_itemsOnLastFlexLine.contains(flexItem);
    return (marginTrimSide == Style::MarginTrimSide::BlockStart || marginTrimSide == Style::MarginTrimSide::InlineStart) ? m_marginTrimItems.m_itemsAtFlexLineStart.contains(flexItem) : m_marginTrimItems.m_itemsAtFlexLineEnd.contains(flexItem);
}

void RenderFlexibleBox::clearFlexItemOverridingSizes()
{
    for (auto* flexItem = firstChildBox(); flexItem; flexItem = flexItem->nextSiblingBox()) {
        if (!flexItem->isOutOfFlowPositioned())
            flexItem->clearOverridingSize();
    }
}

void RenderFlexibleBox::prepareFlexItemsAndMargins()
{
    // Collect the in-flow flex items in order-modified document order (a stable sort by the used 'order' value
    // keeps document order among equal values). This is rebuilt every layout and replaces the order iterator.
    // Out-of-flow and excluded children are not flex items, so they are left out; the list holds weak pointers
    // because painting/hit-testing/baseline queries read it after layout, when a child may have been removed.
    m_flexItems.clear();
    for (auto& child : childrenOfType<RenderBox>(*this)) {
        if (!child.isOutOfFlowPositioned() && !child.isExcludedFromNormalLayout())
            m_flexItems.append(child);
    }
    std::stable_sort(m_flexItems.begin(), m_flexItems.end(), [](auto& a, auto& b) {
        return a->style().order().value < b->style().order().value;
    });

    for (auto& flexItem : m_flexItems) {
        // Before running the flex algorithm, 'auto' has a margin of 0.
        // Also, if we're not auto sizing, we don't do a layout that computes the start/end margins.
        if (FlexFormattingUtils::isHorizontalFlow(*this)) {
            flexItem->setMarginLeft(computeFlexItemMarginValue(*this, flexItem->style().marginLeft()));
            flexItem->setMarginRight(computeFlexItemMarginValue(*this, flexItem->style().marginRight()));
        } else {
            flexItem->setMarginTop(computeFlexItemMarginValue(*this, flexItem->style().marginTop()));
            flexItem->setMarginBottom(computeFlexItemMarginValue(*this, flexItem->style().marginBottom()));
        }
    }
}

FlexContainerUsedExtents RenderFlexibleBox::updateFlexContainerLogicalHeight(LayoutUnit flexContentBlockExtent)
{
    // Resolve the container's logical height to the largest of: what is already set, the block-axis extent FlexFormattingContext
    // built from its line sizes (row flow) or its column lines' main content extent (column flow), and the empty-line
    // minimum for a container that establishes a line with no in-flow items (e.g. all children are out of flow). The
    // empty-line minimum is a block-axis floor, so it is folded into the block-axis max here rather than compared
    // against the physical borderBoxHeight() (which is the inline extent in a vertical writing mode). Then resolve
    // against the container's own specified/min/max height and box-sizing, and return the used cross extents (line
    // positioning / item cross sizing / rtl-column flip) and block extents (column re-resolve / column-reverse
    // placement) so FlexFormattingContext takes them as values rather than reading them back off the container.
    auto minimumHeightForEmptyLine = hasLineIfEmpty() ? borderAndPaddingLogicalHeight() + lineHeight() + scrollbarLogicalHeight() : 0_lu;
    setLogicalHeight(std::max(minimumHeightForEmptyLine, std::max(logicalHeight(), borderAndPaddingLogicalHeight() + flexContentBlockExtent)));
    updateLogicalHeight();
    return { FlexFormattingUtils::crossAxisContentExtent(*this), crossAxisExtent(*this), contentBoxLogicalHeight(), logicalHeight() };
}

class IntegratedRenderFlexibleBoxLayout final : public RenderFlexibleBoxLayoutClient, public RefCounted<IntegratedRenderFlexibleBoxLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void layoutBlock(RenderFlexibleBox& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) final { renderer.layoutBlockImplementation(relayoutChildren, pageLogicalHeight); }
    std::optional<LayoutUnit> firstLineBaseline(const RenderFlexibleBox& renderer) final { return renderer.firstLineBaselineImplementation(); }
    std::optional<LayoutUnit> lastLineBaseline(const RenderFlexibleBox& renderer) final { return renderer.lastLineBaselineImplementation(); }
    bool willStretchItem(const RenderFlexibleBox& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) final { return renderer.willStretchItemImplementation(item, containingAxis, mode); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFlexibleBox& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    bool isChildEligibleForMarginTrim(const RenderFlexibleBox& renderer, Style::MarginTrimSide marginTrimSide, const RenderBox& flexItem) final { return renderer.isChildEligibleForMarginTrimImplementation(marginTrimSide, flexItem); }
    std::optional<LayoutUnit> usedFlexItemOverridingLogicalHeightForPercentageResolution(RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.usedFlexItemOverridingLogicalHeightForPercentageResolutionImplementation(flexItem); }
    bool canUseFlexItemForPercentageResolution(RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.canUseFlexItemForPercentageResolutionImplementation(flexItem); }
    LayoutUnit staticPositionOffsetForPositionedChild(const RenderFlexibleBox& renderer, const RenderBox& child, LogicalBoxAxis axis, LayoutUnit freeSpace) final { return renderer.staticPositionOffsetForPositionedChildImplementation(child, axis, freeSpace); }
    bool hasSafeStaticPosition(const RenderFlexibleBox& renderer, const RenderBox& child, LogicalBoxAxis axis) final { return renderer.hasSafeStaticPositionImplementation(child, axis); }
    bool useContentBasedMinimumBlockSize(const RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.useContentBasedMinimumBlockSizeImplementation(flexItem); }
    bool hasStretchedFlexItemWithAspectRatio(const RenderFlexibleBox& renderer) final { return renderer.hasStretchedFlexItemWithAspectRatioImplementation(); }
    bool isHorizontalFlow(const RenderFlexibleBox& renderer) final { return renderer.isHorizontalFlowImplementation(); }
    bool isMultiline(const RenderFlexibleBox& renderer) final { return renderer.isMultilineImplementation(); }
    bool mainAxisIsFlexItemInlineAxis(const RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.mainAxisIsFlexItemInlineAxisImplementation(flexItem); }
    Style::FlexBasis flexBasisForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.flexBasisForFlexItemImplementation(flexItem); }
    ItemPosition alignmentForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.alignmentForFlexItemImplementation(flexItem); }
    bool hasDefiniteCrossSizeForFlexItem(const RenderFlexibleBox& renderer, const RenderBox& flexItem) final { return renderer.hasDefiniteCrossSizeForFlexItemImplementation(flexItem); }
};

void installRenderFlexibleBoxLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderFlexibleBoxLayoutClient>(adoptRef(*new IntegratedRenderFlexibleBoxLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
