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
#include "StyleFontPalette.h"

#include "CSSColorMix.h"
#include "CSSCustomIdentValue.h"
#include "CSSFunctionValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSPrimitiveValue.h"
#include "CSSPropertyParserConsumer+ColorInterpolationMethod.h"
#include "CSSPropertyParserConsumer+Font.h"
#include "CSSSerializationContext.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "StyleBuilderChecking.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StyleValueTypes+CSSValueConversion.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

static std::optional<PaletteMix> toStylePaletteMix(BuilderState& state, const CSSFunctionValue& function)
{
    // The arguments are lists: the interpolation method, unless it is the default, then the components (see consumePaletteMixFunction()).
    using Percentage = Style::Percentage<CSS::Range { 0, 100 }>;

    ColorInterpolationMethod interpolationMethod = CSS::defaultInterpolationMethodForColorMix;
    Vector<WebCore::FontPalette> palettes;
    Vector<std::optional<double>> percentages;
    double specifiedSum = 0;
    size_t numberOfOmittedPercentages = 0;

    for (Ref argument : function) {
        RefPtr list = dynamicDowncast<CSSValueList>(argument);
        if (!list || !list->size())
            return std::nullopt;

        if (isValueID((*list)[0], CSSValueIn)) {
            auto method = CSSPropertyParserHelpers::colorInterpolationMethodFromValue(*list);
            if (!method)
                return std::nullopt;
            interpolationMethod = *method;
            continue;
        }

        palettes.append(toStyleFromCSSValue<FontPalette>(state, (*list)[0]).platform());
        if (list->size() > 1) {
            double percentage = toStyleFromCSSValue<Percentage>(state, (*list)[1]).value;
            percentages.append(percentage);
            specifiedSum += percentage;
        } else {
            percentages.append(std::nullopt);
            ++numberOfOmittedPercentages;
        }
    }
    if (palettes.isEmpty())
        return std::nullopt;

    // Components without a percentage share what the others leave of 100%.
    double omittedPercentage = numberOfOmittedPercentages ? std::max(0.0, (100.0 - specifiedSum) / numberOfOmittedPercentages) : 0;

    Vector<WebCore::FontPaletteMix::Component> components;
    for (size_t i = 0; i < palettes.size(); ++i)
        components.append({ WTF::move(palettes[i]), percentages[i].value_or(omittedPercentage) });
    return PaletteMix { WebCore::FontPaletteMix::create(interpolationMethod, WTF::move(components)) };
}

auto CSSValueConversion<FontPalette>::operator()(BuilderState& state, const CSSValue& value) -> FontPalette
{
    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (auto valueID = keywordValue->valueID(); valueID) {
        case CSSValueNormal:
            return CSS::Keyword::Normal { };
        case CSSValueLight:
            return CSS::Keyword::Light { };
        case CSSValueDark:
            return CSS::Keyword::Dark { };
        default:
            if (CSSPropertyParserHelpers::isSystemFontShorthand(valueID))
                return CSS::Keyword::Normal { };

            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::Normal { };
        }
    }

    if (RefPtr function = dynamicDowncast<CSSFunctionValue>(value)) {
        if (function->name() == CSSValuePaletteMix) {
            if (auto paletteMix = toStylePaletteMix(state, *function))
                return WTF::move(*paletteMix);
        }
        state.setCurrentPropertyInvalidAtComputedValueTime();
        return CSS::Keyword::Normal { };
    }

    return toStyleFromCSSValue<CustomIdent>(state, value);
}

static Ref<CSSValue> createCSSValueForPaletteMix(const WebCore::FontPaletteMix& mix)
{
    auto valueForPalette = [](const WebCore::FontPalette& palette) -> Ref<CSSValue> {
        switch (palette.type) {
        case WebCore::FontPalette::Type::Normal:
            return CSSKeywordValue::create(CSSValueNormal);
        case WebCore::FontPalette::Type::Light:
            return CSSKeywordValue::create(CSSValueLight);
        case WebCore::FontPalette::Type::Dark:
            return CSSKeywordValue::create(CSSValueDark);
        case WebCore::FontPalette::Type::Custom:
            return CSSCustomIdentValue::create(CSS::CustomIdent { palette.identifier });
        case WebCore::FontPalette::Type::Mix:
            return createCSSValueForPaletteMix(*palette.mix);
        }
        RELEASE_ASSERT_NOT_REACHED();
    };

    CSSValueListBuilder arguments;
    if (mix.interpolationMethod != CSS::defaultInterpolationMethodForColorMix)
        arguments.append(CSSPropertyParserHelpers::createColorInterpolationMethodValue(mix.interpolationMethod));

    // The percentages are left out when each is the default, 100% / n.
    double defaultPercentage = 100.0 / mix.components.size();
    bool allAreDefault = std::ranges::all_of(mix.components, [&](auto& component) { return component.percentage == defaultPercentage; });
    for (auto& component : mix.components) {
        if (allAreDefault)
            arguments.append(CSSValueList::createSpaceSeparated(valueForPalette(component.palette)));
        else
            arguments.append(CSSValueList::createSpaceSeparated(valueForPalette(component.palette), CSSPrimitiveValue::create(component.percentage, CSSUnitType::CSS_PERCENTAGE)));
    }
    return CSSFunctionValue::create(CSSValuePaletteMix, WTF::move(arguments));
}

Ref<CSSValue> CSSValueCreation<PaletteMix>::operator()(CSSValuePool&, const Style::ComputedStyle&, const PaletteMix& value)
{
    return createCSSValueForPaletteMix(value.platform);
}

// MARK: - Serialization

void Serialize<PaletteMix>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle&, const PaletteMix& value)
{
    builder.append(createCSSValueForPaletteMix(value.platform)->cssText(context));
}

// MARK: - Logging

WTF::TextStream& operator<<(WTF::TextStream& ts, const PaletteMix& value)
{
    return ts << WebCore::FontPalette { .type = WebCore::FontPalette::Type::Mix, .identifier = nullAtom(), .mix = value.platform.ptr() };
}

} // namespace Style
} // namespace WebCore
