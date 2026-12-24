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

#include "LocaleToScriptMapping.h"
#include <unicode/uchar.h>
#include <unicode/uscript.h>
#include <unicode/utf16.h>
#include <wtf/text/StringView.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {
namespace Layout {

// https://drafts.csswg.org/css-text-4/#line-break-transform
// A collapsible segment break (a line feed in the source) turns into a space, or it is removed, depending on the characters around it:
// scripts that put no spaces between words would otherwise get one wherever the author wrapped a line of the source.
namespace SegmentBreakTransformation {

enum class WritingSystem : bool { ChineseJapaneseOrYi, Other };

inline WritingSystem writingSystem(const String& locale)
{
    if (locale.isEmpty())
        return WritingSystem::Other;
    switch (localeToScriptCode(locale)) {
    case USCRIPT_KATAKANA_OR_HIRAGANA:
    case USCRIPT_SIMPLIFIED_HAN:
    case USCRIPT_TRADITIONAL_HAN:
    case USCRIPT_HAN:
    case USCRIPT_YI:
        return WritingSystem::ChineseJapaneseOrYi;
    default:
        return WritingSystem::Other;
    }
}

// Default ignorable characters (variation selectors, soft hyphens, bidi controls) are not one of the characters around a segment break.
// U+200B ZERO WIDTH SPACE is default ignorable as well, but it is what the rules look for first.
inline bool isIgnored(char32_t character)
{
    return character != zeroWidthSpace && u_hasBinaryProperty(character, UCHAR_DEFAULT_IGNORABLE_CODE_POINT);
}

// The first and the last character that count, 0 when there is none.
inline char32_t firstCharacter(StringView text)
{
    for (auto character : text.codePoints()) {
        if (!isIgnored(character))
            return character;
    }
    return 0;
}

inline char32_t lastCharacter(StringView text)
{
    if (text.is8Bit()) {
        for (auto index = text.length(); index--;) {
            if (!isIgnored(text[index]))
                return text[index];
        }
        return 0;
    }
    auto characters = text.span16();
    for (size_t index = characters.size(); index;) {
        char32_t character;
        U16_PREV(characters, 0, index, character);
        if (!isIgnored(character))
            return character;
    }
    return 0;
}

inline bool shouldRemove(char32_t before, char32_t after, WritingSystem writingSystem)
{
    if (before == zeroWidthSpace || after == zeroWidthSpace)
        return true;
    if (!before || !after)
        return false;

    auto width = [](char32_t character) {
        return static_cast<UEastAsianWidth>(u_getIntPropertyValue(character, UCHAR_EAST_ASIAN_WIDTH));
    };
    auto isCurrencySymbol = [](char32_t character) {
        // Amounts of money keep the space around them. U+20A9 WON SIGN is halfwidth, but it is written in Korean text.
        return U_GET_GC_MASK(character) & U_GC_SC_MASK && u_getIntPropertyValue(character, UCHAR_EAST_ASIAN_WIDTH) != U_EA_FULLWIDTH;
    };
    auto isEastAsian = [&](char32_t character) {
        auto characterWidth = width(character);
        if (characterWidth != U_EA_FULLWIDTH && characterWidth != U_EA_WIDE && characterWidth != U_EA_HALFWIDTH)
            return false;
        // Emoji are wide, but no text of a script.
        if (u_hasBinaryProperty(character, UCHAR_EMOJI_PRESENTATION))
            return false;
        return u_getIntPropertyValue(character, UCHAR_SCRIPT) != USCRIPT_HANGUL && !isCurrencySymbol(character);
    };

    auto isEastAsianBefore = isEastAsian(before);
    auto isEastAsianAfter = isEastAsian(after);
    if (isEastAsianBefore && isEastAsianAfter)
        return true;
    if (writingSystem != WritingSystem::ChineseJapaneseOrYi)
        return false;

    auto isPunctuationSymbolOrSpace = [](char32_t character) {
        return U_GET_GC_MASK(character) & (U_GC_P_MASK | U_GC_S_MASK | U_GC_ZS_MASK);
    };
    // Punctuation of the writing system itself brings its own space along.
    if ((isEastAsianBefore && isPunctuationSymbolOrSpace(before)) || (isEastAsianAfter && isPunctuationSymbolOrSpace(after)))
        return true;
    // Quotation marks and the like are shared with other scripts. The text on their other side tells which kind this is.
    auto isAmbiguousPunctuation = [&](char32_t character) {
        return width(character) == U_EA_AMBIGUOUS && isPunctuationSymbolOrSpace(character) && !isCurrencySymbol(character);
    };
    return (isEastAsianBefore && isAmbiguousPunctuation(after)) || (isAmbiguousPunctuation(before) && isEastAsianAfter);
}

}

}
}
