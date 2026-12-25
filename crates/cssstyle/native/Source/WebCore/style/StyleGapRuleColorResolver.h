// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StyleColorResolver.h>
#include <WebCore/StyleGapRuleData.h>

namespace WebCore {
namespace Style {

// Turns the colors of the rules in the gaps between columns or between rows into the ones to paint with. What
// ColorPropertyResolver does for a property that has one color, this does for the whole list.
class GapRuleColorResolver : public ColorResolver {
public:
    GapRuleColorResolver(const ComputedStyle&, const GapRuleAxisData& rules LIFETIME_BOUND);

    // Lists of the same form, in which every color is a resolved one.
    GapRuleColors visitedDependentColors(OptionSet<PaintBehavior> = { }) const;
    GapRuleColors visitedDependentColorsApplyingColorFilter(OptionSet<PaintBehavior> = { }) const;

private:
    const GapRuleAxisData& m_rules;
};

} // namespace Style
} // namespace WebCore
