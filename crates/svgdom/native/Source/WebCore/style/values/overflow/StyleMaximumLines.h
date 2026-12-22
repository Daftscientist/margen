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

// <'max-lines'> = auto || <integer [1,∞]>
// https://drafts.csswg.org/css-overflow-4/#propdef-max-lines
// The number is the line after which the box is clamped; auto, with or without a number, also clamps where the
// content overflows the box.
struct MaximumLines {
    using Count = Integer<CSS::Range { 1, CSS::Range::infinity }>;

    constexpr MaximumLines(CSS::Keyword::Auto)
    {
    }

    constexpr MaximumLines(Count count)
        : m_count { count }
    {
    }

    constexpr MaximumLines(Count count, CSS::Keyword::Auto)
        : m_count { count }
        , m_hasAuto { true }
    {
    }

    // The number of lines, if one was given.
    constexpr std::optional<Count> tryValue() const { return m_count; }
    constexpr bool isAuto() const { return !m_count; }
    constexpr bool hasAuto() const { return !m_count || m_hasAuto; }

    template<typename... F> decltype(auto) switchOn(F&&... f) const
    {
        auto visitor = WTF::makeVisitor(std::forward<F>(f)...);

        if (!m_count)
            return visitor(CSS::Keyword::Auto { });
        if (!m_hasAuto)
            return visitor(*m_count);
        return visitor(SpaceSeparatedTuple { *m_count, CSS::Keyword::Auto { } });
    }

    constexpr bool operator==(const MaximumLines&) const = default;

private:
    std::optional<Count> m_count;
    bool m_hasAuto { false };
};

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::MaximumLines)
