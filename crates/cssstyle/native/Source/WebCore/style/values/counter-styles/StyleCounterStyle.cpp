/*
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
#include "StyleCounterStyle.h"

#include "CSSCounterStyle.h"
#include "CSSFunctionValue.h"
#include "CSSKeywordValue.h"
#include "CSSMarkup.h"
#include "CSSPropertyParserConsumer+CounterStyles.h"
#include "CSSStringValue.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "StyleBuilderChecking.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StyleString.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

static std::optional<SymbolsFunction::Type> symbolsTypeFromKeyword(CSSValueID keyword)
{
    switch (keyword) {
    case CSSValueCyclic:
        return SymbolsFunction::Type::Cyclic;
    case CSSValueNumeric:
        return SymbolsFunction::Type::Numeric;
    case CSSValueAlphabetic:
        return SymbolsFunction::Type::Alphabetic;
    case CSSValueSymbolic:
        return SymbolsFunction::Type::Symbolic;
    case CSSValueFixed:
        return SymbolsFunction::Type::Fixed;
    default:
        return std::nullopt;
    }
}

static CSSValueID keywordForSymbolsType(SymbolsFunction::Type type)
{
    switch (type) {
    case SymbolsFunction::Type::Cyclic:
        return CSSValueCyclic;
    case SymbolsFunction::Type::Numeric:
        return CSSValueNumeric;
    case SymbolsFunction::Type::Alphabetic:
        return CSSValueAlphabetic;
    case SymbolsFunction::Type::Symbolic:
        return CSSValueSymbolic;
    case SymbolsFunction::Type::Fixed:
        return CSSValueFixed;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

auto ToCSS<CounterStyle>::operator()(const CounterStyle& value, const Style::ComputedStyle& style) -> CSS::CounterStyle
{
    if (RefPtr symbols = value.symbols) {
        // The type is left out when it is symbolic, the default.
        return { CSS::SymbolsFunction {
            .parameters = {
                symbols->type != SymbolsFunction::Type::Symbolic ? std::make_optional(CSS::Keyword { keywordForSymbolsType(symbols->type) }) : std::nullopt,
                SpaceSeparatedVector<CSS::String>::map(symbols->symbols, [](auto& symbol) { return CSS::String { symbol.string() }; })
            }
        } };
    }
    return { toCSS(value.identifier, style) };
}

auto ToStyle<CSS::CounterStyle>::operator()(const CSS::CounterStyle& value, const BuilderState& state) -> CounterStyle
{
    return WTF::switchOn(value.identifier,
        [&](const CSS::Keyword& predefinedKeyword) -> CounterStyle {
            return { CustomIdent { nameStringForSerialization(predefinedKeyword.value) } };
        },
        [&](const CSS::CustomIdent& customIdent) -> CounterStyle {
            return { toStyle(customIdent, state) };
        },
        [&](const CSS::SymbolsFunction& function) -> CounterStyle {
            auto& [typeKeyword, strings] = function.parameters.value;
            auto type = SymbolsFunction::Type::Symbolic;
            if (typeKeyword)
                type = symbolsTypeFromKeyword(typeKeyword->value).value_or(type);
            auto symbols = WTF::map(strings.value, [](auto& string) { return AtomString { string.value }; });
            return { CustomIdent { emptyAtom() }, RefPtr<const SymbolsFunction> { SymbolsFunction::create(type, WTF::move(symbols)) } };
        }
    );
}

auto CSSValueConversion<CounterStyle>::operator()(BuilderState& state, const CSSValue& value) -> CounterStyle
{
    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        if (auto valueID = keywordValue->valueID(); CSSPropertyParserHelpers::isPredefinedCounterStyle(valueID))
            return { CustomIdent { nameStringForSerialization(valueID) } };

        state.setCurrentPropertyInvalidAtComputedValueTime();
        return { CustomIdent { nullAtom() } };
    }

    return { toStyleFromCSSValue<CustomIdent>(state, value) };
}

Ref<const SymbolsFunction> toStyleSymbolsFunction(BuilderState& state, const CSSValue& value)
{
    // The CSSValue is symbols( [ <symbols-type> ]? <string>+ ) with its one argument a space separated
    // list; the symbols-type is left out when it is symbolic (see consumeSymbolsFunction()).

    auto invalid = [&] {
        state.setCurrentPropertyInvalidAtComputedValueTime();
        return SymbolsFunction::create(SymbolsFunction::Type::Symbolic, { });
    };

    auto function = requiredFunctionDowncast<CSSValueSymbols, CSSValueList, 1>(state, value);
    if (!function)
        return invalid();

    auto type = SymbolsFunction::Type::Symbolic;
    Vector<AtomString> symbols;
    for (Ref item : function->item(0)) {
        if (RefPtr keyword = dynamicDowncast<CSSKeywordValue>(item)) {
            auto keywordType = symbolsTypeFromKeyword(keyword->valueID());
            if (!keywordType)
                return invalid();
            type = *keywordType;
        } else if (RefPtr string = dynamicDowncast<CSSStringValue>(item))
            symbols.append(toStyleFromCSSValue<Style::String>(state, *string).value);
        else
            return invalid();
    }
    return SymbolsFunction::create(type, WTF::move(symbols));
}

void Serialize<CounterStyle>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const CounterStyle& value)
{
    if (!value.symbols) {
        serializationForCSS(builder, context, style, value.identifier);
        return;
    }

    // symbols( <symbols-type>? <string>+ ), without the type when it is symbolic, the default.
    builder.append("symbols("_s);
    auto separator = ""_s;
    if (value.symbols->type != SymbolsFunction::Type::Symbolic) {
        builder.append(nameLiteralForSerialization(keywordForSymbolsType(value.symbols->type)));
        separator = " "_s;
    }
    for (auto& symbol : value.symbols->symbols) {
        builder.append(separator);
        serializeString(builder, symbol);
        separator = " "_s;
    }
    builder.append(')');
}

Ref<CSSValue> createCSSValueForSymbolsFunction(const SymbolsFunction& symbolsFunction)
{
    CSSValueListBuilder list;
    if (symbolsFunction.type != SymbolsFunction::Type::Symbolic)
        list.append(CSSKeywordValue::create(keywordForSymbolsType(symbolsFunction.type)));
    for (auto& symbol : symbolsFunction.symbols)
        list.append(CSSStringValue::create(CSS::String { symbol.string() }));
    return CSSFunctionValue::create(CSSValueSymbols, CSSValueList::createSpaceSeparated(WTF::move(list)));
}

} // namespace Style
} // namespace WebCore
