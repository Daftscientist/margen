// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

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
