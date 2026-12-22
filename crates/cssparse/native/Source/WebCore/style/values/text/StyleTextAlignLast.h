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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'text-align-last'> = auto | start | end | left | right | center | justify | match-parent
// The computed value of `match-parent` is the keyword, but its used value depends on the parent's alignment and direction, which layout does not
// have at hand. Style building works the used value out and keeps both: MatchParentLeft is `match-parent` that aligns as `left`. `start` and
// `end` of the parent become `left` or `right`, so there is no MatchParentStart or MatchParentEnd. Layout reads usedTextAlignLast().
// https://drafts.csswg.org/css-text/#propdef-text-align-last
enum class TextAlignLast : uint8_t {
    Auto,
    Start,
    End,
    Left,
    Right,
    Center,
    Justify,
    MatchParentAuto,
    MatchParentLeft,
    MatchParentRight,
    MatchParentCenter,
    MatchParentJustify
};

// The alignment to use: what `match-parent` stands for, and every other value as it is.
constexpr TextAlignLast usedTextAlignLast(TextAlignLast value)
{
    switch (value) {
    case TextAlignLast::MatchParentAuto:
        return TextAlignLast::Auto;
    case TextAlignLast::MatchParentLeft:
        return TextAlignLast::Left;
    case TextAlignLast::MatchParentRight:
        return TextAlignLast::Right;
    case TextAlignLast::MatchParentCenter:
        return TextAlignLast::Center;
    case TextAlignLast::MatchParentJustify:
        return TextAlignLast::Justify;
    case TextAlignLast::Auto:
    case TextAlignLast::Start:
    case TextAlignLast::End:
    case TextAlignLast::Left:
    case TextAlignLast::Right:
    case TextAlignLast::Center:
    case TextAlignLast::Justify:
        break;
    }
    return value;
}

// MARK: - Conversion

// NOTE: Custom conversion is required to work out the used value of `match-parent`.
template<> struct CSSValueConversion<TextAlignLast> { TextAlignLast NODELETE operator()(BuilderState&, const CSSValue&); };

} // namespace Style
} // namespace WebCore
