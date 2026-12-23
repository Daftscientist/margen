/*
 * Copyright (C) 2012-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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

// RenderMultiColumnSet's paint half (G5 M): the column rules.
// These are RenderMultiColumnSet member definitions moved here unchanged from rendering/RenderMultiColumnSet.cpp. The members it forwards are defined
// here as RenderMultiColumnSet::<name>Implementation and reached through IntegratedRenderFragmentPaint; the ones only paint code calls keep
// their names.
// The integrated paint family of M (IntegratedRenderFragmentPaint) is at the end of this file.

#include "config.h"
#include "RenderMultiColumnSet.h"

#include "BorderPainter.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "PaintInfo.h"
#include "RenderBlockInlines.h"
#include "RenderBoxFragmentInfo.h"
#include "RenderBoxInlines.h"
#include "RenderLayer.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/RenderFragmentStageClients.h>

namespace WebCore {

void RenderMultiColumnSet::paintColumnRulesImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (paintInfo.context().paintingDisabled())
        return;

    auto* fragmentedFlow = multiColumnFlow();
    auto& blockStyle = parent()->style();

    auto ruleStyle = collapsedBorderStyle(blockStyle.columnRuleStyle());
    if (!isVisibleBorderStyle(ruleStyle) || blockStyle.columnRuleColor().isKnownTransparent())
        return;

    auto colCount = columnCount();
    if (colCount <= 1)
        return;

    auto ruleColor = blockStyle.visitedDependentColumnRuleColorApplyingColorFilter();
    auto ruleThickness = Style::evaluate<LayoutUnit>(blockStyle.usedColumnRuleWidth(), blockStyle.usedZoomForLength(), blockStyle.deviceScaleFactor());
    auto colGap = columnGap();

    bool antialias = BorderPainter::shouldAntialiasLines(paintInfo.context());

    if (fragmentedFlow->progressionIsInline()) {
        bool isLogicalLeftInlineStart = writingMode().isLogicalLeftInlineStart() ^ fragmentedFlow->progressionIsReversed();
        LayoutUnit ruleAdd = logicalLeftOffsetForContent();
        LayoutUnit inlineDirectionSize = computedColumnWidth();
        BoxSide boxSide = isHorizontalWritingMode()
            ? isLogicalLeftInlineStart ? BoxSide::Left : BoxSide::Right
            : isLogicalLeftInlineStart ? BoxSide::Top : BoxSide::Bottom;

        for (auto rowRange : columnRangesOfRows()) {
            LayoutUnit currLogicalLeftOffset = isLogicalLeftInlineStart ? 0_lu : contentBoxLogicalWidth();
            LayoutUnit ruleLogicalLeft = isLogicalLeftInlineStart ? 0_lu : contentBoxLogicalWidth();
            auto row = columnGeometry(rowRange.first);
            auto rowLogicalHeight = rowRange.second < colCount ? row.logicalHeight : logicalHeightOfLastColumnRules();
            auto rowLogicalTop = writingMode().isBlockFlipped() ? contentBoxLogicalHeight() - row.rowLogicalTop - rowLogicalHeight : row.rowLogicalTop;
            for (unsigned i = rowRange.first; i < rowRange.second; i++) {
                // Move to the next position.
                if (isLogicalLeftInlineStart) {
                    ruleLogicalLeft += inlineDirectionSize + colGap / 2;
                    currLogicalLeftOffset += inlineDirectionSize + colGap;
                } else {
                    ruleLogicalLeft -= (inlineDirectionSize + colGap / 2);
                    currLogicalLeftOffset -= (inlineDirectionSize + colGap);
                }

                // Now paint the column rule.
                if (i < rowRange.second - 1) {
                    LayoutUnit ruleLeft = isHorizontalWritingMode() ? paintOffset.x() + ruleLogicalLeft - ruleThickness / 2 + ruleAdd : paintOffset.x() + borderLeft() + paddingLeft() + rowLogicalTop;
                    LayoutUnit ruleRight = isHorizontalWritingMode() ? ruleLeft + ruleThickness : ruleLeft + rowLogicalHeight;
                    LayoutUnit ruleTop = isHorizontalWritingMode() ? paintOffset.y() + borderTop() + paddingTop() + rowLogicalTop : paintOffset.y() + ruleLogicalLeft - ruleThickness / 2 + ruleAdd;
                    LayoutUnit ruleBottom = isHorizontalWritingMode() ? ruleTop + rowLogicalHeight : ruleTop + ruleThickness;
                    IntRect pixelSnappedRuleRect = snappedIntRect(ruleLeft, ruleTop, ruleRight - ruleLeft, ruleBottom - ruleTop);
                    BorderPainter::drawLineForBoxSide(paintInfo.context(), protect(document()), pixelSnappedRuleRect, boxSide, ruleColor, ruleStyle, 0, 0, antialias);
                }
            
                ruleLogicalLeft = currLogicalLeftOffset;
            }
        }
    } else {
        bool topToBottom = !writingMode().isBlockFlipped() ^ fragmentedFlow->progressionIsReversed();
        LayoutUnit ruleLeft = isHorizontalWritingMode() ? 0_lu : colGap / 2 - colGap - ruleThickness / 2;
        LayoutUnit ruleWidth = isHorizontalWritingMode() ? contentBoxWidth() : ruleThickness;
        LayoutUnit ruleTop = isHorizontalWritingMode() ? colGap / 2 - colGap - ruleThickness / 2 : 0_lu;
        LayoutUnit ruleHeight = isHorizontalWritingMode() ? ruleThickness : contentBoxHeight();
        LayoutRect ruleRect(ruleLeft, ruleTop, ruleWidth, ruleHeight);

        if (!topToBottom) {
            if (isHorizontalWritingMode())
                ruleRect.setY(borderBoxHeight() - ruleRect.maxY());
            else
                ruleRect.setX(borderBoxWidth() - ruleRect.maxX());
        }

        ruleRect.moveBy(paintOffset);

        BoxSide boxSide = isHorizontalWritingMode() ? topToBottom ? BoxSide::Top : BoxSide::Bottom : topToBottom ? BoxSide::Left : BoxSide::Right;

        LayoutSize step(0_lu, topToBottom ? computedColumnHeight() + colGap : -(computedColumnHeight() + colGap));
        if (!isHorizontalWritingMode())
            step = step.transposedSize();

        for (unsigned i = 1; i < colCount; i++) {
            ruleRect.move(step);
            IntRect pixelSnappedRuleRect = snappedIntRect(ruleRect);
            BorderPainter::drawLineForBoxSide(paintInfo.context(), protect(document()), pixelSnappedRuleRect, boxSide, ruleColor, ruleStyle, 0, 0, antialias);
        }
    }
}

// The integrated paint family of M: each operation runs the original body.
class IntegratedRenderFragmentPaint final : public RenderFragmentPaintClient, public RefCounted<IntegratedRenderFragmentPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paintColumnRules(RenderMultiColumnSet& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintColumnRulesImplementation(paintInfo, paintOffset); }
};

void installRenderFragmentPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderFragmentPaintClient>(adoptRef(*new IntegratedRenderFragmentPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
