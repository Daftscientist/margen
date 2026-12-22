// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StylePrimitiveNumericTypes.h>
#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'text-fit'> = none | [ [ grow | shrink ] [ consistent | per-line | per-line-all ]? <percentage [0,∞]>? ]
// https://drafts.csswg.org/css-fonts-5/#text-fit (the tests are under css-text)
// Scales the font size of each line, or of all lines alike, to fill the line box, up to the given limit. Layout does
// not read it yet (docs/STUBS.md).
struct TextFit {
    enum class Direction : uint8_t { Grow, Shrink };
    // consistent scales every line alike; per-line scales each line; per-line-all scales the last line too.
    enum class Method : uint8_t { Consistent, PerLine, PerLineAll };
    using Limit = Percentage<CSS::Nonnegative>;

    constexpr TextFit(CSS::Keyword::None)
    {
    }

    constexpr TextFit(Direction direction, Method method, std::optional<Limit> limit)
        : m_isNone { false }
        , m_direction { direction }
        , m_method { method }
        , m_limit { limit }
    {
    }

    constexpr bool isNone() const { return m_isNone; }
    constexpr Direction direction() const { return m_direction; }
    constexpr Method method() const { return m_method; }
    constexpr std::optional<Limit> limit() const { return m_limit; }

    // The computed value leaves out consistent, the default method.
    template<typename... F> decltype(auto) switchOn(F&&... f) const
    {
        auto visitor = WTF::makeVisitor(std::forward<F>(f)...);

        if (m_isNone)
            return visitor(CSS::Keyword::None { });

        using DirectionKeyword = Variant<CSS::Keyword::Grow, CSS::Keyword::Shrink>;
        using MethodKeyword = Variant<CSS::Keyword::PerLine, CSS::Keyword::PerLineAll>;

        auto direction = m_direction == Direction::Grow ? DirectionKeyword { CSS::Keyword::Grow { } } : DirectionKeyword { CSS::Keyword::Shrink { } };
        std::optional<MethodKeyword> method;
        if (m_method == Method::PerLine)
            method = MethodKeyword { CSS::Keyword::PerLine { } };
        else if (m_method == Method::PerLineAll)
            method = MethodKeyword { CSS::Keyword::PerLineAll { } };

        return visitor(SpaceSeparatedTuple { direction, method, m_limit });
    }

    constexpr bool operator==(const TextFit&) const = default;

private:
    bool m_isNone { true };
    Direction m_direction { Direction::Grow };
    Method m_method { Method::Consistent };
    std::optional<Limit> m_limit;
};

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::TextFit)
