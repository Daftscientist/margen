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
#include "StyleMaskBorderOutset.h"

#include "AnimationUtilities.h"
#include "CSSMaskBorderOutsetValue.h"
#include "CSSPrimitiveValue.h"
#include "StyleBuilderChecking.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

DEFINE_TYPE_MAPPING(CSS::MaskBorderOutset::Value, MaskBorderOutset::Value);

auto ToCSS<MaskBorderOutset>::operator()(const MaskBorderOutset& value, const Style::ComputedStyle& style) -> CSS::MaskBorderOutset
{
    return { toCSS(value.values, style) };
}

auto ToStyle<CSS::MaskBorderOutset>::operator()(const CSS::MaskBorderOutset& value, const BuilderState& state) -> MaskBorderOutset
{
    return { toStyle(value.values, state) };
}

auto CSSValueConversion<MaskBorderOutset>::operator()(BuilderState& state, const CSSValue& value) -> MaskBorderOutset
{
    using namespace CSS::Literals;

    if (RefPtr outsetValue = dynamicDowncast<CSSMaskBorderOutsetValue>(value))
        return toStyle(outsetValue->outsets(), state);

    // Values coming from CSS Typed OM may not have been converted to a CSSMaskBorderOutsetValue.
    RefPtr primitiveValue = requiredDowncast<CSSPrimitiveValue>(state, value);
    if (!primitiveValue)
        return MaskBorderOutsetValue { 0_css_number };

    if (primitiveValue->isNumber())
        return toStyleFromCSSValue<MaskBorderOutsetValue::Number>(state, *primitiveValue);
    return toStyleFromCSSValue<MaskBorderOutsetValue::Length>(state, *primitiveValue);
}

auto CSSValueCreation<MaskBorderOutset>::operator()(CSSValuePool&, const Style::ComputedStyle& style, const MaskBorderOutset& value) -> Ref<CSSValue>
{
    return CSSMaskBorderOutsetValue::create(toCSS(value, style));
}

} // namespace Style
} // namespace WebCore
