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
#include "CSSRelativeAlphaColorResolver.h"

#include "CSSCalcSymbolTable.h"
#include "CSSColorConversion+ToColor.h"
#include "CSSColorConversion+ToTypedColor.h"
#include "CSSPrimitiveNumericTypes+SymbolReplacement.h"
#include "ColorConversion.h"
#include "ColorUtilities.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include <cmath>
#include <type_traits>

namespace WebCore {
namespace CSS {

// The origin with its alpha replaced. The result keeps the origin's color space and components, missing ones included, and
// is written with color() whatever the origin was (alpha(from red / 0.5) is color(srgb 1 0 0 / 0.5)), as the result of a
// relative color is.
//
// A color kept as 8-bit sRGB is first widened to floating point sRGB: 8 bits have no way to say "none" for the alpha, and
// they would round an alpha such as 0.5 to 128/255.
static WebCore::Color colorWithReplacedAlpha(const WebCore::Color& origin, float alpha)
{
    OptionSet<WebCore::Color::Flags> flags { WebCore::Color::Flags::UseColorFunctionSerialization };
    if (origin.isSemantic())
        flags.add(WebCore::Color::Flags::Semantic);

    return origin.callOnUnderlyingType([&]<typename ColorType>(const ColorType& underlyingColor) -> WebCore::Color {
        if constexpr (std::is_same_v<ColorType, SRGBA<uint8_t>>)
            return { colorWithOverriddenAlpha(convertColor<SRGBA<float>>(underlyingColor), alpha), flags };
        else
            return { colorWithOverriddenAlpha(underlyingColor, alpha), flags };
    });
}

// A color whose alpha is "none" keeps it when the new alpha is exactly the `alpha` keyword (alpha(from color(srgb 1 0 0 / none) / alpha)).
// In any other expression the keyword is the alpha as the channel keywords of relative colors read missing components: as 0.
static bool isBareAlphaKeyword(const RelativeAlphaColor::Alpha& alpha)
{
    return WTF::holdsAlternative<CSS::Symbol>(alpha);
}

// https://drafts.csswg.org/css-color-5/#relative-alpha
WebCore::Color resolve(const RelativeAlphaColorResolver& resolver, const CSSToLengthConversionData& conversionData)
{
    using Descriptor = RelativeAlphaColor::Descriptor;

    if (!resolver.alpha)
        return resolver.origin;

    if (isBareAlphaKeyword(*resolver.alpha))
        return colorWithReplacedAlpha(resolver.origin, resolver.origin.unresolvedAlphaAsFloat());

    auto originAlpha = resolver.origin.alphaAsFloat();

    const CSSCalcSymbolTable symbolTable {
        { std::get<0>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, originAlpha * std::get<0>(Descriptor::components).symbolMultiplier },
    };

    // Replace symbol value (e.g. CSSValueAlpha) to its corresponding value.
    auto componentWithUnevaluatedCalc = replaceSymbol(*resolver.alpha, symbolTable);

    // Evaluated any calc value to their corresponding channel value.
    auto component = Style::toStyle(componentWithUnevaluatedCalc, conversionData, symbolTable);

    // Normalize value into its numeric form.
    auto alpha = convertToTypeColorComponent<Descriptor, 0>(component);

    // Return origin color with alpha replaced.
    return colorWithReplacedAlpha(resolver.origin, alpha);
}

WebCore::Color resolveNoConversionDataRequired(const RelativeAlphaColorResolver& resolver)
{
    ASSERT(!requiresConversionData(resolver.alpha));

    using Descriptor = RelativeAlphaColor::Descriptor;

    if (!resolver.alpha)
        return resolver.origin;

    if (isBareAlphaKeyword(*resolver.alpha))
        return colorWithReplacedAlpha(resolver.origin, resolver.origin.unresolvedAlphaAsFloat());

    auto originAlpha = resolver.origin.alphaAsFloat();

    const CSSCalcSymbolTable symbolTable {
        { std::get<0>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, originAlpha * std::get<0>(Descriptor::components).symbolMultiplier },
    };

    // Replace any symbol value (e.g. CSSValueAlpha) with its corresponding value.
    auto componentWithUnevaluatedCalc = replaceSymbol(*resolver.alpha, symbolTable);

    // Evaluate any calc value to its corresponding channel value.
    auto component = Style::toStyleNoConversionDataRequired(componentWithUnevaluatedCalc, symbolTable);

    // Normalize value into its numeric form.
    auto alpha = convertToTypeColorComponent<Descriptor, 0>(component);

    // Return origin color with alpha replaced.
    return colorWithReplacedAlpha(resolver.origin, alpha);
}

} // namespace CSS
} // namespace WebCore
