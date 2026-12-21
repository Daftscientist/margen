/*
 * Copyright (C) 2006, 2007, 2012 Apple Inc. All rights reserved.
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

// RenderFileUploadControl's layout half (G5 C1): the intrinsic width of a file upload control (room for
// the default label and the upload button). These are RenderFileUploadControl member definitions moved here
// unchanged from rendering/RenderFileUploadControl.cpp, which forwards to them through
// IntegratedNativeControlLayout (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where each is
// RenderFileUploadControl::<name>Implementation.

#include "config.h"
#include "RenderFileUploadControl.h"

#include "ContainerNodeInlines.h"
#include "ElementRareData.h"
#include "FileList.h"
#include "FontCascadeInlines.h"
#include "GraphicsContext.h"
#include "HTMLInputElement.h"
#include "HTMLNames.h"
#include "Icon.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorTextBox.h"
#include "LocalizedStrings.h"
#include "NodeRendererInlines.h"
#include "PaintInfo.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderButton.h"
#include "RenderElementStyleInlines.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "ShadowRoot.h"
#include "StringTruncator.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "TextRun.h"
#include "VisiblePosition.h"
#include <math.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/NativeControlSharedMetrics.h>

namespace WebCore {

#if !PLATFORM(IOS_FAMILY)
constexpr int defaultWidthNumChars = 34;
#else
constexpr int defaultWidthNumChars = 38;
#endif

std::pair<LayoutUnit, LayoutUnit> RenderFileUploadControl::computeIntrinsicLogicalWidthsImplementation() const
{
    if (shouldApplySizeOrInlineSizeContainment()) {
        if (auto logicalWidth = explicitIntrinsicInnerLogicalWidth())
            return { logicalWidth.value(), logicalWidth.value() };
        return { };
    }

    auto minLogicalWidth = LayoutUnit { };
    auto maxLogicalWidth = LayoutUnit { };
    // Figure out how big the filename space needs to be for a given number of characters
    // (using "0" as the nominal character).
    const char16_t character = '0';
    const String characterAsString = span(character);
    const FontCascade& font = style().fontCascade();
    // FIXME: Remove the need for this const_cast by making constructTextRun take a const RenderObject*.
    float minDefaultLabelWidth = defaultWidthNumChars * font.width(constructTextRun(characterAsString, style(), ExpansionBehavior::allowRightOnly()));

    const String label = theme().fileListDefaultLabel(inputElement().multiple());
    float defaultLabelWidth = font.width(constructTextRun(label, style(), ExpansionBehavior::allowRightOnly()));
    if (RefPtr button = uploadButton()) {
        if (CheckedPtr buttonRenderer = dynamicDowncast<RenderBox>(button->renderer()))
            defaultLabelWidth += buttonRenderer->maxContentLogicalWidthContribution() + afterButtonSpacing;
    }
    maxLogicalWidth = static_cast<int>(ceilf(std::max(minDefaultLabelWidth, defaultLabelWidth)));

    auto& logicalWidth = style().logicalWidth();
    if (logicalWidth.isCalculated())
        minLogicalWidth = std::max(0_lu, Style::evaluate<LayoutUnit>(logicalWidth, 0_lu, style().usedZoomForLength()));
    else if (!logicalWidth.isPercent())
        minLogicalWidth = maxLogicalWidth;

    return { minLogicalWidth, maxLogicalWidth };
}

void RenderFileUploadControl::computeIntrinsicLogicalWidthContributionsImplementation()
{
    ASSERT(hasInvalidContentLogicalWidths());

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

} // namespace WebCore
