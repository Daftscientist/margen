/*
 * Copyright (C) 2015 Google Inc. All rights reserved.
 * Copyright (C) 2016-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleBuilderState.h"
#include "StyleColor.h"

#include "AnimationUtilities.h"
#include "ColorBlending.h"
#include "CSSColorInlines.h"
#include "CSSColorValue.h"
#include "CSSKeywordColor.h"
#include "CSSKeywordValueInlines.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "DeprecatedCSSOMValue.h"
#include "Document.h"
#include "StyleAbsoluteColor.h"
#include "StyleCaretColor.h"
#include "StyleColorLayers.h"
#include "StyleColorMix.h"
#include "StyleColorResolutionState.h"
#include "StyleColorResolver.h"
#include "StyleComputedStyle.h"
#include "StyleContrastColor.h"
#include "StyleHexColor.h"
#include "StyleKeywordColor.h"
#include "StyleLightDarkColor.h"
#include "StyleRelativeAlphaColor.h"
#include "StyleRelativeColor.h"
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

Color toStyleColor(const CSS::Color& value, ColorResolutionState& state)
{
    return WTF::switchOn(value, [&](const auto& color) { return toStyleColor(color, state); });
}

Color toStyleColor(const CSS::Color& value, Ref<const Document> document, const ComputedStyle& style, const CSSToLengthConversionData& conversionData, ForVisitedLink forVisitedLink)
{
    auto resolutionState = ColorResolutionState {
        .document = document,
        .style = style,
        .conversionData = conversionData,
        .forVisitedLink = forVisitedLink
    };
    return toStyleColor(value, resolutionState);
}

Color toStyleColor(const CSS::Color& value, const BuilderState& builderState, ForVisitedLink forVisitedLink)
{
    return toStyleColor(value, builderState.document(), builderState.style(), builderState.cssToLengthConversionData(), forVisitedLink);
}

auto ToCSS<Color>::operator()(const Color& value, const Style::ComputedStyle& style) -> CSS::Color
{
    ColorResolver colorResolver { style };
    return CSS::Color { CSS::ResolvedColor { colorResolver.colorResolvingCurrentColor(value) } };
}

auto ToStyle<CSS::Color>::operator()(const CSS::Color& value, const BuilderState& builderState, ForVisitedLink forVisitedLink) -> Color
{
    return toStyleColor(value, builderState.document(), builderState.style(), builderState.cssToLengthConversionData(), forVisitedLink);
}

auto ToStyle<CSS::Color>::operator()(const CSS::Color& value, const BuilderState& builderState) -> Color
{
    return toStyle(value, builderState, ForVisitedLink::No);
}

auto CSSValueConversion<Color>::operator()(BuilderState& builderState, const CSSValue& value, ForVisitedLink forVisitedLink) -> Color
{
    if (!builderState.element() || !builderState.element()->isLink())
        forVisitedLink = ForVisitedLink::No;

    if (RefPtr color = dynamicDowncast<CSSColorValue>(value))
        return toStyle(color->color(), builderState, forVisitedLink);

    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        if (auto valueID = keywordValue->valueID(); CSS::isColorKeyword(valueID))
            return toStyle(CSS::Color { CSS::KeywordColor { valueID } }, builderState, forVisitedLink);
    }

    builderState.setCurrentPropertyInvalidAtComputedValueTime();
    return Color { WebCore::Color { } };
}

auto CSSValueConversion<Color>::operator()(BuilderState& builderState, const CSSValue& value) -> Color
{
    return this->operator()(builderState, value, ForVisitedLink::No);
}

auto CSSValueConversion<CaretColor>::operator()(BuilderState& builderState, const CSSValue& value, ForVisitedLink forVisitedLink) -> CaretColor
{
    if (isValueID(value, CSSValueAuto))
        return CSS::Keyword::Auto { };

    // Two values are a list; a single color stands on its own.
    RefPtr list = dynamicDowncast<CSSValueList>(value);
    if (!list || list->size() != 2)
        return toStyleFromCSSValue<Color>(builderState, value, forVisitedLink);

    auto caretColor = toStyleFromCSSValue<Color>(builderState, *list->item(0), forVisitedLink);
    if (isValueID(*list->item(1), CSSValueAuto))
        return caretColor;
    return { WTF::move(caretColor), toStyleFromCSSValue<Color>(builderState, *list->item(1), forVisitedLink) };
}

Ref<CSSValue> CSSValueCreation<Color>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const Color& value)
{
    ColorResolver colorResolver { style };
    return pool.createColorValue(colorResolver.colorResolvingCurrentColor(value));
}

Ref<DeprecatedCSSOMValue> DeprecatedCSSOMValueCreation<Color>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, CSSStyleDeclaration& owner, const Color& value)
{
    return CSS::createDeprecatedCSSOMValue(pool, owner, toCSS(value, style));
}

void Serialize<Color>::operator()(StringBuilder& builder, const CSS::SerializationContext&, const Style::ComputedStyle& style, const Color& value)
{
    // NOTE: The specialization of Style::Serialize is used for computed value serialization, so the resolved "used" value is used.
    ColorResolver colorResolver { style };
    builder.append(WebCore::serializationForCSS(colorResolver.colorResolvingCurrentColor(value)));
}

auto Blending<Color>::equals(const Color& a, const Color& b, const Style::ComputedStyle& aStyle, const Style::ComputedStyle& bStyle) -> bool
{
    if (a.isCurrentColor() && b.isCurrentColor())
        return true;

    if (a.isResolvedColor() && b.isResolvedColor())
        return a.resolvedColor() == b.resolvedColor();

    ColorResolver aColorResolver { aStyle };
    ColorResolver bColorResolver { bStyle };

    return aColorResolver.colorResolvingCurrentColor(a) == bColorResolver.colorResolvingCurrentColor(b);
}

auto Blending<Color>::blend(const Color& a, const Color& b, const Style::ComputedStyle& aStyle, const Style::ComputedStyle& bStyle, const BlendingContext& context) -> Color
{
    ColorResolver aColorResolver { aStyle };
    ColorResolver bColorResolver { bStyle };

    auto blended = WebCore::blend(aColorResolver.colorResolvingCurrentColor(a), bColorResolver.colorResolvingCurrentColor(b), context);

    // Between currentcolor and currentcolor there is only currentcolor, which follows the `color` of the element also while
    // that is animated. A sum can be another colour; the keyword is kept when it is not.
    if (a.isCurrentColor() && b.isCurrentColor() && (context.compositeOperation == CompositeOperation::Replace || blended == bColorResolver.colorResolvingCurrentColor(b)))
        return CSS::Keyword::Currentcolor { };

    return blended;
}

} // namespace Style
} // namespace WebCore
