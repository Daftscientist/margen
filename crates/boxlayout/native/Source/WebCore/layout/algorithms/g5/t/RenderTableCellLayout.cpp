/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2016-2017 Google Inc. All rights reserved.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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

// RenderTableCell's layout half (G5 T): the cell's layout, the width the table gives it, the intrinsic
// padding that aligns its content in the row, its height for row sizing and its widths for column sizing.
// These are RenderTableCell member definitions moved here unchanged from rendering/RenderTableCell.cpp,
// which keeps the spans, the collapsed border values and widths, padding, repaint rects and the baseline.
// The members RenderTableCell.cpp forwards are defined here as RenderTableCell::<name>Implementation and
// reached through IntegratedRenderTableLayout (layout/algorithms/g5/t/RenderTableLayout.cpp); the ones only
// layout code calls keep their names.

#include "config.h"
#include "RenderTableCell.h"

#include "BackgroundPainter.h"
#include "BorderPainter.h"
#include "CollapsedBorderValue.h"
#include "ElementInlines.h"
#include "FloatQuad.h"
#include "GraphicsContext.h"
#include "HTMLNames.h"
#include "HTMLTableCellElement.h"
#include "HTMLTableRowElement.h"
#include "LayoutScope.h"
#include "PaintInfo.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderObjectInlines.h"
#include "RenderTableCellInlines.h"
#include "RenderTableCol.h"
#include "RenderTableInlines.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleBoxShadow.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "TransformState.h"
#include <ranges>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

#if ENABLE(MATHML)
#include "MathMLNames.h"
#endif

namespace WebCore {

using namespace HTMLNames;

void RenderTableCell::computeIntrinsicLogicalWidthContributionsImplementation()
{
    // The child cells rely on the grids up in the sections to do their computeIntrinsicLogicalWidthContributions work.
    // Normally the sections are set up early, as table cells are added, but relayout can cause the cells to be freed, leaving stale pointers in the sections' grids.
    // We must refresh those grids before the child cells try to use them.
    table()->recalcSectionsIfNeeded();

    // We don't want the preferred width from children to be affected by any
    // notional height on the cell, such as can happen when a percent sized image
    // scales up its width to match the available height. Setting a zero override
    // height prevents this from happening.
    auto overridingLogicalHeight = this->overridingBorderBoxLogicalHeight();
    if (overridingLogicalHeight)
        setOverridingBorderBoxLogicalHeight({ });
    RenderBlockFlow::computeIntrinsicLogicalWidthContributions();
    if (overridingLogicalHeight)
        setOverridingBorderBoxLogicalHeight(*overridingLogicalHeight);

    if (!element() || !document().inQuirksMode() || !element()->hasAttributeWithoutSynchronization(nowrapAttr))
        return;

    auto [ logicalWidth, usedZoom ] = styleOrColLogicalWidth();
    if (auto fixedLogicalWidth = logicalWidth.tryFixed()) {
        // In quirks mode, when nowrap is set on a cell that also has an explicit fixed width,
        // WinIE/Moz treat the fixed width as the minimum width of the cell. Affected the top
        // of hiptop.com.
        m_minContentLogicalWidthContribution = std::max(adjustBorderBoxLogicalWidthForBoxSizing(LayoutUnit(fixedLogicalWidth->resolveZoom(usedZoom))), m_minContentLogicalWidthContribution);
    }
}

bool RenderTableCell::computeIntrinsicPadding(LayoutUnit heightConstraint)
{
    auto oldIntrinsicPaddingBefore = LayoutUnit { };
    auto oldIntrinsicPaddingAfter = LayoutUnit { };
    // logicalHeight() here means orginal border box height (i.e. no column stretching for orthogonal box).
    auto borderBoxLogicalHeight = LayoutUnit { };
    if (!isOrthogonal()) {
        oldIntrinsicPaddingBefore = intrinsicPaddingBefore();
        oldIntrinsicPaddingAfter = intrinsicPaddingAfter();
        borderBoxLogicalHeight = logicalHeight();
    } else {
        ASSERT(m_orthogonalCellContentIntrinsicHeight);
        borderBoxLogicalHeight = m_orthogonalCellContentIntrinsicHeight.value_or(0_lu) + RenderBlockFlow::paddingBefore() + RenderBlockFlow::paddingAfter() + borderBefore() + borderAfter();
        oldIntrinsicPaddingBefore = { };
        oldIntrinsicPaddingAfter = { };
    }
    auto borderBoxLogicalHeightWithoutIntrinsicPadding = borderBoxLogicalHeight - (oldIntrinsicPaddingBefore + oldIntrinsicPaddingAfter);

    auto intrinsicPaddingBefore = oldIntrinsicPaddingBefore;
    auto alignment = style().verticalAlign();
    if (auto alignContent = style().alignContent(); !alignContent.isNormal()) {
        auto resolveAlignedContent = alignContent.resolve();
        // align-content overrides vertical-align
        if (resolveAlignedContent.position() == ContentPosition::Baseline)
            alignment = CSS::Keyword::Baseline { };
        else if (resolveAlignedContent.isCentered())
            alignment = CSS::Keyword::Middle { };
        else if (resolveAlignedContent.isStartward())
            alignment = CSS::Keyword::Top { };
        else if (resolveAlignedContent.isEndward())
            alignment = CSS::Keyword::Bottom { };
    }

    auto applyStandard = [&] {
        auto baseline = cellBaselinePosition();
        if (!firstInFlowChild() && baseline == borderAndPaddingBefore()) {
            // If baseline equals borderAndPaddingBefore(), there is no real content.
            intrinsicPaddingBefore = 0;
            return;
        }

        auto needsIntrinsicPadding = baseline > borderAndPaddingBefore() || !borderBoxLogicalHeight;
        if (needsIntrinsicPadding)
            intrinsicPaddingBefore = section()->rowBaseline(rowIndex()) - (baseline - oldIntrinsicPaddingBefore);
    };

    WTF::switchOn(alignment,
        [&](const CSS::Keyword::Sub&) {
            applyStandard();
        },
        [&](const CSS::Keyword::Super&) {
            applyStandard();
        },
        [&](const CSS::Keyword::TextTop&) {
            applyStandard();
        },
        [&](const CSS::Keyword::TextBottom&) {
            applyStandard();
        },
        [&](const CSS::Keyword::Baseline&) {
            applyStandard();
        },
        [&](const CSS::Keyword::Top&) {
            // Do nothing.
        },
        [&](const CSS::Keyword::Middle&) {
            intrinsicPaddingBefore = (heightConstraint - borderBoxLogicalHeightWithoutIntrinsicPadding) / 2;
        },
        [&](const CSS::Keyword::Bottom&) {
            intrinsicPaddingBefore = heightConstraint - borderBoxLogicalHeightWithoutIntrinsicPadding;
        },
        [&](const CSS::Keyword::WebkitBaselineMiddle&) {
            // Do nothing.
        },
        [&](const Style::VerticalAlign::LengthPercentage&) {
            applyStandard();
        }
    );

    LayoutUnit intrinsicPaddingAfter = heightConstraint - borderBoxLogicalHeightWithoutIntrinsicPadding - intrinsicPaddingBefore;
    setIntrinsicPaddingBefore(intrinsicPaddingBefore);
    setIntrinsicPaddingAfter(intrinsicPaddingAfter);

    return intrinsicPaddingBefore != oldIntrinsicPaddingBefore || intrinsicPaddingAfter != oldIntrinsicPaddingAfter;
}

RenderBox::LogicalExtentComputedValues RenderTableCell::computeLogicalHeightImplementation(LayoutUnit logicalHeight, LayoutUnit logicalTop) const
{
    if (isOrthogonal()) {
        // Note that at this point, contentBoxLogicalHeight means content height.
        m_orthogonalCellContentIntrinsicHeight = contentBoxLogicalHeight();
    }
    return RenderBlockFlow::computeLogicalHeight(logicalHeight, logicalTop);
}

void RenderTableCell::updateLogicalWidthImplementation()
{
    if (isComputingPreferredSize()) {
        // While table layout sets the final logical width for cells, in case of
        // preferred width computation for orthogonal content, we have
        // to follow normal layout flow to be able to compute logical height.
        RenderBlockFlow::updateLogicalWidth();
        return;
    }
    if (auto logicalWidth = overridingBorderBoxLogicalWidth())
        setLogicalWidth(*logicalWidth);
}

LayoutUnit RenderTableCell::logicalHeightForRowSizing() const
{
    auto logicalSizeForRowSizing = [&] {
        if (!isOrthogonal())
            return logicalHeight() - (intrinsicPaddingBefore() + intrinsicPaddingAfter());
        LogicalExtentComputedValues values;
        computeLogicalWidth(values);
        return values.extent;
    };
    // FIXME: This function does too much work, and is very hot during table layout!
    auto usedLogicalSize = logicalSizeForRowSizing();
    auto specifiedSize = !isOrthogonal() ? style().logicalHeight() : style().logicalWidth();
    if (!specifiedSize.isSpecified())
        return usedLogicalSize;
    auto computedLogicalSize = Style::evaluate<LayoutUnit>(specifiedSize, 0_lu, style().usedZoomForLength());
    // In strict mode, box-sizing: content-box do the right thing and actually add in the border and padding.
    // Call computedCSSPadding* directly to avoid including implicitPadding.
    if (!document().inQuirksMode() && style().boxSizing() != BoxSizing::BorderBox)
        computedLogicalSize += computedCSSPaddingBefore() + computedCSSPaddingAfter() + borderBefore() + borderAfter();
    return std::max(computedLogicalSize, usedLogicalSize);
}

void RenderTableCell::setCellLogicalWidth(LayoutUnit logicalWidthInTableDirection)
{
    auto logicalSizeInTableDirection = !isOrthogonal() ? logicalWidth() : logicalHeight();
    if (logicalWidthInTableDirection == logicalSizeInTableDirection)
        return;

    setNeedsLayout(MarkingBehavior::MarkOnlyThis);
    setCellWidthChanged(true);

    if (!isOrthogonal()) {
        setLogicalWidth(logicalWidthInTableDirection);
        return;
    }

    setLogicalHeight(logicalWidthInTableDirection);
    // As table layout drives the size of table cells, we have to prevent regular layout flow from
    // overriding this height value. This is similar to how RenderTableCell handles logical widths by overriding ::updateLogicalWidth.
    setOverridingBorderBoxLogicalHeight(logicalWidthInTableDirection);
}

void RenderTableCell::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;

    int oldCellBaseline = cellBaselinePosition();

    auto scope = LayoutScope { *this };
    layoutBlock(cellWidthChanged() ? RelayoutChildren::Yes : RelayoutChildren::No);

    // If we have replaced content, the intrinsic height of our content may have changed since the last time we laid out. If that's the case the intrinsic padding we used
    // for layout (the padding required to push the contents of the cell down to the row's baseline) is included in our new height and baseline and makes both
    // of them wrong. So if our content's intrinsic height has changed push the new content up into the intrinsic padding and relayout so that the rest of
    // table and row layout can use the correct baseline and height for this cell.
    if (isBaselineAligned() && section()->rowBaseline(rowIndex()) && cellBaselinePosition() > section()->rowBaseline(rowIndex())) {
        LayoutUnit newIntrinsicPaddingBefore = std::max<LayoutUnit>(0, intrinsicPaddingBefore() - std::max<LayoutUnit>(0, cellBaselinePosition() - oldCellBaseline));
        setIntrinsicPaddingBefore(newIntrinsicPaddingBefore);
        setNeedsLayout(MarkingBehavior::MarkOnlyThis);
        layoutBlock(cellWidthChanged() ? RelayoutChildren::Yes : RelayoutChildren::No);
    }
    invalidateHasEmptyCollapsedBorders();
    
    // FIXME: This value isn't the intrinsic content logical height, but we need
    // to update the value as its used by flexbox layout. crbug.com/367324
    if (CheckedPtr flexContainer = dynamicDowncast<RenderFlexibleBox>(parent()))
        flexContainer->setFlexItemContentLogicalHeightIfNeeded(*this, contentBoxLogicalHeight());

    setCellWidthChanged(false);
}

void RenderTableCell::setOverridingLogicalHeightFromRowHeight(LayoutUnit rowHeight)
{
    clearIntrinsicPadding();
    setOverridingBorderBoxLogicalHeight(rowHeight);
}

LayoutUnit RenderTableCell::minLogicalWidthForColumnSizing()
{
    if (!isOrthogonal())
        return RenderBlockFlow::minContentLogicalWidthContribution();

    auto computingPreferredSize = SetForScope<bool> { m_isComputingPreferredSize, true };
    setNeedsLayout(MarkingBehavior::MarkOnlyThis);
    layoutIfNeeded();
    ASSERT(m_orthogonalCellContentIntrinsicHeight.has_value());
    return std::max(logicalHeight(), m_orthogonalCellContentIntrinsicHeight.value_or(0_lu));
}

LayoutUnit RenderTableCell::maxLogicalWidthForColumnSizing()
{
    if (!isOrthogonal())
        return RenderBlockFlow::maxContentLogicalWidthContribution();

    auto computingPreferredSize = SetForScope<bool> { m_isComputingPreferredSize, true };
    setNeedsLayout(MarkingBehavior::MarkOnlyThis);
    layoutIfNeeded();
    ASSERT(m_orthogonalCellContentIntrinsicHeight.has_value());
    return std::max(logicalHeight(), m_orthogonalCellContentIntrinsicHeight.value_or(0_lu));
}

} // namespace WebCore
