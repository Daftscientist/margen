/*
 * Copyright (C) 2024-2026 Samuel Weinig <sam@webkit.org>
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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleAppleColorFilter.h"

#include "ColorConversion.h"
#include "CSSAppleColorFilterValue.h"
#include "CSSKeywordValue.h"
#include "StyleBuilderChecking.h"
#include "StyleFilterInterpolation.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {
namespace Style {

// MARK: - Conversions

// MARK: (AppleColorFilterValueList)

auto ToCSS<AppleColorFilterValueList>::operator()(const AppleColorFilterValueList& value, const Style::ComputedStyle& style) -> CSS::AppleColorFilterValueList
{
    return CSS::AppleColorFilterValueList::map(value, [&](const auto& x) -> CSS::AppleColorFilterValue { return toCSS(x, style); });
}

auto ToStyle<CSS::AppleColorFilterValueList>::operator()(const CSS::AppleColorFilterValueList& value, const BuilderState& state) -> AppleColorFilterValueList
{
    return AppleColorFilterValueList::map(value, [&](const auto& x) -> AppleColorFilterValue { return toStyle(x, state); });
}

// MARK: (AppleColorFilter)

auto CSSValueConversion<AppleColorFilter>::operator()(BuilderState& state, const CSSValue& value) -> AppleColorFilter
{
    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (keywordValue->valueID()) {
        case CSSValueNone:
            return CSS::Keyword::None { };
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::None { };
        }
    }

    RefPtr filter = requiredDowncast<CSSAppleColorFilterValue>(state, value);
    if (!filter)
        return CSS::Keyword::None { };

    return toStyle(filter->filter(), state);
}

Ref<CSSValue> CSSValueCreation<AppleColorFilter>::operator()(CSSValuePool&, const Style::ComputedStyle& style, const AppleColorFilter& value)
{
    return CSSAppleColorFilterValue::create(toCSS(value, style));
}

} // namespace Style
} // namespace WebCore
