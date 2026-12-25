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

// RenderMultiColumnSet's paint half (G5 M): the rules between columns that stack in the block direction.
// These are RenderMultiColumnSet member definitions moved here unchanged from rendering/RenderMultiColumnSet.cpp. The members it forwards are defined
// here as RenderMultiColumnSet::<name>Implementation and reached through IntegratedRenderFragmentPaint; the ones only paint code calls keep
// their names.
// The integrated paint family of M (IntegratedRenderFragmentPaint) is at the end of this file.

#include "config.h"
#include "RenderMultiColumnSet.h"

#include "paint/g5/b3/GapRulePainter.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "PaintInfo.h"
#include "RenderBlockInlines.h"
#include "RenderBoxFragmentInfo.h"
#include "RenderBoxInlines.h"
#include <WebCore/RenderGapRules.h>
#include "RenderLayer.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/RenderFragmentStageClients.h>

namespace WebCore {

// The rules between columns that stack in the block direction (-webkit-column-axis), as for pages. GapRulePainter paints all
// others for the whole multi-column container.
void RenderMultiColumnSet::paintColumnRulesImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    auto* fragmentedFlow = multiColumnFlow();
    if (paintInfo.context().paintingDisabled() || fragmentedFlow->progressionIsInline())
        return;

    CheckedRef container = *multiColumnBlockFlow();
    auto& rules = container->style().gapRules().column;
    auto colCount = columnCount();
    if (colCount <= 1 || !rules.hasVisibleRules())
        return;

    auto colGap = columnGap();
    size_t gapCount = colCount - 1;
    Style::GapRuleAssignment<Style::LineWidth> widths { rules.width };
    GapRulePainter painter { paintInfo, container, Margen::GapRules::GapAxis::Column };

    bool topToBottom = !writingMode().isBlockFlipped() ^ fragmentedFlow->progressionIsReversed();
    BoxSide boxSide = isHorizontalWritingMode() ? topToBottom ? BoxSide::Top : BoxSide::Bottom : topToBottom ? BoxSide::Left : BoxSide::Right;

    LayoutSize step(0_lu, topToBottom ? computedColumnHeight() + colGap : -(computedColumnHeight() + colGap));
    if (!isHorizontalWritingMode())
        step = step.transposedSize();

    LayoutSize distance;
    for (size_t gap = 0; gap < gapCount; ++gap) {
        distance += step;

        auto ruleThickness = GapRuleStyle::usedWidth(container->style(), widths.valueFor(gap, gapCount));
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
        ruleRect.move(distance);
        painter.paint(ruleRect, { gap, gapCount }, boxSide);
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
