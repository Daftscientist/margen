// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "LocaleToScriptMapping.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <unicode/uscript.h>
#include <wtf/text/AtomString.h>

namespace WebCore {
namespace Layout {

// 'line-break' has rules that only hold for Chinese and Japanese. What counts is the writing system, not the language:
// "ja-Hang" is Japanese in the Korean script, "en-Hrkt" is English in the Japanese one. ICU picks its rules by the language
// alone, so it is given a language that is written in the script of the content.
// https://drafts.csswg.org/css-text-4/#line-break-property
inline AtomString lineBreakLocale(const Style::ComputedStyle& style)
{
    auto locale = Style::toPlatform(style.computedLocale());
    if (locale.isEmpty() || style.lineBreak() == LineBreak::Auto || style.lineBreak() == LineBreak::AfterWhiteSpace || style.lineBreak() == LineBreak::Anywhere)
        return locale;

    auto isChineseOrJapaneseScript = [&] {
        switch (localeToScriptCode(locale)) {
        case USCRIPT_KATAKANA_OR_HIRAGANA:
        case USCRIPT_HIRAGANA:
        case USCRIPT_KATAKANA:
        case USCRIPT_SIMPLIFIED_HAN:
        case USCRIPT_TRADITIONAL_HAN:
        case USCRIPT_HAN:
            return true;
        default:
            return false;
        }
    }();
    auto isChineseOrJapaneseLanguage = [&] {
        auto isLanguage = [&](ASCIILiteral language) {
            return startsWithLettersIgnoringASCIICase(locale, language) && (locale.length() == 2 || locale[2] == '-' || locale[2] == '_');
        };
        return isLanguage("ja"_s) || isLanguage("zh"_s);
    }();
    if (isChineseOrJapaneseScript == isChineseOrJapaneseLanguage)
        return locale;
    return isChineseOrJapaneseScript ? "ja"_s : "en"_s;
}

} // namespace Layout
} // namespace WebCore
