/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2014-2019 Google Inc. All rights reserved.
 * Copyright (C) 2006 Alexey Proskuryakov (ap@nypop.com)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

// RenderTable's layout half (G5 T): the table's logical width, the layout of the table with its captions
// and sections, the distribution of extra height to the sections, overflow, intrinsic widths and the
// pagination relayout mark. These are RenderTable member definitions moved here unchanged from
// rendering/RenderTable.cpp, which keeps the tree, the column and section structure, the collapsed border
// values, baselines and hit testing. The members RenderTable.cpp forwards are defined here as
// RenderTable::<name>Implementation; the ones only the layout half calls keep their names. The integrated
// layout family of the four table renderers (IntegratedRenderTableLayout) is at the end of this file.

#include "config.h"
#include "RenderTable.h"

#include "AutoTableLayout.h"
#include "BackgroundPainter.h"
#include "BorderPainter.h"
#include "BorderShape.h"
#include "CollapsedBorderValue.h"
#include "Document.h"
#include "FixedTableLayout.h"
#include "HitTestResult.h"
#include "HTMLNames.h"
#include "HTMLTableElement.h"
#include "InlineIteratorInlineBox.h"
#include "LayoutRepainter.h"
#include "LocalFrameViewBase.h"
#include "PaintInfoInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderTableCaption.h"
#include "RenderTableCellInlines.h"
#include "RenderTableCol.h"
#include "RenderTableInlines.h"
#include "RenderTableRowInlines.h"
#include "RenderTableSectionInlines.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "StyleSizing.h"
#include "TableLayout.h"
#include <WebCore/RenderTableStageClients.h>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

void RenderTable::updateLogicalWidthImplementation()
{
    recalcSectionsIfNeeded();

    if (isGridItem()) {
        // FIXME: Investigate whether the grid layout algorithm provides all the logic
        // needed and that we're not skipping anything essential due to the early return here.
        RenderBlock::updateLogicalWidth();
        return;
    }

    if (isOutOfFlowPositioned()) {
        LogicalExtentComputedValues computedValues;
        computeOutOfFlowPositionedLogicalWidth(computedValues);
        setLogicalWidth(computedValues.extent);
        setLogicalLeft(computedValues.position);
        setMarginStart(computedValues.margins.start);
        setMarginEnd(computedValues.margins.end);
    }

    auto& containingBlock = *this->containingBlock();

    LayoutUnit availableLogicalWidth = containingBlockLogicalWidthForContent();
    bool hasPerpendicularContainingBlock = writingMode().isOrthogonal(containingBlock.writingMode());
    LayoutUnit containerWidthInInlineDirection = hasPerpendicularContainingBlock ? perpendicularContainingBlockLogicalHeight() : availableLogicalWidth;

    auto& styleLogicalWidth = style().logicalWidth();
    if (auto overridingLogicalWidth = this->overridingBorderBoxLogicalWidth())
        setLogicalWidth(*overridingLogicalWidth);
    else if ((styleLogicalWidth.isSpecified() && (styleLogicalWidth.isPossiblyPositive() || styleLogicalWidth.isKnownZero())) || styleLogicalWidth.isIntrinsicOrStretch())
        setLogicalWidth(convertStyleLogicalWidthToComputedWidth(styleLogicalWidth, containerWidthInInlineDirection));
    else {
        // Subtract out any fixed margins from our available width for auto width tables.
        auto zoom = style().usedZoomForLength();
        auto marginStart = Style::evaluateMinimum<LayoutUnit>(style().marginStart(), availableLogicalWidth, zoom);
        auto marginEnd = Style::evaluateMinimum<LayoutUnit>(style().marginEnd(), availableLogicalWidth, zoom);
        auto marginTotal = marginStart + marginEnd;

        // Subtract out our margins to get the available content width.
        LayoutUnit availableContentLogicalWidth = std::max<LayoutUnit>(0, containerWidthInInlineDirection - marginTotal);
        if (shrinkToAvoidFloats() && containingBlock.containsFloats() && !hasPerpendicularContainingBlock) {
            // FIXME: Work with regions someday.
            availableContentLogicalWidth = shrinkLogicalWidthToAvoidFloats(marginStart, marginEnd, containingBlock);
        }

        // Ensure we aren't bigger than our available width.
        LayoutUnit maxWidth = maxContentLogicalWidthContribution();
        // scaledWidthFromPercentColumns depends on m_layoutStruct in TableLayoutAlgorithmAuto, which
        // maxContentLogicalWidth fills in. So scaledWidthFromPercentColumns has to be called after
        // maxContentLogicalWidth.
        LayoutUnit scaledWidth = m_tableLayout->scaledWidthFromPercentColumns() + bordersPaddingAndSpacingInRowDirection();
        maxWidth = std::max(scaledWidth, maxWidth);
        setLogicalWidth(std::min(availableContentLogicalWidth, maxWidth));
    }

    // Ensure we aren't bigger than our max-width style.
    auto& styleMaxLogicalWidth = style().logicalMaxWidth();
    if (styleMaxLogicalWidth.isSpecified() || styleMaxLogicalWidth.isIntrinsicOrStretch()) {
        LayoutUnit computedMaxLogicalWidth = convertStyleLogicalWidthToComputedWidth(styleMaxLogicalWidth, availableLogicalWidth);
        setLogicalWidth(std::min(logicalWidth(), computedMaxLogicalWidth));
    }

    // Ensure we aren't smaller than our min preferred width.
    setLogicalWidth(std::max(logicalWidth(), minContentLogicalWidthContribution()));

    // Ensure we aren't smaller than our min-width style.
    auto& styleMinLogicalWidth = style().logicalMinWidth();
    if (styleMinLogicalWidth.isSpecified() || styleMinLogicalWidth.isIntrinsicOrStretch()) {
        LayoutUnit computedMinLogicalWidth = convertStyleLogicalWidthToComputedWidth(styleMinLogicalWidth, availableLogicalWidth);
        setLogicalWidth(std::max(logicalWidth(), computedMinLogicalWidth));
    }

    // Finally, with our true width determined, compute our margins for real.
    setMarginStart(0);
    setMarginEnd(0);
    if (!hasPerpendicularContainingBlock) {
        LayoutUnit containerLogicalWidthForAutoMargins = availableLogicalWidth;
        if (avoidsFloats() && containingBlock.containsFloats())
            containerLogicalWidthForAutoMargins = containingBlockAvailableLineWidth();
        ComputedMarginValues marginValues;
        bool hasSameDirection = !containingBlock.writingMode().isInlineOpposing(writingMode());
        computeInlineDirectionMargins(containingBlock, availableLogicalWidth, containerLogicalWidthForAutoMargins, logicalWidth(),
            hasSameDirection ? marginValues.start : marginValues.end,
            hasSameDirection ? marginValues.end : marginValues.start);
        setMarginStart(marginValues.start);
        setMarginEnd(marginValues.end);
    } else {
        auto zoom = style().usedZoomForLength();
        setMarginStart(Style::evaluateMinimum<LayoutUnit>(style().marginStart(), availableLogicalWidth, zoom));
        setMarginEnd(Style::evaluateMinimum<LayoutUnit>(style().marginEnd(), availableLogicalWidth, zoom));
    }
}

// This method takes a Style::ComputedStyle's logical width, min-width, or max-width length and computes its actual value.

template<typename SizeType> LayoutUnit RenderTable::convertStyleLogicalWidthToComputedWidth(const SizeType& styleLogicalWidth, LayoutUnit availableWidth)
{
    if (styleLogicalWidth.isIntrinsicOrStretch())
        return computeSizingKeywordLogicalWidthUsing(styleLogicalWidth, availableWidth, bordersPaddingAndSpacingInRowDirection());

    // HTML tables' width styles already include borders and padding, but CSS tables' width styles do not.
    LayoutUnit borders;
    bool isCSSTable = !is<HTMLTableElement>(element());
    if (isCSSTable && styleLogicalWidth.isSpecified() && styleLogicalWidth.isPossiblyPositive() && style().boxSizing() == BoxSizing::ContentBox)
        borders = borderStart() + borderEnd() + (collapseBorders() ? 0_lu : paddingStart() + paddingEnd());

    return Style::evaluateMinimum<LayoutUnit>(styleLogicalWidth, availableWidth, style().usedZoomForLength()) + borders;
}

template<typename SizeType> LayoutUnit RenderTable::convertStyleLogicalHeightToComputedHeight(const SizeType& styleLogicalHeight)
{
    CheckedRef checkedThis { *this };
    LayoutUnit borderAndPaddingBefore = borderBefore() + (collapseBorders() ? 0_lu : paddingBefore());
    LayoutUnit borderAndPaddingAfter = borderAfter() + (collapseBorders() ? 0_lu : paddingAfter());
    LayoutUnit borderAndPadding = borderAndPaddingBefore + borderAndPaddingAfter;
    return WTF::switchOn(styleLogicalHeight,
        [&](const typename SizeType::Fixed& fixedStyleLogicalHeight) {
            // HTML tables size as though CSS height includes border/padding, CSS tables do not.
            LayoutUnit borders;
            // FIXME: We cannot apply box-sizing: content-box on <table> which other browsers allow.
            if (is<HTMLTableElement>(checkedThis->element()) || checkedThis->style().boxSizing() == BoxSizing::BorderBox)
                borders = borderAndPadding;
            return Style::evaluate<LayoutUnit>(fixedStyleLogicalHeight, checkedThis->style().usedZoomForLength()) - borders;
        },
        [&](const typename SizeType::Percentage&) {
            return checkedThis->computePercentageLogicalHeight(styleLogicalHeight).value_or(0_lu);
        },
        [&](const typename SizeType::Calc& calc) {
            return checkedThis->computePercentageLogicalHeight(calc).value_or(0_lu);
        },
        [&](Style::IsIntrinsicOrStretchSizeKeyword auto const&) {
            return checkedThis->computeSizingKeywordLogicalContentHeightUsing(styleLogicalHeight, checkedThis->logicalHeight() - borderAndPadding, borderAndPadding).value_or(0_lu);
        },
        // The remaining keywords are not valid computed values for a table's logical height. They are
        // enumerated explicitly (rather than caught by a generic handler) so that adding a new keyword
        // to any of the sizing types fails to compile here and forces this switch to be revisited.
        [&](const CSS::Keyword::Auto&) {
            ASSERT_NOT_REACHED();
            return 0_lu;
        },
        [&](const CSS::Keyword::None&) {
            ASSERT_NOT_REACHED();
            return 0_lu;
        },
        [&](const CSS::Keyword::Intrinsic&) {
            ASSERT_NOT_REACHED();
            return 0_lu;
        },
        [&](const CSS::Keyword::MinIntrinsic&) {
            ASSERT_NOT_REACHED();
            return 0_lu;
        }
    );
}

void RenderTable::layoutCaption(RenderTableCaption& caption)
{
    LayoutRect captionRect(caption.borderBoxRectInContainer());

    if (caption.needsLayout()) {
        // The margins may not be available but ensure the caption is at least located beneath any previous sibling caption
        // so that it does not mistakenly think any floats in the previous caption intrude into it.
        caption.setLogicalLocation(LayoutPoint(caption.marginStart(), caption.marginBefore() + logicalHeight()));
        // If RenderTableCaption ever gets a layout() function, use it here.
        caption.layoutIfNeeded();
    }
    // Apply the margins to the location now that they are definitely available from layout
    caption.setLogicalLocation(LayoutPoint(caption.marginStart(), caption.marginBefore() + logicalHeight()));

    if (!selfNeedsLayout() && caption.checkForRepaintDuringLayout())
        caption.repaintDuringLayoutIfMoved(captionRect);

    // When caption has a different writing mode, we need to use the caption's size in the table's writing mode.
    LayoutUnit captionLogicalHeightInTableWritingMode;
    if (caption.writingMode().isOrthogonal(writingMode()))
        captionLogicalHeightInTableWritingMode = caption.logicalWidth();
    else
        captionLogicalHeightInTableWritingMode = caption.logicalHeight();

    setLogicalHeight(logicalHeight() + captionLogicalHeightInTableWritingMode + caption.marginBefore() + caption.marginAfter());
}

void RenderTable::layoutCaptions(BottomCaptionLayoutPhase bottomCaptionLayoutPhase)
{
    if (m_captions.isEmpty())
        return;
    // FIXME: Collapse caption margin.
    for (auto& caption : m_captions) {
        if ((bottomCaptionLayoutPhase == BottomCaptionLayoutPhase::Yes && caption->style().captionSide() != CaptionSide::Bottom)
            || (bottomCaptionLayoutPhase == BottomCaptionLayoutPhase::No && caption->style().captionSide() == CaptionSide::Bottom))
            continue;
        layoutCaption(*caption);
    }
}

void RenderTable::distributeExtraLogicalHeight(LayoutUnit extraLogicalHeight)
{
    if (extraLogicalHeight <= 0)
        return;

    // Collect tbody sections separately from thead/tfoot
    Vector<RenderTableSection*> tbodySections;
    for (CheckedPtr section = topSection(); section; section = sectionBelow(section)) {
        // A section is a tbody if it's not the header or footer.
        if (section != m_head.get() && section != m_foot.get())
            tbodySections.append(section);
    }

    // If we have tbody sections, distribute all extra height to them only.
    // This matches the expected behavior where thead/tfoot keep their intrinsic size.
    if (!tbodySections.isEmpty()) {
        LayoutUnit totalTBodyHeight = 0;
        for (auto& section : tbodySections)
            totalTBodyHeight += section->logicalHeight();

        // Distribute proportionally to each tbody's intrinsic height; if all tbodies
        // are empty, distribute equally. The last section absorbs any rounding remainder.
        auto shareForSection = [&](size_t sectionIndex) -> LayoutUnit {
            if (totalTBodyHeight > 0)
                return (extraLogicalHeight * tbodySections[sectionIndex]->logicalHeight()) / totalTBodyHeight;
            return extraLogicalHeight / tbodySections.size();
        };

        LayoutUnit remainingHeight = extraLogicalHeight;
        for (size_t sectionIndex = 0; sectionIndex < tbodySections.size(); ++sectionIndex) {
            LayoutUnit extraHeightForSection;
            if (sectionIndex == tbodySections.size() - 1)
                extraHeightForSection = remainingHeight;
            else {
                extraHeightForSection = shareForSection(sectionIndex);
                remainingHeight -= extraHeightForSection;
            }

            tbodySections[sectionIndex]->distributeExtraLogicalHeightToRows(extraHeightForSection);
        }
        return;
    }

    // No tbody sections - fall back to distributing to thead or tfoot.
    if (CheckedPtr section = topSection())
        section->distributeExtraLogicalHeightToRows(extraLogicalHeight);
}

void RenderTable::simplifiedNormalFlowLayoutImplementation()
{
    for (auto& caption : m_captions)
        caption->layoutIfNeeded();
    for (RenderTableSection* section = topSection(); section; section = sectionBelow(section)) {
        section->layoutIfNeeded();
        section->layoutRows();
        section->computeOverflowFromCells();
        section->addVisualEffectOverflow();
    }
}

void RenderTable::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());

    if (simplifiedLayout())
        return;

    recalcSectionsIfNeeded();
    // FIXME: We should do this recalc lazily in borderStart/borderEnd so that we don't have to make sure
    // to call this before we call borderStart/borderEnd to avoid getting a stale value.
    recalcBordersInRowDirection();
    bool sectionMoved = false;
    LayoutUnit movedSectionLogicalTop;
    unsigned sectionCount = 0;
    bool shouldCacheContentLogicalHeightForFlexItem = true;

    LayoutRepainter repainter(*this);
    {
        LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());

        LayoutUnit oldLogicalWidth = logicalWidth();
        LayoutUnit oldLogicalHeight = logicalHeight();
        updateLogicalWidth();
        if (logicalWidth() != oldLogicalWidth) {
            for (auto& caption : m_captions)
                caption->setNeedsLayout(MarkingBehavior::MarkOnlyThis);
        }
        resetLogicalHeightBeforeLayoutIfNeeded();
        // FIXME: The optimisation below doesn't work since the internal table
        // layout could have changed. We need to add a flag to the table
        // layout that tells us if something has changed in the min max
        // calculations to do it correctly.
        //     if ( oldWidth != width() || columns.size() + 1 != columnPos.size() )
        m_tableLayout->layout();

        LayoutUnit totalSectionLogicalHeight;
        LayoutUnit oldTableLogicalTop;
        for (auto& caption : m_captions) {
            if (caption->style().captionSide() == CaptionSide::Bottom)
                continue;
            oldTableLogicalTop += caption->logicalHeight() + caption->marginBefore() + caption->marginAfter();
        }

        bool collapsing = collapseBorders();

        for (auto& child : childrenOfType<RenderElement>(*this)) {
            if (CheckedPtr section = dynamicDowncast<RenderTableSection>(child)) {
                if (m_columnLogicalWidthChanged)
                    section->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
                section->layoutIfNeeded();
                totalSectionLogicalHeight += section->calcRowLogicalHeight();
                if (collapsing)
                    section->recalcOuterBorder();
                ASSERT(!section->needsLayout());
            } else if (CheckedPtr column = dynamicDowncast<RenderTableCol>(child)) {
                column->layoutIfNeeded();
                ASSERT(!column->needsLayout());
            }
        }

        // If any table section moved vertically, we will just repaint everything from that
        // section down (it is quite unlikely that any of the following sections
        // did not shift).
        layoutCaptions();
        if (!m_captions.isEmpty() && logicalHeight() != oldTableLogicalTop) {
            sectionMoved = true;
            movedSectionLogicalTop = std::min(logicalHeight(), oldTableLogicalTop);
        }

        LayoutUnit borderAndPaddingBefore = borderBefore() + (collapsing ? 0_lu : paddingBefore());
        LayoutUnit borderAndPaddingAfter = borderAfter() + (collapsing ? 0_lu : paddingAfter());

        setLogicalHeight(logicalHeight() + borderAndPaddingBefore);

        LayoutUnit computedLogicalHeight;

        if (!isOutOfFlowPositioned())
            updateLogicalHeight();
        else {
            // Can't call updateLogicalHeight here - it would set logicalHeight breaking section positioning below (sections accumulate from borderAndPaddingBefore, not from the final table height).
            auto computedValues = computeLogicalHeight(logicalHeight(), 0_lu);
            computedLogicalHeight = computedValues.extent - borderAndPaddingBefore - borderAndPaddingAfter - sumCaptionsLogicalHeight();
        }

        auto& logicalHeightLength = style().logicalHeight();
        if (!isOutOfFlowPositioned() && (logicalHeightLength.isIntrinsicOrStretch() || (logicalHeightLength.isSpecified() && logicalHeightLength.isPossiblyPositive())))
            computedLogicalHeight = convertStyleLogicalHeightToComputedHeight(logicalHeightLength);

        if (auto overridingLogicalHeight = this->overridingBorderBoxLogicalHeight())
            computedLogicalHeight = std::max(computedLogicalHeight, *overridingLogicalHeight - (borderAndPaddingBefore + borderAndPaddingAfter) - sumCaptionsLogicalHeight());

        if (!shouldIgnoreLogicalMinMaxHeightSizes()) {
            auto& logicalMaxHeightLength = style().logicalMaxHeight();
            if (logicalMaxHeightLength.isStretch() || logicalMaxHeightLength.isSpecified()) {
                LayoutUnit computedMaxLogicalHeight = convertStyleLogicalHeightToComputedHeight(logicalMaxHeightLength);
                computedLogicalHeight = std::min(computedLogicalHeight, computedMaxLogicalHeight);
            }

            auto logicalMinHeightLength = style().logicalMinHeight();
            if (logicalMinHeightLength.isMinContent() || logicalMinHeightLength.isMaxContent() || logicalMinHeightLength.isFitContent())
                logicalMinHeightLength = CSS::Keyword::Auto { };
            if (logicalMinHeightLength.isIntrinsicOrStretch() || logicalMinHeightLength.isSpecified()) {
                LayoutUnit computedMinLogicalHeight = convertStyleLogicalHeightToComputedHeight(logicalMinHeightLength);
                computedLogicalHeight = std::max(computedLogicalHeight, computedMinLogicalHeight);
            }
        }

        distributeExtraLogicalHeight(computedLogicalHeight - totalSectionLogicalHeight);

        for (RenderTableSection* section = topSection(); section; section = sectionBelow(section))
            section->layoutRows();

        if (!topSection() && computedLogicalHeight > totalSectionLogicalHeight && !document().inQuirksMode()) {
            // Completely empty tables (with no sections or anything) should at least honor their
            // overriding or specified height in strict mode, but this value will not be cached.
            shouldCacheContentLogicalHeightForFlexItem = false;
            auto tableLogicalHeight = [&] {
                if (auto overridingLogicalHeight = this->overridingBorderBoxLogicalHeight())
                    return *overridingLogicalHeight - borderAndPaddingAfter;
                return logicalHeight() + computedLogicalHeight;
            };
            setLogicalHeight(tableLogicalHeight());
        }

        LayoutUnit sectionLogicalLeft = writingMode().isLogicalLeftInlineStart() ? borderStart() : borderEnd();
        if (!collapsing)
            sectionLogicalLeft += writingMode().isLogicalLeftInlineStart() ? paddingStart() : paddingEnd();

        // position the table sections
        RenderTableSection* section = topSection();
        while (section) {
            sectionCount++;
            if (!sectionMoved && section->logicalTop() != logicalHeight()) {
                sectionMoved = true;
                movedSectionLogicalTop = std::min(logicalHeight(), section->logicalTop()) + (writingMode().isHorizontal() ? section->visualOverflowRect().y() : section->visualOverflowRect().x());
            }
            section->setLogicalLocation(LayoutPoint(sectionLogicalLeft, logicalHeight()));

            setLogicalHeight(logicalHeight() + section->logicalHeight());
            section->addVisualEffectOverflow();
            
            section = sectionBelow(section);
        }

        setLogicalHeight(logicalHeight() + borderAndPaddingAfter);

        layoutCaptions(BottomCaptionLayoutPhase::Yes);

        if (isOutOfFlowPositioned())
            updateLogicalHeight();

        // Layout was changed, so probably borders too.
        invalidateCollapsedBorders();

        // The location or height of one or more sections may have changed.
        invalidateCachedColumnOffsets();

        computeInFlowOverflow(flippedContentBoxRect());

        // table can be containing block of positioned elements.
        bool dimensionChanged = oldLogicalWidth != logicalWidth() || oldLogicalHeight != logicalHeight();
        layoutOutOfFlowBoxes(dimensionChanged ? RelayoutChildren::Yes : RelayoutChildren::No);
        addOverflowFromOutOfFlowBoxes();

        updateLayerTransform();
    }

    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (layoutState && layoutState->pageLogicalHeight())
        setPageLogicalOffset(layoutState->pageLogicalOffset(this, logicalTop()));

    bool didFullRepaint = repainter.repaintAfterLayout();
    // Repaint with our new bounds if they are different from our old bounds.
    if (!didFullRepaint && sectionMoved) {
        if (writingMode().isHorizontal())
            repaintRectangle(LayoutRect(visualOverflowRect().x(), movedSectionLogicalTop, visualOverflowRect().width(), visualOverflowRect().maxY() - movedSectionLogicalTop));
        else
            repaintRectangle(LayoutRect(movedSectionLogicalTop, visualOverflowRect().y(), visualOverflowRect().maxX() - movedSectionLogicalTop, visualOverflowRect().height()));
    }

    bool paginated = layoutState && layoutState->isPaginated();
    if (sectionCount && sectionMoved && paginated) {
        // FIXME: Table layout should always stabilize even when section moves (see webkit.org/b/174412).
        if (m_recursiveSectionMovedWithPaginationLevel < sectionCount) {
            SetForScope recursiveSectionMovedWithPaginationLevel(m_recursiveSectionMovedWithPaginationLevel, m_recursiveSectionMovedWithPaginationLevel + 1);
            markForPaginationRelayoutIfNeeded();
            layoutIfNeeded();
        } else
            ASSERT_NOT_REACHED();
    }
    
    // FIXME: This value isn't the intrinsic content logical height, but we need
    // to update the value as its used by flexbox layout. crbug.com/367324
    if (shouldCacheContentLogicalHeightForFlexItem) {
        if (CheckedPtr flexContainer = dynamicDowncast<RenderFlexibleBox>(parent()))
            flexContainer->setFlexItemContentLogicalHeightIfNeeded(*this, contentBoxLogicalHeight());
    }

    m_columnLogicalWidthChanged = false;
    clearNeedsLayout();
}

void RenderTable::addOverflowFromInFlowChildrenImplementation(OptionSet<ComputeOverflowOptions> options)
{
    UNUSED_PARAM(options);

    // Add overflow from borders.
    // Technically it's odd that we are incorporating the borders into layout overflow, which is only supposed to be about overflow from our
    // descendant objects, but since tables don't support overflow:auto, this works out fine.
    if (collapseBorders()) {
        LayoutUnit rightBorderOverflow = borderBoxWidth() + outerBorderRight() - borderRight();
        LayoutUnit leftBorderOverflow = borderLeft() - outerBorderLeft();
        LayoutUnit bottomBorderOverflow = borderBoxHeight() + outerBorderBottom() - borderBottom();
        LayoutUnit topBorderOverflow = borderTop() - outerBorderTop();
        LayoutRect borderOverflowRect(leftBorderOverflow, topBorderOverflow, rightBorderOverflow - leftBorderOverflow, bottomBorderOverflow - topBorderOverflow);
        if (borderOverflowRect != borderBoxRect()) {
            // Do NOT add layout overflow for collapsed borders — they are a
            // painting artifact and must not inflate the scroll container's
            // scrollWidth/scrollHeight.
            // See https://github.com/w3c/csswg-drafts/issues/6230
            addVisualOverflow(borderOverflowRect);
        }
    }

    // Add overflow from our caption.
    for (auto& caption : m_captions) {
        if (caption)
            addOverflowFromContainedBox(*caption);
    }

    // Add overflow from our sections.
    for (auto* section = topSection(); section; section = sectionBelow(section))
        addOverflowFromContainedBox(*section);
}

std::pair<LayoutUnit, LayoutUnit> RenderTable::computeIntrinsicLogicalWidths(TableIntrinsics intrinsics) const
{
    recalcSectionsIfNeeded();
    // FIXME: Do the recalc in borderStart/borderEnd and make those const_cast this call.
    // Then m_borderStart/m_borderEnd will be transparent a cache and it removes the possibility
    // of reading out stale values.
    // FIXME: Restructure the table layout code so that we can make this method const.
    // FIXME: We should include captions widths here like we do in computeIntrinsicLogicalWidthContributions.
    const_cast<RenderTable*>(this)->recalcBordersInRowDirection();
    return const_cast<RenderTable*>(this)->m_tableLayout->computeIntrinsicLogicalWidths(intrinsics);
}

std::pair<LayoutUnit, LayoutUnit> RenderTable::computeIntrinsicLogicalWidthsImplementation() const
{
    return computeIntrinsicLogicalWidths(TableIntrinsics::ForLayout);
}

std::pair<LayoutUnit, LayoutUnit> RenderTable::computeIntrinsicKeywordLogicalWidthsImplementation() const
{
    return computeIntrinsicLogicalWidths(TableIntrinsics::ForKeyword);
}

void RenderTable::computeIntrinsicLogicalWidthContributionsImplementation()
{
    ASSERT(hasInvalidContentLogicalWidths());

    std::tie(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution) = computeIntrinsicLogicalWidths();

    LayoutUnit bordersPaddingAndSpacing = bordersPaddingAndSpacingInRowDirection();
    m_minContentLogicalWidthContribution += bordersPaddingAndSpacing;
    m_maxContentLogicalWidthContribution += bordersPaddingAndSpacing;

    m_tableLayout->applyContentLogicalWidthQuirks(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution);

    for (auto& caption : m_captions) {
        LayoutUnit captionMinWidth = caption->minContentLogicalWidthContribution();
        captionMinWidth += marginIntrinsicLogicalWidthForChild(*caption);

        m_minContentLogicalWidthContribution = std::max(m_minContentLogicalWidthContribution, captionMinWidth);
    }
    m_maxContentLogicalWidthContribution = std::max(m_maxContentLogicalWidthContribution, m_minContentLogicalWidthContribution);

    auto& styleToUse = style();
    // FIXME: This should probably be checking for isSpecified since you should be able to use percentage or calc values for min-width.
    if (auto fixedLogicalMinWidth = styleToUse.logicalMinWidth().tryFixed(); fixedLogicalMinWidth && fixedLogicalMinWidth->isPositive()) {
        m_maxContentLogicalWidthContribution = std::max(m_maxContentLogicalWidthContribution, adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalMinWidth));
        m_minContentLogicalWidthContribution = std::max(m_minContentLogicalWidthContribution, adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalMinWidth));
    }

    // FIXME: This should probably be checking for isSpecified since you should be able to use percentage or calc values for maxWidth.
    if (auto fixedLogicalMaxWidth = styleToUse.logicalMaxWidth().tryFixed()) {
        m_maxContentLogicalWidthContribution = std::min(m_maxContentLogicalWidthContribution, adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalMaxWidth));
        m_maxContentLogicalWidthContribution = std::max(m_maxContentLogicalWidthContribution, m_minContentLogicalWidthContribution);
    }

    // FIXME: We should be adding borderAndPaddingLogicalWidth here, but m_tableLayout->computeIntrinsicLogicalWidthContributions already does,
    // so a bunch of tests break doing this naively.
    clearContentLogicalWidthsInvalidation();

    // Row widths are set by the section, not computed from preferred widths,
    // so their dirty bit is never cleared by the normal preferred width
    // computation. Clear it here so it doesn't block subsequent invalidation
    // from propagating through the row to the table.
    for (CheckedPtr section = topSection(); section; section = sectionBelow(section)) {
        section->clearContentLogicalWidthsInvalidation();
        for (CheckedPtr row = section->firstRow(); row; row = row->nextRow())
            row->clearContentLogicalWidthsInvalidation();
    }
}

void RenderTable::markForPaginationRelayoutIfNeededImplementation()
{
    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (!layoutState || !layoutState->isPaginated() || (!layoutState->pageLogicalHeightChanged() && (!layoutState->pageLogicalHeight() || layoutState->pageLogicalOffset(this, logicalTop()) == pageLogicalOffset())))
        return;
    
    // When a table moves, we have to dirty all of the sections too.
    setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    for (auto& child : childrenOfType<RenderTableSection>(*this)) {
        if (!child.needsLayout())
            child.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    }
}

// The sizing strategy of a table: fixed table layout when the style asks for it, auto table layout otherwise
// (according to the CSS2 spec, fixed table layout is only used if an explicit width is specified on the table).
// RenderTable::styleDidChange used to construct these itself; it now asks the layout family, so the tree half
// names neither algorithm.
static std::unique_ptr<TableLayout> createSizingStrategy(RenderTable& table)
{
    if (table.style().isFixedTableLayout())
        return makeUnique<FixedTableLayout>(&table);
    return makeUnique<AutoTableLayout>(&table);
}

// The integrated layout family of the table renderers: each operation runs the original body.
class IntegratedRenderTableLayout final : public RenderTableLayoutClient, public RefCounted<IntegratedRenderTableLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    std::unique_ptr<TableLayout> createSizingStrategy(RenderTable& renderer) final { return WebCore::createSizingStrategy(renderer); }

    // A table that got its style before its context had a layout service has no sizing strategy yet
    // (RenderTable::styleDidChange could not ask for one), so the operations that use the strategy make sure
    // it exists. In the integrated engine every table has its strategy from its first style.
    static void ensureSizingStrategy(const RenderTable& renderer)
    {
        if (!renderer.m_tableLayout)
            const_cast<RenderTable&>(renderer).m_tableLayout = WebCore::createSizingStrategy(const_cast<RenderTable&>(renderer));
    }

    void updateLogicalWidth(RenderTable& renderer) final { ensureSizingStrategy(renderer); renderer.updateLogicalWidthImplementation(); }
    void simplifiedNormalFlowLayout(RenderTable& renderer) final { renderer.simplifiedNormalFlowLayoutImplementation(); }
    void layout(RenderTable& renderer) final { ensureSizingStrategy(renderer); renderer.layoutImplementation(); }
    void addOverflowFromInFlowChildren(RenderTable& renderer, OptionSet<RenderBlock::ComputeOverflowOptions> options) final { renderer.addOverflowFromInFlowChildrenImplementation(options); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderTable& renderer) final { ensureSizingStrategy(renderer); return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicKeywordLogicalWidths(const RenderTable& renderer) final { ensureSizingStrategy(renderer); return renderer.computeIntrinsicKeywordLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderTable& renderer) final { ensureSizingStrategy(renderer); renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    void markForPaginationRelayoutIfNeeded(RenderTable& renderer) final { renderer.markForPaginationRelayoutIfNeededImplementation(); }

    void layout(RenderTableSection& renderer) final { renderer.layoutImplementation(); }

    void layout(RenderTableRow& renderer) final { renderer.layoutImplementation(); }

    void computeIntrinsicLogicalWidthContributions(RenderTableCell& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderTableCell& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    void updateLogicalWidth(RenderTableCell& renderer) final { renderer.updateLogicalWidthImplementation(); }
    void layout(RenderTableCell& renderer) final { renderer.layoutImplementation(); }
};

void installRenderTableLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderTableLayoutClient>(adoptRef(*new IntegratedRenderTableLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
