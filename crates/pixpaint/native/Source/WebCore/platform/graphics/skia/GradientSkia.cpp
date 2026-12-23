/*
 * Copyright (C) 2024 Igalia S.L.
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
#include "Gradient.h"

#if USE(SKIA)

#include "AffineTransform.h"
#include "GradientColorStops.h"
#include "GraphicsContextSkia.h"
#include "NotImplemented.h"
#include "SampledGradientBuilder.h"
#include "SkiaConversions.h"
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkColor.h>
#include <skia/core/SkColorSpace.h>
#include <skia/core/SkScalar.h>
#include <skia/core/SkShader.h>
#include <skia/effects/SkGradient.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

inline SkScalar webCoreDoubleToSkScalar(double d)
{
    return SkDoubleToScalar(std::isfinite(d) ? d : 0);
}

static SkGradient::Interpolation toSkiaInterpolation(const ColorInterpolationMethod& method)
{
    SkGradient::Interpolation interpolation;

    WTF::switchOn(method.colorSpace,
        [&] (const ColorInterpolationMethod::HSL&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kHSL;
        },
        [&] (const ColorInterpolationMethod::HWB&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kHWB;
        },
        [&] (const ColorInterpolationMethod::LCH&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kLCH;
        },
        [&] (const ColorInterpolationMethod::Lab&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kLab;
        },
        [&] (const ColorInterpolationMethod::OKLCH&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kOKLCH;
        },
        [&] (const ColorInterpolationMethod::OKLab&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kOKLab;
        },
        [&] (const ColorInterpolationMethod::SRGB&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kSRGB;
        },
        [&] (const ColorInterpolationMethod::SRGBLinear&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kSRGBLinear;
        },
        [&] (const ColorInterpolationMethod::DisplayP3&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kDisplayP3;
        },
        [&] (const ColorInterpolationMethod::A98RGB&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kA98RGB;
        },
        [&] (const ColorInterpolationMethod::ProPhotoRGB&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kProphotoRGB;
        },
        [&] (const ColorInterpolationMethod::Rec2020&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kRec2020;
        },
        // Mixing light in one linear space gives the same colours as in any other, so these need no spaces of their own.
        [&] (const ColorInterpolationMethod::DisplayP3Linear&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kSRGBLinear;
        },
        [&] (const ColorInterpolationMethod::XYZD50&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kSRGBLinear;
        },
        [&] (const ColorInterpolationMethod::XYZD65&) {
            interpolation.fColorSpace = SkGradient::Interpolation::ColorSpace::kSRGBLinear;
        },
        [&] (const auto&) {
            // FIXME: Support other color spaces once skia has support for them.
        });

    WTF::switchOn(method.colorSpace,
        [&]<typename ColorSpace> (const ColorSpace& colorSpace) {
            if constexpr (hasHueInterpolationMethod<ColorSpace>) {
                switch (colorSpace.hueInterpolationMethod) {
                case HueInterpolationMethod::Shorter:
                    interpolation.fHueMethod = SkGradient::Interpolation::HueMethod::kShorter;
                    break;
                case HueInterpolationMethod::Longer:
                    interpolation.fHueMethod = SkGradient::Interpolation::HueMethod::kLonger;
                    break;
                case HueInterpolationMethod::Increasing:
                    interpolation.fHueMethod = SkGradient::Interpolation::HueMethod::kIncreasing;
                    break;
                case HueInterpolationMethod::Decreasing:
                    interpolation.fHueMethod = SkGradient::Interpolation::HueMethod::kDecreasing;
                    break;
                }
            }
        }
    );

    switch (method.alphaPremultiplication) {
    case AlphaPremultiplication::Premultiplied:
        interpolation.fInPremul = SkGradient::Interpolation::InPremul::kYes;
        break;
    case AlphaPremultiplication::Unpremultiplied:
        interpolation.fInPremul = SkGradient::Interpolation::InPremul::kNo;
        break;
    }

    return interpolation;
}

struct ShaderStop {
    float offset;
    SkColor4f color;
};

// The stops as Skia mixes them. The colours stay outside the sRGB range if they are there (lab() and lch() often are): only
// the mixed colour is clamped, when it is drawn. A missing component (`none`) has the value of the stop next to it, so
// a stop between two others can have one colour towards each side (CSS Color 4, 12.2).
static Vector<ShaderStop, 8> shaderStops(const ColorInterpolationMethod& method, const GradientColorStops::StopVector& stops, float globalAlpha)
{
    return WTF::switchOn(method.colorSpace, [&]<typename MethodColorSpace>(const MethodColorSpace&) {
        using ColorType = typename MethodColorSpace::ColorType;

        auto components = WTF::map(stops, [](auto& stop) {
            return asColorComponents(stop.color.template toColorTypeLossyCarryingForwardMissing<ColorType>().unresolved());
        });
        auto colorNextTo = [&](size_t index, size_t neighbor) {
            auto resolved = resolveNoneComponents(components[index], components[neighbor]);
            auto [r, g, b, a] = convertColor<ExtendedSRGBA<float>>(makeFromComponents<ColorType>(resolved)).resolved();
            return SkColor4f { r, g, b, a * globalAlpha };
        };

        Vector<ShaderStop, 8> result;
        for (size_t i = 0; i < stops.size(); ++i) {
            size_t previous = i ? i - 1 : std::min(i + 1, stops.size() - 1);
            size_t next = i + 1 < stops.size() ? i + 1 : previous;
            float offset = webCoreDoubleToSkScalar(stops[i].offset);
            auto color = colorNextTo(i, previous);
            result.append({ offset, color });
            if (auto colorTowardsNext = colorNextTo(i, next); colorTowardsNext != color)
                result.append({ offset, colorTowardsNext });
        }
        return result;
    });
}

sk_sp<SkShader> Gradient::shader(float globalAlpha, const AffineTransform& gradientSpaceTransform)
{
    auto interpolation = toSkiaInterpolation(colorInterpolationMethod());

    Vector<SkColor4f, 8> colors;
    Vector<SkScalar, 8> positions;
    auto stopsForShader = shaderStops(colorInterpolationMethod(), stops().sorted().stops(), globalAlpha);
    if (stopsForShader.isEmpty())
        stopsForShader.append({ 0, SkColors::kTransparent });

    // One colour everywhere needs no geometry, which can be infinite.
    if (std::ranges::all_of(stopsForShader, [&](auto& stop) { return stop.color == stopsForShader.first().color; }))
        return SkShaders::Color(stopsForShader.first().color, SkColorSpace::MakeSRGB());

    // With `longer hue`, Skia turns through all hues between two stops of the same colour. It adds the ends itself.
    bool addsEnds = interpolation.fHueMethod != SkGradient::Interpolation::HueMethod::kLonger;
    if (addsEnds && stopsForShader.first().offset > 0)
        stopsForShader.insert(0, ShaderStop { 0, stopsForShader.first().color });
    if (addsEnds && stopsForShader.last().offset < 1)
        stopsForShader.append({ 1, stopsForShader.last().color });

    for (auto& stop : stopsForShader) {
        positions.append(stop.offset);
        colors.append(stop.color);
    }

    SkTileMode tileMode = SkTileMode::kClamp;
    switch (m_spreadMethod) {
    case GradientSpreadMethod::Pad:
        tileMode = SkTileMode::kClamp;
        break;
    case GradientSpreadMethod::Reflect:
        tileMode = SkTileMode::kMirror;
        break;
    case GradientSpreadMethod::Repeat:
        tileMode = SkTileMode::kRepeat;
        break;
    }

    SkMatrix matrix = skMatrix(gradientSpaceTransform);

    auto shader = WTF::switchOn(
        m_data,
        [&](const LinearData& data) {
            SkPoint points[] = { SkPoint::Make(data.point0.x(), data.point0.y()), SkPoint::Make(data.point1.x(), data.point1.y()) };

            return SkShaders::LinearGradient(points, { { colors.span(), positions.span(), tileMode }, interpolation }, &matrix);
        },
        [&](const RadialData& data) {
            if (data.aspectRatio != 1)
                matrix.preScale(1, 1 / data.aspectRatio, data.point0.x(), data.point0.y());

            SkPoint start = SkPoint::Make(data.point0.x(), data.point0.y());
            SkPoint end = SkPoint::Make(data.point1.x(), data.point1.y());
            SkScalar startRadius = std::max(webCoreDoubleToSkScalar(data.startRadius), 0.0f);
            SkScalar endRadius = std::max(webCoreDoubleToSkScalar(data.endRadius), 0.0f);

            return SkShaders::TwoPointConicalGradient(start, startRadius, end, endRadius, { { colors.span(), positions.span(), tileMode }, interpolation }, &matrix);
        },
        [&](const ConicData& data) {
            // Skia's renders it tilted by 90 degrees, so offset that rotation in the matrix
            matrix.preRotate(SkRadiansToDegrees(data.angleRadians) - 90.0f, data.point0.x(), data.point0.y());

            return SkShaders::SweepGradient(SkPoint::Make(data.point0.x(), data.point0.y()), { { colors.span(), positions.span(), tileMode }, interpolation }, &matrix);
        });

    return shader;
}

} // namespace WebCore

#endif // USE(SKIA)
