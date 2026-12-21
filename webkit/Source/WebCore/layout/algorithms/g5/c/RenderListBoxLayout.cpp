/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 *               2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer. 
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution. 
 * 3.  Neither the name of Apple Inc. ("Apple") nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission. 
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// RenderListBox's layout half (G5 C1): the height of a list box (its rows), its intrinsic width (the widest
// option and the scrollbar), and layout itself, after which the scrollbar is set up for the number of visible
// rows and a selection that was waiting for layout is scrolled into view. These are RenderListBox member
// definitions moved here unchanged from rendering/RenderListBox.cpp, which forwards to them through
// IntegratedNativeControlLayout (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where each is
// RenderListBox::<name>Implementation.

#include "config.h"
#include "RenderListBox.h"

#include "AXNotificationSink.h"
#include <wtf/Borrow.h>
#include "CSSFontSelector.h"
#include "DocumentInlines.h"
#include "DocumentInteraction.h"
#include "FontCascadeInlines.h"
#include "GraphicsContext.h"
#include "HTMLNames.h"
#include "HTMLOptionElement.h"
#include "HTMLOptGroupElement.h"
#include "HTMLSelectElement.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "NodeRenderStyle.h"
#include "PaintInfo.h"
#include "PostResolutionCallbackScope.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderScrollbar.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "ScrollAnimator.h"
#include "Scrollbar.h"
#include "ScrollbarTheme.h"
#include "Settings.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleResolver.h"
#include "UnicodeBidi.h"
#include <math.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/NativeControlSharedMetrics.h>

namespace WebCore {

using namespace HTMLNames;

void RenderListBox::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    RenderBlockFlow::layout();

    if (m_scrollbar) {
        bool enabled = numVisibleItems() < numItems();
        protect(m_scrollbar)->setEnabled(enabled);
        m_scrollbar->setSteps(1, std::max(1, numVisibleItems() - 1), itemLogicalHeight());
        protect(m_scrollbar)->setProportion(numVisibleItems(), numItems());
        if (!enabled) {
            scrollToOffsetWithoutAnimation(m_scrollbar->orientation(), 0);
            m_scrollPosition = { };
        }

        if (writingMode().isBlockFlipped()) {
            auto scrollOrigin = IntPoint(0, numItems() - numVisibleItems());
            if (m_scrollbar->orientation() == ScrollbarOrientation::Horizontal)
                scrollOrigin = scrollOrigin.transposedPoint();
            setScrollOrigin(scrollOrigin);
            protect(m_scrollbar)->offsetDidChange();
        } else
            setScrollOrigin(IntPoint());
    }

    if (m_scrollToRevealSelectionAfterLayout) {
        LayoutStateDisabler layoutStateDisabler(view().frameView().layoutContext());
        scrollToRevealSelection();
    }
}

std::pair<LayoutUnit, LayoutUnit> RenderListBox::computeIntrinsicLogicalWidthsImplementation() const
{
    auto minLogicalWidth = LayoutUnit { };
    auto maxLogicalWidth = LayoutUnit { };

    if (shouldApplySizeOrInlineSizeContainment()) {
        if (auto logicalWidth = explicitIntrinsicInnerLogicalWidth())
            maxLogicalWidth = logicalWidth.value();
        else
            maxLogicalWidth = 2 * optionsSpacingInlineStart;
    } else
        maxLogicalWidth = 2 * optionsSpacingInlineStart + m_optionsLogicalWidth;

    if (m_scrollbar)
        maxLogicalWidth += m_scrollbar->orientation() == ScrollbarOrientation::Vertical ? protect(m_scrollbar)->width() : protect(m_scrollbar)->height();

    auto& logicalWidth = style().logicalWidth();
    if (logicalWidth.isCalculated())
        minLogicalWidth = std::max(0_lu, Style::evaluate<LayoutUnit>(logicalWidth, 0_lu, style().usedZoomForLength()));
    else if (!logicalWidth.isPercent())
        minLogicalWidth = maxLogicalWidth;

    return { minLogicalWidth, maxLogicalWidth };
}

void RenderListBox::computeIntrinsicLogicalWidthContributionsImplementation()
{
    // Nested style recal do not fire post recal callbacks. see webkit.org/b/153767
    ASSERT(!m_optionsChanged || postResolutionCallbacksAreSuspended(document()));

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

RenderBox::LogicalExtentComputedValues RenderListBox::computeLogicalHeightImplementation(LayoutUnit, LayoutUnit logicalTop) const
{
    LayoutUnit logicalHeight = itemLogicalHeight() * size() - itemBlockSpacing;

    if (shouldApplySizeContainment()) {
        if (auto explicitIntrinsicHeight = explicitIntrinsicInnerLogicalHeight())
            logicalHeight = explicitIntrinsicHeight.value();
    }

    if (CheckedPtr flexContainer = dynamicDowncast<RenderFlexibleBox>(parent()))
        flexContainer->setFlexItemContentLogicalHeightIfNeeded(*this, logicalHeight);
    logicalHeight += writingMode().isHorizontal() ? verticalBorderAndPaddingExtent() : horizontalBorderAndPaddingExtent();
    return RenderBox::computeLogicalHeight(logicalHeight, logicalTop);
}

} // namespace WebCore
