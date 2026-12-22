/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'-webkit-hyphenate-limit-before'/`-webkit-hyphenate-limit-after`> = auto | <integer [0,∞]>
// NOTE: There is no standard associated with these specific properties, but there is `hyphenate-limit-chars` which offers a superset of the functionality. See https://www.w3.org/TR/css-text-4/#propdef-hyphenate-limit-chars.
struct HyphenateLimitEdge : ValueOrKeyword<Integer<CSS::Nonnegative, short>, CSS::Keyword::Auto> {
    using Base::Base;

    constexpr bool isAuto() const { return isKeyword(); }
};

// One value of <'hyphenate-limit-chars'>: auto | <integer [1,∞]>
struct HyphenateLimitCharsValue : ValueOrKeyword<Integer<CSS::Range { 1, CSS::Range::infinity }, short>, CSS::Keyword::Auto> {
    using Base::Base;

    constexpr bool isAuto() const { return isKeyword(); }
};

// <'hyphenate-limit-chars'> = [ auto | <integer [1,∞]> ]{1,3}
// https://drafts.csswg.org/css-text-4/#propdef-hyphenate-limit-chars
// The shortest word that is hyphenated, and the fewest characters before and after a hyphen. "If the third value is
// missing, it is the same as the second. If the second is missing, then it is auto." It is the standard form of the
// -webkit-hyphenate-limit-before and -after properties, which stay separate; hyphenation does not read it yet.
struct HyphenateLimitChars {
    using Value = HyphenateLimitCharsValue;

    constexpr HyphenateLimitChars(CSS::Keyword::Auto)
    {
    }

    constexpr HyphenateLimitChars(Value word, Value before, Value after)
        : word { word }
        , before { before }
        , after { after }
    {
    }

    Value word { CSS::Keyword::Auto { } };
    Value before { CSS::Keyword::Auto { } };
    Value after { CSS::Keyword::Auto { } };

    // Visits the shortest list of values that means the same: "5 2 2" is "5 2", "auto auto auto" is "auto".
    template<typename... F> decltype(auto) switchOn(F&&... f) const
    {
        auto visitor = WTF::makeVisitor(std::forward<F>(f)...);

        if (after != before)
            return visitor(SpaceSeparatedTuple { word, std::optional<Value> { before }, std::optional<Value> { after } });
        if (!before.isAuto())
            return visitor(SpaceSeparatedTuple { word, std::optional<Value> { before }, std::optional<Value> { } });
        return visitor(SpaceSeparatedTuple { word, std::optional<Value> { }, std::optional<Value> { } });
    }

    constexpr bool operator==(const HyphenateLimitChars&) const = default;
};

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::HyphenateLimitEdge)
DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::HyphenateLimitCharsValue)
DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::HyphenateLimitChars)
