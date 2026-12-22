/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "StyleCounterReset.h"

#include "CSSCustomIdentValue.h"
#include "CSSFunctionValue.h"
#include "CSSPrimitiveValue.h"
#include "CSSValuePair.h"
#include "StyleBuilderChecking.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include "StyleValueTypes+CSSValueConversion.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

// MARK: - Conversion

auto CSSValueConversion<CounterResetValue>::operator()(BuilderState& state, const CSSValue& value) -> CounterResetValue
{
    // The value is one of:
    //   <counter-name> <integer>        a pair
    //   reversed( <counter-name> ) <integer>   a pair
    //   reversed( <counter-name> )      a reversed counter without a value, the function alone
    // (see consumeCounterReset).

    auto reversedCounter = [&](const CSSValue& reversedFunction, std::optional<Integer<>>&& integer) -> CounterResetValue {
        auto arguments = requiredFunctionDowncast<CSSValueReversed, CSSCustomIdentValue, 1>(state, reversedFunction);
        if (!arguments)
            return { CustomIdent { emptyAtom() }, true, WTF::move(integer) };
        return { toStyleFromCSSValue<CustomIdent>(state, *arguments->begin()), true, WTF::move(integer) };
    };

    if (value.isFunctionValue())
        return reversedCounter(value, std::nullopt);

    RefPtr pair = requiredDowncast<CSSValuePair>(state, value);
    if (!pair)
        return { CustomIdent { emptyAtom() }, false, 1_css_integer };

    auto integer = requiredDowncast<CSSPrimitiveValue>(state, pair->second());
    if (!integer)
        return { CustomIdent { emptyAtom() }, false, 1_css_integer };

    if (pair->first().isFunctionValue())
        return reversedCounter(pair->first(), toStyleFromCSSValue<Integer<>>(state, *integer));

    auto name = requiredDowncast<CSSCustomIdentValue>(state, pair->first());
    if (!name)
        return { CustomIdent { emptyAtom() }, false, 1_css_integer };

    return { toStyleFromCSSValue<CustomIdent>(state, *name), false, toStyleFromCSSValue<Integer<>>(state, *integer) };
}

auto CSSValueCreation<CounterResetValue>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const CounterResetValue& value) -> Ref<CSSValue>
{
    Ref name = createCSSValue(pool, style, value.name);
    if (value.isReversed)
        name = CSSFunctionValue::create(CSSValueReversed, WTF::move(name));

    if (!value.value)
        return name;

    CSSValueListBuilder list;
    list.append(WTF::move(name));
    list.append(createCSSValue(pool, style, *value.value));
    return CSS::makeListCSSValue<SerializationSeparatorType::Space>(WTF::move(list));
}

void Serialize<CounterResetValue>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const CounterResetValue& value)
{
    if (value.isReversed) {
        builder.append("reversed("_s);
        serializationForCSS(builder, context, style, value.name);
        builder.append(')');
    } else
        serializationForCSS(builder, context, style, value.name);

    if (value.value) {
        builder.append(' ');
        serializationForCSS(builder, context, style, *value.value);
    }
}

} // namespace Style
} // namespace WebCore
