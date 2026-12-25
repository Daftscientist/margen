// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/GapRuleGeometry.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/LayoutUnit.h>
#include <WebCore/StyleGapRuleData.h>
#include <optional>
#include <vector>
#include <wtf/CheckedPtr.h>
#include <wtf/CheckedRef.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/Vector.h>

namespace WebCore {

class RenderBlock;
class RenderBox;
class RenderFragmentedFlow;

// Where the columns that enclose a grid or flex container break it. Offsets count from the start of its border box along the
// block axis. Only meaningful during the layout of the container.
class EnclosingBreaks {
public:
    explicit EnclosingBreaks(const RenderBlock& container LIFETIME_BOUND);
    ~EnclosingBreaks();

    // Whether the container is in columns at all. Their height can still be unknown, and then there are no breaks yet.
    explicit operator bool() const { return !!m_flow; }

    // The first break at or after the offset.
    std::optional<LayoutUnit> nextBreak(LayoutUnit offset) const;

    // Between the end of one track or line and the start of the next one, only what is left of the gap before a break stays.
    // Returns where the next one starts. `gap` is the part that vanishes; other space, from alignment for example, does not.
    // https://drafts.csswg.org/css-align-3/#gaps
    LayoutUnit startAfterGap(LayoutUnit end, LayoutUnit start, LayoutUnit gap) const;

    // Whether the style asks for a break before or after an item.
    bool isForcedBefore(const RenderBox& item) const;
    bool isForcedAfter(const RenderBox& item) const;
    // Lets the columns know that `item` has to start in the next one, and returns where that is.
    LayoutUnit forceBreakBefore(RenderBox& item, LayoutUnit offset) const;

    // All breaks within the container.
    std::vector<double> all() const;

private:
    const RenderBlock& m_container;
    CheckedPtr<RenderFragmentedFlow> m_flow;
    LayoutUnit m_logicalTopInFlow;
};

// The computed values of CSS Gap Decorations in the terms of the geometry code.
class GapRuleStyle final : public Margen::GapRules::RuleStyle {
public:
    // What `normal` means for rule-break and rule-visibility-items depends on the container.
    enum class Container : bool { MultiColumn, Other };
    GapRuleStyle(const Style::ComputedStyle& style LIFETIME_BOUND, Container);

    static LayoutUnit usedWidth(const Style::ComputedStyle&, const Style::LineWidth&);

private:
    using GapAxis = Margen::GapRules::GapAxis;
    using GapNumber = Margen::GapRules::GapNumber;

    Margen::GapRules::Break breakBehavior(GapAxis) const final;
    Margen::GapRules::VisibleItems visibleItems(GapAxis) const final;
    double width(GapAxis, GapNumber) const final;
    std::optional<double> inset(GapAxis, Margen::GapRules::PieceEnd, bool isJunction, double crossingGapWidth) const final;

    const Style::GapRuleAxisData& data(GapAxis) const;

    const Style::ComputedStyle& m_style;
    const Container m_container;

    const Style::GapRuleAssignment<Style::LineWidth> m_columnWidths;
    const Style::GapRuleAssignment<Style::LineWidth> m_rowWidths;
};

// A piece of a rule, ready to be painted.
struct GapRule {
    // In the coordinates of the children of the container: the block axis is flow relative, the inline axis is physical.
    LayoutRect rect;
    Margen::GapRules::GapNumber gap;
    bool operator==(const GapRule&) const = default;
};

// The rules of a grid, grid lanes or flex container. Layout works them out along with the boxes, and only if the style has
// any: containers without rules have nothing here, and no member that would say so.
class GapRules {
    WTF_MAKE_TZONE_ALLOCATED(GapRules);
public:
    // The rules of the container as of its last layout, or null.
    static const GapRules* of(const RenderBlock&);

    // Whether layout has to work out rules for this container.
    static bool areNeeded(const RenderBlock&);

    // Turns a rectangle in the coordinates of the children of the container into one that counts from its start edges, with
    // the inline axis as the x axis.
    static LayoutRect flowRelativeRect(const RenderBlock&, const LayoutRect&);

    // Offsets along the inline axis count from the start edge of the border box, and so do the ones along the block axis.
    static void set(RenderBlock&, std::vector<Margen::GapRules::RulePiece>&&);
    static void clear(RenderBlock&);

    const Vector<GapRule>& columnRules() const LIFETIME_BOUND { return m_columnRules; }
    const Vector<GapRule>& rowRules() const LIFETIME_BOUND { return m_rowRules; }
    LayoutRect boundingBox() const { return m_boundingBox; }

private:
    GapRules(const RenderBlock&, const std::vector<Margen::GapRules::RulePiece>&);

    Vector<GapRule> m_columnRules;
    Vector<GapRule> m_rowRules;
    LayoutRect m_boundingBox;
};

} // namespace WebCore
