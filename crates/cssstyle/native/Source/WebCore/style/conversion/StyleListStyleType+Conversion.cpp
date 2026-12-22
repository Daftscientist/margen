/*
 * Copyright (C) 2023 Apple Inc. All rights reserved.
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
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

#include "config.h"
#include "StyleListStyleType.h"

#include "CSSFunctionValue.h"
#include "CSSKeywordValue.h"
#include "CSSPropertyParserConsumer+CounterStyles.h"
#include "CSSStringValue.h"
#include "CSSValueKeywords.h"
#include "StyleBuilderChecking.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto CSSValueConversion<ListStyleType>::operator()(BuilderState& state, const CSSValue& value) -> ListStyleType
{
    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (auto valueID = keywordValue->valueID(); valueID) {
        case CSSValueNone:
            return CSS::Keyword::None { };
        default:
            return CounterStyle { CustomIdent { nameStringForSerialization(valueID) } };
        }
    }

    if (RefPtr stringValue = dynamicDowncast<CSSStringValue>(value))
        return toStyleFromCSSValue<String>(state, *stringValue);

    if (value.isFunctionValue())
        return CounterStyle { CustomIdent { emptyAtom() }, RefPtr<const SymbolsFunction> { toStyleSymbolsFunction(state, value) } };

    return CounterStyle { toStyleFromCSSValue<CustomIdent>(state, value) };
}

auto CSSValueCreation<ListStyleType>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const ListStyleType& value) -> Ref<CSSValue>
{
    return WTF::switchOn(value,
        [&](const CSS::Keyword::None& none) { return Style::createCSSValue(pool, style, none); },
        [&](const CounterStyle& counterStyle) {
            if (RefPtr symbols = counterStyle.symbols)
                return createCSSValueForSymbolsFunction(*symbols);
            return Style::createCSSValue(pool, style, counterStyle);
        },
        [&](const String& string) { return Style::createCSSValue(pool, style, string); }
    );
}

} // namespace Style
} // namespace WebCore
