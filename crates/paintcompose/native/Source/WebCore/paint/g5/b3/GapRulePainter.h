// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "BoxSides.h"
#include <WebCore/GapRuleGeometry.h>
#include <WebCore/StyleGapRuleData.h>
#include <wtf/CheckedRef.h>
#include <wtf/Noncopyable.h>

namespace WebCore {

class LayoutPoint;
class LayoutRect;
class RenderBlock;
struct PaintInfo;

// Paints the rules in the gaps of one axis of a container.
// https://drafts.csswg.org/css-gaps-1/
class GapRulePainter {
    WTF_MAKE_NONCOPYABLE(GapRulePainter);
public:
    GapRulePainter(const PaintInfo&, const RenderBlock& container, Margen::GapRules::GapAxis);

    // `side` is the edge of a box that the rule would be the border of. It decides where styles such as groove have their
    // light and dark halves.
    void paint(const LayoutRect&, Margen::GapRules::GapNumber, BoxSide side);

    // Paints the rules that layout worked out for a grid, flex or multi-column container. The offset takes the scroll
    // position into account, if the container scrolls.
    static void paintRules(const PaintInfo&, const RenderBlock& container, const LayoutPoint& paintOffset, const LayoutPoint& scrolledPaintOffset);

private:
    const PaintInfo& m_paintInfo;
    const CheckedRef<const RenderBlock> m_container;
    const Style::GapRuleAssignment<BorderStyle> m_styles;
    // Without currentcolor and with the colors of visited links. The next member refers to it.
    const Style::GapRuleColors m_resolvedColors;
    const Style::GapRuleAssignment<Style::Color> m_colors;
    const bool m_antialias;
};

} // namespace WebCore
