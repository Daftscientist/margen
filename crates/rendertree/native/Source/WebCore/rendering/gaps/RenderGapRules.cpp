// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderGapRules.h"

#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/WeakHashMap.h>

namespace WebCore {

using Margen::GapRules::GapAxis;
using Margen::GapRules::GapNumber;
using Margen::GapRules::PieceEnd;
using Margen::GapRules::RulePiece;

// MARK: - EnclosingBreaks

EnclosingBreaks::EnclosingBreaks(const RenderBlock& container)
    : m_container(container)
{
    CheckedPtr flow = container.enclosingFragmentedFlow();
    if (!flow || flow.get() == &container || flow->isHorizontalWritingMode() != container.isHorizontalWritingMode())
        return;
    m_flow = WTF::move(flow);
    m_logicalTopInFlow = container.offsetFromLogicalTopOfFirstPage();
}

EnclosingBreaks::~EnclosingBreaks() = default;

std::optional<LayoutUnit> EnclosingBreaks::nextBreak(LayoutUnit offset) const
{
    auto offsetInFlow = m_logicalTopInFlow + offset;
    if (!m_flow || m_flow->pageLogicalHeightForOffset(offsetInFlow) <= 0)
        return { };
    // The first column starts there, but nothing is broken.
    auto rule = offsetInFlow > 0 ? RenderBlockFlow::IncludePageBoundary : RenderBlockFlow::ExcludePageBoundary;
    return offset + m_flow->pageRemainingLogicalHeightForOffset(offsetInFlow, rule);
}

LayoutUnit EnclosingBreaks::startAfterGap(LayoutUnit end, LayoutUnit start, LayoutUnit gap) const
{
    if (gap <= 0 || start <= end)
        return start;
    auto position = nextBreak(end);
    if (!position || *position > start)
        return start;
    return std::max(*position, start - gap);
}

bool EnclosingBreaks::isForcedBefore(const RenderBox& item) const
{
    return m_flow && m_flow->shouldCheckColumnBreaks() && !m_container.shouldApplyLayoutContainment() && item.style().breakBefore() == BreakBetween::Column;
}

bool EnclosingBreaks::isForcedAfter(const RenderBox& item) const
{
    return m_flow && m_flow->shouldCheckColumnBreaks() && !m_container.shouldApplyLayoutContainment() && item.style().breakAfter() == BreakBetween::Column;
}

LayoutUnit EnclosingBreaks::forceBreakBefore(RenderBox& item, LayoutUnit offset) const
{
    LayoutUnit distanceToBreak;
    if (m_flow->addForcedFragmentBreak(&m_container, m_logicalTopInFlow + offset, &item, true, &distanceToBreak))
        return offset + distanceToBreak;
    return nextBreak(offset).value_or(offset);
}

std::vector<double> EnclosingBreaks::all() const
{
    // Very many breaks take very small columns, in which there is nothing to see.
    constexpr size_t maximumBreakCount = 1 << 16;

    std::vector<double> breaks;
    auto logicalHeight = m_container.logicalHeight();
    auto position = nextBreak(0_lu);
    while (position && *position < logicalHeight && breaks.size() < maximumBreakCount) {
        if (*position > 0)
            breaks.push_back(position->toDouble());
        position = nextBreak(*position + LayoutUnit::fromRawValue(1));
    }
    return breaks;
}

// MARK: - GapRuleStyle

GapRuleStyle::GapRuleStyle(const Style::ComputedStyle& style, Container container)
    : m_style(style)
    , m_container(container)
    , m_columnWidths(style.gapRules().column.width)
    , m_rowWidths(style.gapRules().row.width)
{
}

const Style::GapRuleAxisData& GapRuleStyle::data(GapAxis axis) const
{
    return axis == GapAxis::Column ? m_style.gapRules().column : m_style.gapRules().row;
}

Margen::GapRules::Break GapRuleStyle::breakBehavior(GapAxis axis) const
{
    switch (static_cast<RuleBreak>(data(axis).breakBehavior)) {
    case RuleBreak::None:
        return Margen::GapRules::Break::None;
    case RuleBreak::Normal:
        // The rules between the columns of a multi-column container only run through gaps if they are asked to.
        if (m_container == Container::MultiColumn && axis == GapAxis::Column)
            return Margen::GapRules::Break::Intersection;
        return Margen::GapRules::Break::Normal;
    case RuleBreak::Intersection:
        return Margen::GapRules::Break::Intersection;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// https://drafts.csswg.org/css-gaps-1/#visibility
Margen::GapRules::VisibleItems GapRuleStyle::visibleItems(GapAxis axis) const
{
    switch (static_cast<RuleVisibilityItems>(data(axis).visibilityItems)) {
    case RuleVisibilityItems::All:
        return Margen::GapRules::VisibleItems::All;
    case RuleVisibilityItems::Around:
        return Margen::GapRules::VisibleItems::Around;
    case RuleVisibilityItems::Between:
        return Margen::GapRules::VisibleItems::Between;
    case RuleVisibilityItems::Normal:
        if (m_container == Container::MultiColumn && axis == GapAxis::Column)
            return Margen::GapRules::VisibleItems::Between;
        return Margen::GapRules::VisibleItems::All;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

LayoutUnit GapRuleStyle::usedWidth(const Style::ComputedStyle& style, const Style::LineWidth& width)
{
    return Style::evaluate<LayoutUnit>(width, style.usedZoomForLength(), style.deviceScaleFactor());
}

double GapRuleStyle::width(GapAxis axis, GapNumber gap) const
{
    auto& widths = axis == GapAxis::Column ? m_columnWidths : m_rowWidths;
    return usedWidth(m_style, widths.valueFor(gap.index, gap.count));
}

std::optional<double> GapRuleStyle::inset(GapAxis axis, PieceEnd end, bool isJunction, double crossingGapWidth) const
{
    auto& rules = data(axis);
    auto& value = end == PieceEnd::Start
        ? (isJunction ? rules.insetJunctionStart : rules.insetCapStart)
        : (isJunction ? rules.insetJunctionEnd : rules.insetCapEnd);
    if (value.isOverlapJoin())
        return { };
    return Style::evaluate<LayoutUnit>(value, LayoutUnit { crossingGapWidth }, m_style.usedZoomForLength()).toDouble();
}

// MARK: - GapRules

WTF_MAKE_TZONE_ALLOCATED_IMPL(GapRules);

static SingleThreadWeakHashMap<const RenderBlock, std::unique_ptr<GapRules>>& gapRulesMap()
{
    static MainThreadNeverDestroyed<SingleThreadWeakHashMap<const RenderBlock, std::unique_ptr<GapRules>>> map;
    return map;
}

bool GapRules::areNeeded(const RenderBlock& container)
{
    auto& rules = container.style().gapRules();
    return rules.column.hasVisibleRules() || rules.row.hasVisibleRules();
}

const GapRules* GapRules::of(const RenderBlock& container)
{
    return areNeeded(container) ? gapRulesMap().get(container) : nullptr;
}

// The rules can change although neither the container nor its size does, for example when content fills another column.
static void repaintRules(const RenderBlock& container, LayoutRect rect)
{
    if (!container.checkForRepaintDuringLayout() || container.hasNonVisibleOverflow())
        return;
    container.flipForWritingMode(rect);
    container.repaintRectangle(rect);
}

void GapRules::set(RenderBlock& container, std::vector<RulePiece>&& pieces)
{
    auto rules = std::unique_ptr<GapRules>(new GapRules(container, pieces));
    if (rules->m_columnRules.isEmpty() && rules->m_rowRules.isEmpty())
        return clear(container);

    auto* oldRules = gapRulesMap().get(container);
    if (oldRules && oldRules->m_columnRules == rules->m_columnRules && oldRules->m_rowRules == rules->m_rowRules)
        return;

    auto changedRect = rules->m_boundingBox;
    if (oldRules)
        changedRect.unite(oldRules->m_boundingBox);
    gapRulesMap().set(container, WTF::move(rules));
    repaintRules(container, changedRect);
}

void GapRules::clear(RenderBlock& container)
{
    if (auto oldRules = gapRulesMap().take(container))
        repaintRules(container, oldRules->m_boundingBox);
}

// A vertical scrollbar can be at the left edge, and that is not part of the content.
static LayoutUnit widthOfLeftScrollbar(const RenderBlock& container)
{
    if (!container.writingMode().isHorizontal() || !container.shouldPlaceVerticalScrollbarOnLeft())
        return 0_lu;
    return LayoutUnit { container.verticalScrollbarWidth() };
}

// The sum of the distances of a point from the start and the end edge, both without a scrollbar at the left edge.
static LayoutUnit sizeToMirrorIn(const RenderBlock& container)
{
    return container.borderLogicalLeft() + container.paddingBoxLogicalWidth() + container.borderLogicalRight() + widthOfLeftScrollbar(container);
}

LayoutRect GapRules::flowRelativeRect(const RenderBlock& container, const LayoutRect& rect)
{
    auto result = container.writingMode().isHorizontal() ? rect : rect.transposedRect();
    result.setX(container.writingMode().isInlineFlipped() ? sizeToMirrorIn(container) - result.maxX() : result.x() - widthOfLeftScrollbar(container));
    return result;
}

GapRules::GapRules(const RenderBlock& container, const std::vector<RulePiece>& pieces)
{
    auto& style = container.style();
    auto& gapRules = style.gapRules();
    bool hasColumnRules = gapRules.column.hasVisibleRules();
    bool hasRowRules = gapRules.row.hasVisibleRules();

    auto writingMode = container.writingMode();
    auto leftScrollbarWidth = widthOfLeftScrollbar(container);
    auto mirrorSize = sizeToMirrorIn(container);

    // The values of the gap that was looked at last, since a gap can have many pieces.
    struct {
        std::optional<std::pair<GapAxis, GapNumber>> gap;
        LayoutUnit width;
    } current;
    GapRuleStyle ruleStyle { style, GapRuleStyle::Container::Other };
    const Margen::GapRules::RuleStyle& widths = ruleStyle;
    Style::GapRuleAssignment<BorderStyle> columnStyles { gapRules.column.style };
    Style::GapRuleAssignment<BorderStyle> rowStyles { gapRules.row.style };

    for (auto& piece : pieces) {
        bool isColumnRule = piece.axis == GapAxis::Column;
        if (!(isColumnRule ? hasColumnRules : hasRowRules))
            continue;
        std::pair gap { piece.axis, piece.gap };
        if (current.gap != gap) {
            auto borderStyle = (isColumnRule ? columnStyles : rowStyles).valueFor(piece.gap.index, piece.gap.count);
            current = { gap, isVisibleBorderStyle(borderStyle) ? LayoutUnit { widths.width(piece.axis, piece.gap) } : 0_lu };
        }
        auto width = current.width;
        if (!width)
            continue;

        LayoutUnit along { piece.along.start };
        LayoutUnit length = LayoutUnit { piece.along.end } - along;
        LayoutUnit across = LayoutUnit { piece.across.center() } - width / 2;

        LayoutRect rect = isColumnRule ? LayoutRect { across, along, width, length } : LayoutRect { along, across, length, width };
        rect.setX(writingMode.isInlineFlipped() ? mirrorSize - rect.maxX() : rect.x() + leftScrollbarWidth);
        if (!writingMode.isHorizontal())
            rect = rect.transposedRect();

        (isColumnRule ? m_columnRules : m_rowRules).append({ rect, piece.gap });
        m_boundingBox.unite(rect);
    }
    m_columnRules.shrinkToFit();
    m_rowRules.shrinkToFit();
}

} // namespace WebCore
