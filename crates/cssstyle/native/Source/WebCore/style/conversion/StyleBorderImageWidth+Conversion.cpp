/*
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
#include "StyleBorderImageWidth.h"

#include "AnimationUtilities.h"
#include "CSSBorderImageWidthValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSPrimitiveValue.h"
#include "StyleBuilderChecking.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

DEFINE_TYPE_MAPPING(CSS::BorderImageWidth::Value, BorderImageWidth::Value);

auto ToCSS<BorderImageWidth>::operator()(const BorderImageWidth& value, const Style::ComputedStyle& style) -> CSS::BorderImageWidth
{
    return { toCSS(value.values, style), value.legacyWebkitBorderImage };
}

auto ToStyle<CSS::BorderImageWidth>::operator()(const CSS::BorderImageWidth& value, const BuilderState& state) -> BorderImageWidth
{
    return { toStyle(value.values, state), value.legacyWebkitBorderImage };
}

auto CSSValueConversion<BorderImageWidth>::operator()(BuilderState& state, const CSSValue& value) -> BorderImageWidth
{
    using namespace CSS::Literals;

    if (RefPtr widthValue = dynamicDowncast<CSSBorderImageWidthValue>(value))
        return toStyle(widthValue->widths(), state);

    // Values coming from CSS Typed OM may not have been converted to a CSSBorderImageWidthValue.
    if (isValueID(value, CSSValueAuto))
        return CSS::Keyword::Auto { };

    RefPtr primitiveValue = requiredDowncast<CSSPrimitiveValue>(state, value);
    if (!primitiveValue)
        return BorderImageWidthValue { 1_css_number };

    if (primitiveValue->isNumber())
        return toStyleFromCSSValue<BorderImageWidthValue::Number>(state, *primitiveValue);
    return toStyleFromCSSValue<BorderImageWidthValue::LengthPercentage>(state, *primitiveValue);
}

auto CSSValueCreation<BorderImageWidth>::operator()(CSSValuePool&, const Style::ComputedStyle& style, const BorderImageWidth& value) -> Ref<CSSValue>
{
    return CSSBorderImageWidthValue::create(toCSS(value, style));
}

} // namespace Style
} // namespace WebCore
