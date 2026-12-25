// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StyleGapRules.h>
#include <wtf/Ref.h>
#include <wtf/RefCounted.h>

namespace WebCore {
namespace Style {

// The rules in the gaps between columns, or the ones in the gaps between rows.
struct GapRuleAxisData {
    GapRuleWidths width { LineWidth { 3.0f } };
    GapRuleStyles style { CSS::Keyword::None { } };
    GapRuleColors color { CSS::Keyword::Currentcolor { } };
    GapRuleColors visitedLinkColor { CSS::Keyword::Currentcolor { } };

    GapRuleInset insetCapStart { CSS::ValueLiteral<CSS::LengthUnit::Px> { 0 } };
    GapRuleInset insetCapEnd { CSS::ValueLiteral<CSS::LengthUnit::Px> { 0 } };
    GapRuleInset insetJunctionStart { CSS::ValueLiteral<CSS::LengthUnit::Px> { 0 } };
    GapRuleInset insetJunctionEnd { CSS::ValueLiteral<CSS::LengthUnit::Px> { 0 } };

    PREFERRED_TYPE(RuleBreak) unsigned breakBehavior : 2 { static_cast<unsigned>(RuleBreak::Normal) };
    PREFERRED_TYPE(RuleVisibilityItems) unsigned visibilityItems : 2 { static_cast<unsigned>(RuleVisibilityItems::Normal) };

    // Whether any gap can get a rule that is painted. Looks at the lists only, not at the gaps there are.
    bool hasVisibleRules() const
    {
        return style.containsIf([](auto value) { return isVisibleBorderStyle(value); })
            && width.containsIf([](auto& value) { return !value.isZero(); });
    }

    bool operator==(const GapRuleAxisData&) const = default;
};

// The properties of CSS Gap Decorations (https://drafts.csswg.org/css-gaps-1/). Styles without rules share one object of
// this class, and the rest of the style holds nothing but the reference to it.
DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(GapRuleData);
class GapRuleData : public RefCounted<GapRuleData> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED_WITH_HEAP_IDENTIFIER(GapRuleData, GapRuleData);
public:
    static Ref<GapRuleData> create() { return adoptRef(*new GapRuleData); }
    Ref<GapRuleData> copy() const;

    bool operator==(const GapRuleData&) const;

#if !LOG_DISABLED
    void dumpDifferences(TextStream&, const GapRuleData&) const;
#endif

    GapRuleAxisData column;
    GapRuleAxisData row;
    PREFERRED_TYPE(RuleOverlap) unsigned overlap : 1 { static_cast<unsigned>(RuleOverlap::RowOverColumn) };

private:
    GapRuleData();
    GapRuleData(const GapRuleData&);
};

} // namespace Style
} // namespace WebCore
