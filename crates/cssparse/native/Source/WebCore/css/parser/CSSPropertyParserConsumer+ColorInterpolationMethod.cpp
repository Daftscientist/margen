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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "CSSPropertyParserConsumer+ColorInterpolationMethod.h"

#include "CSSKeywordValueInlines.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyParser.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"
#include "ColorInterpolationMethod.h"
#include <wtf/text/StringView.h>
#include <wtf/text/WTFString.h>

namespace WebCore {
namespace CSSPropertyParserHelpers {

// MARK: - color-mix()

static std::optional<HueInterpolationMethod> hueInterpolationMethodFromKeyword(CSSValueID keyword)
{
    switch (keyword) {
    case CSSValueShorter:
        return HueInterpolationMethod::Shorter;
    case CSSValueLonger:
        return HueInterpolationMethod::Longer;
    case CSSValueIncreasing:
        return HueInterpolationMethod::Increasing;
    case CSSValueDecreasing:
        return HueInterpolationMethod::Decreasing;
    default:
        return { };
    }
}

static std::optional<ColorInterpolationMethod> colorInterpolationMethodFromKeywords(CSSValueID colorSpace, std::optional<CSSValueID> hueInterpolationMethodKeyword)
{
    std::optional<HueInterpolationMethod> hueInterpolationMethod;
    if (hueInterpolationMethodKeyword) {
        hueInterpolationMethod = hueInterpolationMethodFromKeyword(*hueInterpolationMethodKeyword);
        if (!hueInterpolationMethod)
            return { };
    }

    auto polarColorSpace = [&](auto colorInterpolationMethod) -> std::optional<ColorInterpolationMethod> {
        // <hue-interpolation-method> is optional, so if it is not provided, the default value of 'colorInterpolationMethod' is used.
        if (hueInterpolationMethod)
            colorInterpolationMethod.hueInterpolationMethod = *hueInterpolationMethod;
        return {{ colorInterpolationMethod, AlphaPremultiplication::Premultiplied }};
    };

    auto rectangularColorSpace = [&](auto colorInterpolationMethod) -> std::optional<ColorInterpolationMethod> {
        if (hueInterpolationMethod)
            return { };
        return {{ colorInterpolationMethod, AlphaPremultiplication::Premultiplied }};
    };

    switch (colorSpace) {
    case CSSValueHsl:
        return polarColorSpace(ColorInterpolationMethod::HSL { });
    case CSSValueHwb:
        return polarColorSpace(ColorInterpolationMethod::HWB { });
    case CSSValueLch:
        return polarColorSpace(ColorInterpolationMethod::LCH { });
    case CSSValueLab:
        return rectangularColorSpace(ColorInterpolationMethod::Lab { });
    case CSSValueOklch:
        return polarColorSpace(ColorInterpolationMethod::OKLCH { });
    case CSSValueOklab:
        return rectangularColorSpace(ColorInterpolationMethod::OKLab { });
    case CSSValueSRGB:
        return rectangularColorSpace(ColorInterpolationMethod::SRGB { });
    case CSSValueSrgbLinear:
        return rectangularColorSpace(ColorInterpolationMethod::SRGBLinear { });
    case CSSValueDisplayP3:
        return rectangularColorSpace(ColorInterpolationMethod::DisplayP3 { });
    case CSSValueDisplayP3Linear:
        return rectangularColorSpace(ColorInterpolationMethod::DisplayP3Linear { });
    case CSSValueA98Rgb:
        return rectangularColorSpace(ColorInterpolationMethod::A98RGB { });
    case CSSValueProphotoRgb:
        return rectangularColorSpace(ColorInterpolationMethod::ProPhotoRGB { });
    case CSSValueRec2020:
        return rectangularColorSpace(ColorInterpolationMethod::Rec2020 { });
    case CSSValueXyzD50:
        return rectangularColorSpace(ColorInterpolationMethod::XYZD50 { });
    case CSSValueXyz:
    case CSSValueXyzD65:
        return rectangularColorSpace(ColorInterpolationMethod::XYZD65 { });
    default:
        return { };
    }
}

Ref<CSSValueList> createColorInterpolationMethodValue(const ColorInterpolationMethod& method)
{
    // The serialization is the keywords of the shortest form, with `xyz` written as `xyz-d65` and the default hue method left out.
    CSSValueListBuilder keywords;
    keywords.append(CSSKeywordValue::create(CSSValueIn));
    String serialization = serializationForCSS(method);
    for (auto name : StringView { serialization }.split(' '))
        keywords.append(CSSKeywordValue::create(cssValueKeywordID(name)));
    return CSSValueList::createSpaceSeparated(WTF::move(keywords));
}

std::optional<ColorInterpolationMethod> colorInterpolationMethodFromValue(const CSSValueList& value)
{
    // in <color-space> [ <hue-interpolation-method> hue ]?
    if ((value.size() != 2 && value.size() != 4) || !isValueID(value[0], CSSValueIn))
        return { };
    return colorInterpolationMethodFromKeywords(valueID(value[1]), value.size() == 4 ? std::optional { valueID(value[2]) } : std::nullopt);
}

std::optional<ColorInterpolationMethod> consumeColorInterpolationMethod(CSSParserTokenRange& args, CSS::PropertyParserState&)
{
    // <rectangular-color-space> = srgb | srgb-linear | display-p3 | a98-rgb | prophoto-rgb | rec2020 | lab | oklab | xyz | xyz-d50 | xyz-d65
    // <polar-color-space> = hsl | hwb | lch | oklch
    // <hue-interpolation-method> = [ shorter | longer | increasing | decreasing ] hue
    // <color-interpolation-method> = in [ <rectangular-color-space> | <polar-color-space> <hue-interpolation-method>? ]

    ASSERT(args.peek().id() == CSSValueIn);
    consumeIdentRaw(args);

    auto colorSpace = consumeIdentRaw(args);
    if (!colorSpace)
        return { };

    auto hueInterpolationMethod = consumeIdentRaw<CSSValueShorter, CSSValueLonger, CSSValueIncreasing, CSSValueDecreasing>(args);
    // If the hue-interpolation-method was provided it must be followed immediately by the 'hue' identifier.
    if (hueInterpolationMethod && !consumeIdentRaw<CSSValueHue>(args))
        return { };

    return colorInterpolationMethodFromKeywords(*colorSpace, hueInterpolationMethod);
}

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
