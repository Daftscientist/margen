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
