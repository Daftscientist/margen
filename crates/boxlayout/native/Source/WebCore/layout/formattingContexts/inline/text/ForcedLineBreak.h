/*
 * Copyright (C) 2026 The Margen Authors. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <wtf/unicode/CharacterNames.h>

namespace WebCore {
namespace Layout {

// Characters that end the line, https://drafts.csswg.org/css-text-3/#forced-line-break
// "Preserved segment breaks, and, regardless of the white-space value, any Unicode character with the BK and NL line breaking
// class, must be treated as forced line breaks."
namespace ForcedLineBreak {

// U+000B, U+000C and U+0085 are of these classes as well, but they are control characters, and those "must be rendered as a
// visible glyph" (https://drafts.csswg.org/css-text-3/#white-space-processing). A line break would take the glyph away, so they stay text.
inline bool isForcedLineBreakRegardlessOfStyle(char16_t character)
{
    return character == lineSeparator || character == paragraphSeparator;
}

// The same, the segment break itself and the control characters. Nothing of them is visible in the string of an ellipsis, where they are all collapsed.
inline bool isForcedLineBreakInEllipsisString(char16_t character)
{
    constexpr char16_t nextLine = 0x0085;
    return character == newlineCharacter || character == verticalTabulation || character == formFeed || character == nextLine || isForcedLineBreakRegardlessOfStyle(character);
}

}
}
}
