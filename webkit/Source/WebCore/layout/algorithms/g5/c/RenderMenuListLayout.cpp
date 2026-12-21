/*
 * This file is part of the select element renderer in WebCore.
 *
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies).
 * Copyright (C) 2006-2026 Apple Inc. All rights reserved.
 *               2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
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
 *
 */

// RenderMenuList's layout half (G5 C1): the intrinsic width of a pop-up menu (the widest option, the
// theme's minimum and the internal padding of the popup) and, on iOS, the pill-shaped border radius that
// depends on the laid out height. These are RenderMenuList member definitions moved here unchanged from
// rendering/RenderMenuList.cpp, which forwards to them through IntegratedNativeControlLayout
// (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where each is RenderMenuList::<name>Implementation.

#include "config.h"
#include "RenderMenuList.h"

#include "CSSFontSelector.h"
#include "ColorBlending.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "HTMLOptionElement.h"
#include "HTMLSelectElement.h"
#include "LayoutIntegrationLineLayout.h"
#include "NodeRenderStyle.h"
#include "PlatformRenderTheme.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderTheme.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "TextRun.h"
#include <math.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

std::pair<LayoutUnit, LayoutUnit> RenderMenuList::computeIntrinsicLogicalWidthsImplementation() const
{
    if (style().fieldSizing() == FieldSizing::Content)
        return RenderFlexibleBox::computeIntrinsicLogicalWidths();

    auto minimumSize = LayoutUnit { theme().minimumMenuListSize(style()) };
    auto maxLogicalWidth = shouldApplySizeContainment() ? minimumSize : std::max(LayoutUnit { m_optionsWidth }, minimumSize);

    auto internalPadding = theme().popupInternalPaddingBox(style());
    if (auto start = internalPadding.start(writingMode()).tryFixed())
        maxLogicalWidth += LayoutUnit(start->resolveZoom(style().usedZoomForLength()));
    if (auto end = internalPadding.end(writingMode()).tryFixed())
        maxLogicalWidth += LayoutUnit(end->resolveZoom(style().usedZoomForLength()));

    if (shouldApplySizeOrInlineSizeContainment()) {
        if (auto logicalWidth = explicitIntrinsicInnerLogicalWidth())
            maxLogicalWidth = logicalWidth.value();
    }

    auto& logicalWidth = style().logicalWidth();
    auto minLogicalWidth = LayoutUnit { };
    if (logicalWidth.isCalculated())
        minLogicalWidth = std::max(0_lu, Style::evaluate<LayoutUnit>(logicalWidth, 0_lu, style().usedZoomForLength()));
    else if (!logicalWidth.isPercent())
        minLogicalWidth = maxLogicalWidth;

    return { minLogicalWidth, maxLogicalWidth };
}

void RenderMenuList::computeIntrinsicLogicalWidthContributionsImplementation()
{
    if (style().fieldSizing() == FieldSizing::Content) {
        RenderFlexibleBox::computeIntrinsicLogicalWidthContributions();
        return;
    }

    m_minContentLogicalWidthContribution = 0_lu;
    m_maxContentLogicalWidthContribution = 0_lu;
    
    if (auto fixedLogicalWidth = style().logicalWidth().tryFixed(); fixedLogicalWidth && fixedLogicalWidth->isPositive()) {
        m_maxContentLogicalWidthContribution = adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalWidth);
        m_minContentLogicalWidthContribution = m_maxContentLogicalWidthContribution;
    } else
        std::tie(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution) = computeIntrinsicLogicalWidths();

    constrainIntrinsicLogicalWidthsByMinMax(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution);

    clearContentLogicalWidthsInvalidation();
}

#if PLATFORM(IOS_FAMILY)
void RenderMenuList::layoutImplementation()
{
    RenderFlexibleBox::layout();

    // Ideally, we should not be adjusting styles during layout. However, for a
    // pill-shaped appearance, the horizontal border radius is dependent on the
    // computed height of the box. This means that the appearance cannot be declared
    // prior to layout, since CSS only allows the horizontal border radius to be
    // dependent on the computed width of the box.
    //
    // Ignoring the style's border radius and forcing a pill-shaped appearance at
    // paint time is not an option, since focus rings and tap highlights will not
    // use the correct border radius. Consequently, we need to adjust the border
    // radius here.
    //
    // Note that similar adjustments are made in RenderSliderThumb, RenderButton
    // and RenderTextControlSingleLine.
    RenderThemeIOS::adjustRoundBorderRadius(mutableStyle(), *this);
}
#endif

} // namespace WebCore
