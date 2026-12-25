// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleGapRuleData.h"

#include "StyleComputedStyle+DifferenceLogging.h"
#include "StyleKeyword+Logging.h"
#include "StylePrimitiveNumericTypes+Logging.h"

namespace WebCore {
namespace Style {

DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(GapRuleData);

GapRuleData::GapRuleData() = default;

inline GapRuleData::GapRuleData(const GapRuleData& other)
    : RefCounted<GapRuleData>()
    , column(other.column)
    , row(other.row)
    , overlap(other.overlap)
{
}

Ref<GapRuleData> GapRuleData::copy() const
{
    return adoptRef(*new GapRuleData(*this));
}

bool GapRuleData::operator==(const GapRuleData& other) const
{
    return column == other.column
        && row == other.row
        && overlap == other.overlap;
}

#if !LOG_DISABLED
void GapRuleData::dumpDifferences(TextStream& ts, const GapRuleData& other) const
{
    LOG_IF_DIFFERENT(column.width);
    LOG_IF_DIFFERENT(column.style);
    LOG_IF_DIFFERENT(column.color);
    LOG_IF_DIFFERENT(column.visitedLinkColor);
    LOG_IF_DIFFERENT(column.insetCapStart);
    LOG_IF_DIFFERENT(column.insetCapEnd);
    LOG_IF_DIFFERENT(column.insetJunctionStart);
    LOG_IF_DIFFERENT(column.insetJunctionEnd);
    LOG_IF_DIFFERENT_WITH_CAST(RuleBreak, column.breakBehavior);
    LOG_IF_DIFFERENT_WITH_CAST(RuleVisibilityItems, column.visibilityItems);

    LOG_IF_DIFFERENT(row.width);
    LOG_IF_DIFFERENT(row.style);
    LOG_IF_DIFFERENT(row.color);
    LOG_IF_DIFFERENT(row.visitedLinkColor);
    LOG_IF_DIFFERENT(row.insetCapStart);
    LOG_IF_DIFFERENT(row.insetCapEnd);
    LOG_IF_DIFFERENT(row.insetJunctionStart);
    LOG_IF_DIFFERENT(row.insetJunctionEnd);
    LOG_IF_DIFFERENT_WITH_CAST(RuleBreak, row.breakBehavior);
    LOG_IF_DIFFERENT_WITH_CAST(RuleVisibilityItems, row.visibilityItems);

    LOG_IF_DIFFERENT_WITH_CAST(RuleOverlap, overlap);
}
#endif // !LOG_DISABLED

} // namespace Style
} // namespace WebCore
