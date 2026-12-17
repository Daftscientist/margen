/*
 * Copyright (C) 2025 Apple Inc. All rights reserved.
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

#include "config.h"
#include "StyleTextDecorationLine.h"

#include "AnimationUtilities.h"
#include "CSSKeywordValue.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "StyleBuilderChecking.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StyleValueTypes.h"
#include <wtf/Assertions.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto CSSValueConversion<TextDecorationLine>::operator()(BuilderState& state, const CSSValue& value) -> TextDecorationLine
{
    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (keywordValue->valueID()) {
        case CSSValueNone:
            return CSS::Keyword::None { };
        case CSSValueSpellingError:
            return CSS::Keyword::SpellingError { };
        case CSSValueGrammarError:
            return CSS::Keyword::GrammarError { };
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::None { };
        }
    }

    auto valueList = requiredListDowncast<CSSValueList, CSSKeywordValue>(state, value);
    if (!valueList)
        return CSS::Keyword::None { };

    OptionSet<TextDecorationLine::Flag> flags;

    for (Ref item : *valueList) {
        switch (item->valueID()) {
        case CSSValueUnderline:
            flags.add(TextDecorationLine::Flag::Underline);
            break;
        case CSSValueOverline:
            flags.add(TextDecorationLine::Flag::Overline);
            break;
        case CSSValueLineThrough:
            flags.add(TextDecorationLine::Flag::LineThrough);
            break;
        case CSSValueBlink:
            flags.add(TextDecorationLine::Flag::Blink);
            break;
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::None { };
        }
    }

    if (flags.isEmpty()) {
        state.setCurrentPropertyInvalidAtComputedValueTime();
        return CSS::Keyword::None { };
    }

    return flags;
}

Ref<CSSValue> CSSValueCreation<OptionSet<TextDecorationLine::Flag>>::operator()(CSSValuePool&, const Style::ComputedStyle&, const OptionSet<TextDecorationLine::Flag>& value)
{
    ASSERT(!value.isEmpty());

    CSSValueListBuilder list;
    if (value.contains(TextDecorationLine::Flag::Underline))
        list.append(CSSKeywordValue::create(CSSValueUnderline));
    if (value.contains(TextDecorationLine::Flag::Overline))
        list.append(CSSKeywordValue::create(CSSValueOverline));
    if (value.contains(TextDecorationLine::Flag::LineThrough))
        list.append(CSSKeywordValue::create(CSSValueLineThrough));
    if (value.contains(TextDecorationLine::Flag::Blink))
        list.append(CSSKeywordValue::create(CSSValueBlink));
    return CSSValueList::createSpaceSeparated(WTF::move(list));
}

} // namespace Style
} // namespace WebCore
