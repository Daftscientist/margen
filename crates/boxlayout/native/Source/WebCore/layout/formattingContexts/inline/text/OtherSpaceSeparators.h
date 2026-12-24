// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "InlineTextItem.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/text/WTFString.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {
namespace Layout {

// https://drafts.csswg.org/css-text-4/#other-space-separators
// The characters of the Unicode general category Zs apart from U+0020 SPACE and U+00A0 NO-BREAK SPACE. White space processing leaves them
// alone, but at the end of a line they hang like preserved spaces do. InlineItemsBuilder gives them inline text items of their own where a
// line can end.
namespace OtherSpaceSeparators {

constexpr char16_t oghamSpaceMark = 0x1680;

constexpr bool isOtherSpaceSeparator(char16_t character)
{
    return character == ideographicSpace || (character >= 0x2000 && character <= 0x200A) || character == 0x202F || character == 0x205F || character == oghamSpaceMark;
}

// U+2007 FIGURE SPACE and U+202F NARROW NO-BREAK SPACE keep what is beside them on their line.
constexpr bool isNonBreaking(char16_t character)
{
    return character == 0x2007 || character == 0x202F;
}

inline bool isOtherSpaceSeparator(const InlineTextItem& inlineTextItem)
{
    auto& content = inlineTextItem.inlineTextBox().content();
    return inlineTextItem.length() && !content.is8Bit() && isOtherSpaceSeparator(content[inlineTextItem.start()]);
}

// Whether these characters hang at the end of a line. With 'white-space-collapse: break-spaces' they wrap instead, and without wrapping
// preserved white space just overflows.
inline bool hang(const Style::ComputedStyle& style)
{
    switch (style.whiteSpaceCollapse()) {
    case WhiteSpaceCollapse::Collapse:
    case WhiteSpaceCollapse::PreserveBreaks:
        return true;
    case WhiteSpaceCollapse::Preserve:
        return style.textWrapMode() != TextWrapMode::NoWrap;
    case WhiteSpaceCollapse::BreakSpaces:
        return false;
    }
    return false;
}

// Where InlineItemsBuilder gives these characters items of their own.
enum class ItemSplitting : uint8_t {
    None,
    AtWrapOpportunities, // Where a line can end, as only there they may have to hang.
    AfterEach // There is a soft wrap opportunity after every one that is not non-breaking.
};

inline ItemSplitting itemSplitting(const Style::ComputedStyle& style)
{
    if (style.whiteSpaceCollapse() == WhiteSpaceCollapse::BreakSpaces)
        return ItemSplitting::AfterEach;
    return hang(style) ? ItemSplitting::AtWrapOpportunities : ItemSplitting::None;
}

}

}
}
