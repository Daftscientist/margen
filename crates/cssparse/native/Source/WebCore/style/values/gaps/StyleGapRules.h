// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/RenderStyleConstants.h>
#include <WebCore/StyleColor.h>
#include <WebCore/StyleLineWidth.h>
#include <WebCore/StylePrimitiveNumericOrKeyword.h>
#include <algorithm>
#include <limits>
#include <wtf/StdLibExtras.h>
#include <wtf/Vector.h>

namespace WebCore {
namespace Style {

// The values that CSS Gap Decorations gives to the rules in the gaps of a container.
// https://drafts.csswg.org/css-gaps-1/

// Part of a list of values, such as `1px, 2px`, `repeat(3, 1px, 2px)` or `repeat(auto, 1px, 2px)`.
template<typename T> struct GapRuleListPart {
    // How often the values follow each other. For repeat(auto) that depends on the number of gaps, and this is 0.
    static constexpr unsigned autoRepeat = 0;

    unsigned repetitions { 1 };
    // Whether the values are in a repeat(). Only the text form needs it, to tell `repeat(1, 1px)` from `1px`.
    bool isRepeat { false };
    Vector<T, 1> values;

    bool isAutoRepeat() const { return repetitions == autoRepeat; }

    // The number of values after repeating them. Cannot overflow: both factors have 32 bits.
    uint64_t expandedSize() const { return static_cast<uint64_t>(repetitions) * values.size(); }

    bool operator==(const GapRuleListPart&) const = default;
};

// <line-width-list> | <auto-line-width-list>, and the same for styles and colors. The parts keep their repeat() form, so
// the memory a list takes depends on what was written and not on the counts in it.
// https://drafts.csswg.org/css-gaps-1/#lists-repeat
template<typename T> class GapRuleList {
public:
    using Value = T;
    using Part = GapRuleListPart<T>;

    GapRuleList(T&& value) { m_parts.append(Part { .values = { WTF::move(value) } }); }
    explicit GapRuleList(Vector<Part, 1>&& parts)
        : m_parts(WTF::move(parts))
    {
        ASSERT(!m_parts.isEmpty());
        ASSERT(std::ranges::none_of(m_parts, [](auto& part) { return part.values.isEmpty(); }));
        ASSERT(std::ranges::count_if(m_parts, [](auto& part) { return part.isAutoRepeat(); }) <= 1);
    }

    const Vector<Part, 1>& parts() const LIFETIME_BOUND { return m_parts; }

    // True if `matches` is true for one of the values, whether or not there is a gap that uses it.
    template<typename Predicate> bool containsIf(NOESCAPE const Predicate& matches) const
    {
        return std::ranges::any_of(m_parts, [&](auto& part) {
            return std::ranges::any_of(part.values, matches);
        });
    }

    bool operator==(const GapRuleList&) const = default;

private:
    Vector<Part, 1> m_parts;
};

struct GapRuleWidths : GapRuleList<LineWidth> {
    using GapRuleList::GapRuleList;
    bool operator==(const GapRuleWidths&) const = default;
};

struct GapRuleStyles : GapRuleList<BorderStyle> {
    using GapRuleList::GapRuleList;
    GapRuleStyles(CSS::Keyword::None) : GapRuleList(BorderStyle::None) { }
    bool operator==(const GapRuleStyles&) const = default;
};

struct GapRuleColors : GapRuleList<Color> {
    using GapRuleList::GapRuleList;
    GapRuleColors(CSS::Keyword::Currentcolor keyword) : GapRuleList(Color { keyword }) { }
    bool operator==(const GapRuleColors&) const = default;
};

template<typename T> concept GapRuleListDerived = std::same_as<T, GapRuleWidths> || std::same_as<T, GapRuleStyles> || std::same_as<T, GapRuleColors>;

// Finds the value of each gap of a container. Making one takes time for every part of the list, and a lookup hardly any, so
// make one for all gaps and not one for each. The list has to outlive this.
// https://drafts.csswg.org/css-gaps-1/#assigning
template<typename T> class GapRuleAssignment {
public:
    explicit GapRuleAssignment(const GapRuleList<T>& list LIFETIME_BOUND)
        : m_parts(list.parts())
    {
        if (m_parts.size() == 1)
            return;

        uint64_t end = 0;
        m_ends.reserveInitialCapacity(m_parts.size());
        for (auto& part : m_parts) {
            if (part.isAutoRepeat()) {
                m_autoRepeatIndex = m_ends.size();
                m_sizeBeforeAutoRepeat = end;
            } else
                end = saturatedSum(end, part.expandedSize());
            m_ends.append(end);
        }
        m_expandedSize = end;
    }

    // `gapCount` is the number of gaps that share the list, and `gap` is less than that.
    const T& valueFor(size_t gap, size_t gapCount) const LIFETIME_BOUND
    {
        if (m_parts.size() == 1)
            return m_parts[0].values[gap % m_parts[0].values.size()];

        uint64_t index = gap;
        if (m_autoRepeatIndex == notFound)
            index %= m_expandedSize;
        else if (gap >= m_sizeBeforeAutoRepeat) {
            // The values before repeat(auto) go to the first gaps, the ones after it to the last of the gaps that are left,
            // and the gaps in between repeat the values inside.
            uint64_t gapsLeft = gapCount - m_sizeBeforeAutoRepeat;
            uint64_t firstGapAfterAutoRepeat = gapCount - std::min(gapsLeft, m_expandedSize - m_sizeBeforeAutoRepeat);
            if (gap < firstGapAfterAutoRepeat) {
                auto& values = m_parts[m_autoRepeatIndex].values;
                return values[(gap - m_sizeBeforeAutoRepeat) % values.size()];
            }
            index = m_sizeBeforeAutoRepeat + (gap - firstGapAfterAutoRepeat);
        }

        // The first part that ends after `index`; repeat(auto) has no size of its own here and is never found.
        size_t partIndex = std::ranges::upper_bound(m_ends, index) - m_ends.begin();
        auto& values = m_parts[partIndex].values;
        uint64_t start = partIndex ? m_ends[partIndex - 1] : 0;
        return values[(index - start) % values.size()];
    }

private:
    static uint64_t saturatedSum(uint64_t a, uint64_t b)
    {
        return a > std::numeric_limits<uint64_t>::max() - b ? std::numeric_limits<uint64_t>::max() : a + b;
    }

    const Vector<GapRuleListPart<T>, 1>& m_parts;
    // For each part the number of values up to its end, not counting the ones in repeat(auto).
    Vector<uint64_t, 4> m_ends;
    uint64_t m_expandedSize { 0 };
    size_t m_autoRepeatIndex { notFound };
    uint64_t m_sizeBeforeAutoRepeat { 0 };
};

// <'column-rule-inset-cap-start'> = <length-percentage> | overlap-join
// https://drafts.csswg.org/css-gaps-1/#inset
struct GapRuleInset : PrimitiveNumericOrKeyword<LengthPercentage<CSS::AllUnzoomed>, CSS::Keyword::OverlapJoin> {
    using Base::Base;

    ALWAYS_INLINE bool isOverlapJoin() const { return holdsAlternative<CSS::Keyword::OverlapJoin>(); }
};

// MARK: - Conversion

template<> struct CSSValueConversion<GapRuleWidths> { auto operator()(BuilderState&, const CSSValue&) -> GapRuleWidths; };
template<> struct CSSValueConversion<GapRuleStyles> { auto operator()(BuilderState&, const CSSValue&) -> GapRuleStyles; };
template<> struct CSSValueConversion<GapRuleColors> {
    auto operator()(BuilderState&, const CSSValue&, ForVisitedLink) -> GapRuleColors;
    auto operator()(BuilderState&, const CSSValue&) -> GapRuleColors;
};

template<> struct CSSValueCreation<GapRuleWidths> { auto operator()(CSSValuePool&, const Style::ComputedStyle&, const GapRuleWidths&) -> Ref<CSSValue>; };
template<> struct CSSValueCreation<GapRuleStyles> { auto operator()(CSSValuePool&, const Style::ComputedStyle&, const GapRuleStyles&) -> Ref<CSSValue>; };
template<> struct CSSValueCreation<GapRuleColors> { auto operator()(CSSValuePool&, const Style::ComputedStyle&, const GapRuleColors&) -> Ref<CSSValue>; };

// MARK: - Serialization

template<> struct Serialize<GapRuleWidths> { void operator()(StringBuilder&, const CSS::SerializationContext&, const Style::ComputedStyle&, const GapRuleWidths&); };
template<> struct Serialize<GapRuleStyles> { void operator()(StringBuilder&, const CSS::SerializationContext&, const Style::ComputedStyle&, const GapRuleStyles&); };
template<> struct Serialize<GapRuleColors> { void operator()(StringBuilder&, const CSS::SerializationContext&, const Style::ComputedStyle&, const GapRuleColors&); };

// MARK: - Blending

// Lists are repeated until they have the same length, like the lists of other properties. With repeat(auto) that is only
// possible if both lists have one, with the same number of values before it and after it.
// https://drafts.csswg.org/css-gaps-1/#interpolation-behavior
template<> struct Blending<GapRuleWidths> {
    auto canBlend(const GapRuleWidths&, const GapRuleWidths&) -> bool;
    auto blend(const GapRuleWidths&, const GapRuleWidths&, const Style::ComputedStyle&, const Style::ComputedStyle&, const Interpolation::Context&) -> GapRuleWidths;
};
template<> struct Blending<GapRuleColors> {
    auto equals(const GapRuleColors&, const GapRuleColors&, const Style::ComputedStyle&, const Style::ComputedStyle&) -> bool;
    auto canBlend(const GapRuleColors&, const GapRuleColors&) -> bool;
    constexpr auto requiresInterpolationForAccumulativeIteration(const GapRuleColors&, const GapRuleColors&) -> bool { return true; }
    auto blend(const GapRuleColors&, const GapRuleColors&, const Style::ComputedStyle&, const Style::ComputedStyle&, const Interpolation::Context&) -> GapRuleColors;
};

// MARK: - Logging

WTF::TextStream& operator<<(WTF::TextStream&, const GapRuleWidths&);
WTF::TextStream& operator<<(WTF::TextStream&, const GapRuleStyles&);
WTF::TextStream& operator<<(WTF::TextStream&, const GapRuleColors&);

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::GapRuleInset)
