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

#include "InlineTextItem.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/text/WTFString.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {
namespace Layout {

// https://drafts.csswg.org/css-text-4/#other-space-separators
// The characters of the Unicode general category Zs apart from U+0020 SPACE and U+00A0 NO-BREAK SPACE. White space processing leaves them
// alone, but at the end of a line they hang like preserved spaces do. InlineItemsBuilder gives them inline text items of their own.
namespace OtherSpaceSeparators {

constexpr char16_t oghamSpaceMark = 0x1680;

constexpr bool isOtherSpaceSeparator(char16_t character)
{
    return character == ideographicSpace || (character >= 0x2000 && character <= 0x200A) || character == 0x202F || character == 0x205F || character == oghamSpaceMark;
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

}

}
}
