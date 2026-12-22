// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'grid-lanes-direction'> = normal | [ row | column ] [ fill-reverse || track-reverse ]?
// https://drafts.csswg.org/css-grid-3/#grid-lanes-direction
//
// `column` makes columns the lanes of a grid lanes container (the items stack downwards), `row` makes rows the
// lanes. `normal` leaves the choice to the track lists of the container.
struct GridLanesDirection {
    enum class Axis : uint8_t { Normal, Row, Column };

    constexpr GridLanesDirection(CSS::Keyword::Normal) { }
    constexpr GridLanesDirection(Axis axis, bool isFillReversed, bool isTrackReversed)
        : m_axis { static_cast<uint8_t>(axis) }
        , m_isFillReversed { isFillReversed }
        , m_isTrackReversed { isTrackReversed }
    {
    }

    constexpr Axis axis() const { return static_cast<Axis>(m_axis); }
    constexpr bool isNormal() const { return axis() == Axis::Normal; }
    constexpr bool isRow() const { return axis() == Axis::Row; }
    constexpr bool isColumn() const { return axis() == Axis::Column; }

    // The lanes are filled from the end edge of the stacking axis.
    constexpr bool isFillReversed() const { return m_isFillReversed; }
    // The last lane comes first in the placement order.
    constexpr bool isTrackReversed() const { return m_isTrackReversed; }

    template<typename... F> constexpr decltype(auto) switchOn(F&&... f) const
    {
        auto visitor = WTF::makeVisitor(std::forward<F>(f)...);

        auto visitWithReversals = [&](auto axisKeyword) -> decltype(auto) {
            if (isFillReversed() && isTrackReversed())
                return visitor(SpaceSeparatedTuple { axisKeyword, CSS::Keyword::FillReverse { }, CSS::Keyword::TrackReverse { } });
            if (isFillReversed())
                return visitor(SpaceSeparatedTuple { axisKeyword, CSS::Keyword::FillReverse { } });
            if (isTrackReversed())
                return visitor(SpaceSeparatedTuple { axisKeyword, CSS::Keyword::TrackReverse { } });
            return visitor(axisKeyword);
        };

        switch (axis()) {
        case Axis::Normal:
            return visitor(CSS::Keyword::Normal { });
        case Axis::Row:
            return visitWithReversals(CSS::Keyword::Row { });
        case Axis::Column:
            return visitWithReversals(CSS::Keyword::Column { });
        }
        RELEASE_ASSERT_NOT_REACHED();
    }

    constexpr bool operator==(const GridLanesDirection&) const = default;

private:
    PREFERRED_TYPE(Axis) uint8_t m_axis : 2 { static_cast<uint8_t>(Axis::Normal) };
    PREFERRED_TYPE(bool) uint8_t m_isFillReversed : 1 { false };
    PREFERRED_TYPE(bool) uint8_t m_isTrackReversed : 1 { false };
};

// MARK: - Conversion

template<> struct CSSValueConversion<GridLanesDirection> { GridLanesDirection NODELETE operator()(BuilderState&, const CSSValue&); };

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::GridLanesDirection)
