/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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

#pragma once

#include "CSSCalcSymbolTable.h"
#include "CSSColorConversion+ToColor.h"
#include "CSSColorConversion+ToTypedColor.h"
#include "CSSColorDescriptors.h"
#include "CSSPrimitiveNumericTypes+SymbolReplacement.h"
#include "Color.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include <optional>

namespace WebCore {
namespace CSS {

template<typename D>
struct RelativeColorResolver {
    using Descriptor = D;

    WebCore::Color origin;
    CSSColorParseTypeWithCalcAndSymbols<Descriptor> components;
};

// The components of an origin color, in the color space of the function it is used in.
template<typename Descriptor>
struct RelativeColorOrigin {
    // Components can be missing (`none`): because they are in the origin color itself, or because the conversion made them
    // so (the hue of a gray). See https://drafts.csswg.org/css-color-4/#missing.
    GetColorType<Descriptor> color;

    explicit RelativeColorOrigin(const WebCore::Color& origin)
        : color { origin.template toColorTypeLossyCarryingForwardMissing<GetColorType<Descriptor>>() }
    {
    }

    // The value of each component keyword, for calculations: there a missing component counts as 0.
    CSSCalcSymbolTable symbolTable() const
    {
        auto components = asColorComponents(color.resolved());
        return CSSCalcSymbolTable {
            { std::get<0>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, components[0] * std::get<0>(Descriptor::components).symbolMultiplier },
            { std::get<1>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, components[1] * std::get<1>(Descriptor::components).symbolMultiplier },
            { std::get<2>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, components[2] * std::get<2>(Descriptor::components).symbolMultiplier },
            { std::get<3>(Descriptor::components).symbol, CSSUnitType::CSS_NUMBER, components[3] * std::get<3>(Descriptor::components).symbolMultiplier }
        };
    }

    bool isMissing(CSSValueID symbol) const
    {
        auto components = asColorComponents(color.unresolved());
        return (symbol == std::get<0>(Descriptor::components).symbol && std::isnan(components[0]))
            || (symbol == std::get<1>(Descriptor::components).symbol && std::isnan(components[1]))
            || (symbol == std::get<2>(Descriptor::components).symbol && std::isnan(components[2]))
            || (symbol == std::get<3>(Descriptor::components).symbol && std::isnan(components[3]));
    }

    // Replaces a component that is only a keyword (`r`) with the value of that component of the origin color, or with `none`
    // when it is missing there. https://drafts.csswg.org/css-color-5/#rcs-intro
    template<unsigned Index, typename Component>
    auto replaceKeyword(const Component& component, const CSSCalcSymbolTable& symbolTable) const -> GetCSSColorParseTypeWithCalcComponentResult<Descriptor, Index>
    {
        using Result = GetCSSColorParseTypeWithCalcComponentResult<Descriptor, Index>;
        return WTF::switchOn(component,
            [&](const Symbol& symbol) -> Result {
                if (isMissing(symbol.value))
                    return CSS::Keyword::None { };
                return replaceSymbol(symbol, symbolTable);
            },
            [&](const auto& other) -> Result {
                return other;
            }
        );
    }
};

template<typename Descriptor, typename ToStyle>
WebCore::Color resolveRelativeColor(const RelativeColorResolver<Descriptor>& relative, NOESCAPE const ToStyle& toStyle)
{
    const RelativeColorOrigin<Descriptor> origin { relative.origin };
    const auto symbolTable = origin.symbolTable();

    // Replace any symbol value (e.g. CSSValueR) with their corresponding channel value.
    auto& alpha = std::get<3>(relative.components);
    auto componentsWithUnevaluatedCalc = CSSColorParseTypeWithCalc<Descriptor> {
        origin.template replaceKeyword<0>(std::get<0>(relative.components), symbolTable),
        origin.template replaceKeyword<1>(std::get<1>(relative.components), symbolTable),
        origin.template replaceKeyword<2>(std::get<2>(relative.components), symbolTable),
        alpha ? std::make_optional(origin.template replaceKeyword<3>(*alpha, symbolTable)) : std::nullopt
    };

    // Evaluate any calc values to their corresponding channel value.
    auto components = StyleColorParseType<Descriptor> {
        toStyle(std::get<0>(componentsWithUnevaluatedCalc), symbolTable),
        toStyle(std::get<1>(componentsWithUnevaluatedCalc), symbolTable),
        toStyle(std::get<2>(componentsWithUnevaluatedCalc), symbolTable),
        toStyle(std::get<3>(componentsWithUnevaluatedCalc), symbolTable)
    };

    // Normalize values into their numeric form, forming a validated typed color.
    auto typedColor = convertToTypedColor<Descriptor>(components, origin.color.unresolved().alpha);

    // Convert the validated typed color into a `Color`.
    return convertToColor<Descriptor, CSSColorFunctionForm::Relative>(typedColor);
}

template<typename Descriptor>
WebCore::Color resolve(const RelativeColorResolver<Descriptor>& relative, const CSSToLengthConversionData& conversionData)
{
    return resolveRelativeColor(relative, [&](const auto& component, const CSSCalcSymbolTable& symbolTable) {
        return Style::toStyle(component, conversionData, symbolTable);
    });
}

// This resolve function should only be called if the components have been checked and don't require conversion data to be resolved.
template<typename Descriptor>
WebCore::Color resolveNoConversionDataRequired(const RelativeColorResolver<Descriptor>& relative)
{
    ASSERT(!componentsRequireConversionData<Descriptor>(relative.components));

    return resolveRelativeColor(relative, [](const auto& component, const CSSCalcSymbolTable& symbolTable) {
        return Style::toStyleNoConversionDataRequired(component, symbolTable);
    });
}

} // namespace CSS
} // namespace WebCore
