// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleGapRuleColorResolver.h"

#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {
namespace Style {

GapRuleColorResolver::GapRuleColorResolver(const ComputedStyle& style, const GapRuleAxisData& rules)
    : ColorResolver(style)
    , m_rules(rules)
{
}

static bool haveSameForm(const GapRuleColors& a, const GapRuleColors& b)
{
    return std::ranges::equal(a.parts(), b.parts(), [](auto& aPart, auto& bPart) {
        return aPart.repetitions == bPart.repetitions && aPart.values.size() == bPart.values.size();
    });
}

GapRuleColors GapRuleColorResolver::visitedDependentColors(OptionSet<PaintBehavior> paintBehavior) const
{
    bool useVisitedColors = !visitedDependentShouldReturnUnvisitedLinkColor(paintBehavior);
    // Every visited color takes the alpha of an unvisited one. Lists that do not match have no such pairs, and then the rules
    // of a visited link have the initial color.
    bool hasPairs = haveSameForm(m_rules.color, m_rules.visitedLinkColor);

    Vector<GapRuleColors::Part, 1> parts;
    for (size_t i = 0; i < m_rules.color.parts().size(); ++i) {
        auto& unvisitedPart = m_rules.color.parts()[i];
        GapRuleColors::Part part { .repetitions = unvisitedPart.repetitions, .isRepeat = unvisitedPart.isRepeat, .values = { } };
        part.values.reserveInitialCapacity(unvisitedPart.values.size());
        for (size_t j = 0; j < unvisitedPart.values.size(); ++j) {
            auto color = colorResolvingCurrentColor(unvisitedPart.values[j]);
            if (useVisitedColors) {
                // The alpha comes from the unvisited color, so that scripts cannot tell the two apart by it.
                auto visitedColor = visitedLinkColorResolvingCurrentColor(hasPairs ? m_rules.visitedLinkColor.parts()[i].values[j] : Color::currentColor());
                color = visitedColor.colorWithAlpha(color.alphaAsFloat());
            }
            part.values.append(Color { WTF::move(color) });
        }
        parts.append(WTF::move(part));
    }
    return GapRuleColors { WTF::move(parts) };
}

GapRuleColors GapRuleColorResolver::visitedDependentColorsApplyingColorFilter(OptionSet<PaintBehavior> paintBehavior) const
{
    auto colors = visitedDependentColors(paintBehavior);
    if (m_style->appleColorFilter().isNone())
        return colors;

    Vector<GapRuleColors::Part, 1> parts;
    for (auto& part : colors.parts()) {
        auto values = part.values.map<Vector<Color, 1>>([&](auto& color) {
            return Color { colorApplyingColorFilter(colorResolvingCurrentColor(color)) };
        });
        parts.append({ .repetitions = part.repetitions, .isRepeat = part.isRepeat, .values = WTF::move(values) });
    }
    return GapRuleColors { WTF::move(parts) };
}

} // namespace Style
} // namespace WebCore
