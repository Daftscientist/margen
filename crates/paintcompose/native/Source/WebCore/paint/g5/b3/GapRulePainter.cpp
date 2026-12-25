// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "GapRulePainter.h"

#include "BorderPainter.h"
#include "BorderShape.h"
#include "GraphicsContext.h"
#include "GraphicsContextStateSaver.h"
#include "PaintInfo.h"
#include "RenderBlockFlow.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include <WebCore/RenderGapRules.h>
#include "RenderLayer.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleGapRuleColorResolver.h"

namespace WebCore {

using Margen::GapRules::GapAxis;
using Margen::GapRules::GapNumber;

static const Style::GapRuleAxisData& rulesOfAxis(const RenderBlock& container, GapAxis axis)
{
    auto& rules = container.style().gapRules();
    return axis == GapAxis::Column ? rules.column : rules.row;
}

GapRulePainter::GapRulePainter(const PaintInfo& paintInfo, const RenderBlock& container, GapAxis axis)
    : m_paintInfo(paintInfo)
    , m_container(container)
    , m_styles(rulesOfAxis(container, axis).style)
    , m_resolvedColors(Style::GapRuleColorResolver { container.style(), rulesOfAxis(container, axis) }.visitedDependentColorsApplyingColorFilter())
    , m_colors(m_resolvedColors)
    , m_antialias(BorderPainter::shouldAntialiasLines(paintInfo.context()))
{
}

void GapRulePainter::paint(const LayoutRect& rect, GapNumber gap, BoxSide side)
{
    auto snappedRect = snappedIntRect(rect);
    if (snappedRect.isEmpty() || !m_paintInfo.rect.intersects(LayoutRect { snappedRect }))
        return;

    auto style = collapsedBorderStyle(m_styles.valueFor(gap.index, gap.count));
    auto color = m_colors.valueFor(gap.index, gap.count).resolvedColor();
    if (!isVisibleBorderStyle(style) || !color.isVisible())
        return;
    BorderPainter::drawLineForBoxSide(m_paintInfo.context(), protect(m_container->document()), snappedRect, side, color, style, 0, 0, m_antialias);
}

void GapRulePainter::paintRules(const PaintInfo& paintInfo, const RenderBlock& container, const LayoutPoint& paintOffset, const LayoutPoint& scrolledPaintOffset)
{
    auto* rules = GapRules::of(container);
    if (!rules || paintInfo.context().paintingDisabled())
        return;

    auto writingMode = container.writingMode();
    auto* blockFlow = dynamicDowncast<RenderBlockFlow>(container);
    CheckedPtr columnFlow = blockFlow ? blockFlow->multiColumnFlow() : nullptr;
    bool isInlineFlipped = writingMode.isInlineFlipped() ^ (columnFlow && columnFlow->progressionIsReversed());
    BoxSide sideOfColumnRules = writingMode.isHorizontal()
        ? isInlineFlipped ? BoxSide::Right : BoxSide::Left
        : isInlineFlipped ? BoxSide::Bottom : BoxSide::Top;
    BoxSide sideOfRowRules = writingMode.isHorizontal()
        ? writingMode.isBlockFlipped() ? BoxSide::Bottom : BoxSide::Top
        : writingMode.isBlockFlipped() ? BoxSide::Right : BoxSide::Left;

    // The rules are painted with the background, before the clip for the contents is there, but they are contents.
    GraphicsContextStateSaver stateSaver(paintInfo.context(), false);
    if (container.hasNonVisibleOverflow() && !container.usesCompositedScrolling()) {
        stateSaver.save();
        float deviceScaleFactor = container.document().deviceScaleFactor();
        if (auto clipShape = container.overflowClipShape({ paintOffset, container.borderBoxSize() }))
            clipShape->clipToInnerShape(paintInfo.context(), deviceScaleFactor);
        paintInfo.context().clip(snapRectToDevicePixels(container.overflowClipRect(paintOffset), deviceScaleFactor));
    }

    auto paintAxis = [&](GapAxis axis) {
        auto& rulesOfAxis = axis == GapAxis::Column ? rules->columnRules() : rules->rowRules();
        if (rulesOfAxis.isEmpty())
            return;
        GapRulePainter painter { paintInfo, container, axis };
        for (auto& rule : rulesOfAxis) {
            auto rect = rule.rect;
            container.flipForWritingMode(rect);
            rect.moveBy(scrolledPaintOffset);
            painter.paint(rect, rule.gap, axis == GapAxis::Column ? sideOfColumnRules : sideOfRowRules);
        }
    };

    bool rowsAreOnTop = static_cast<RuleOverlap>(container.style().gapRules().overlap) == RuleOverlap::RowOverColumn;
    paintAxis(rowsAreOnTop ? GapAxis::Column : GapAxis::Row);
    paintAxis(rowsAreOnTop ? GapAxis::Row : GapAxis::Column);
}

} // namespace WebCore
