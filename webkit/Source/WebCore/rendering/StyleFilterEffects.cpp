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

// Margen: moved unchanged from the style values' files (style/values/filter-effects/Style*Function.cpp and
// style/conversion/Style{Blur,DropShadow}Function+Conversion.cpp); see StyleFilterEffects.h.

#include "config.h"
#include "StyleFilterEffects.h"

#include "ColorMatrix.h"
#include "FEColorMatrix.h"
#include "FEDropShadow.h"
#include "FEGaussianBlur.h"
#include "StyleColor.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"

namespace WebCore {
namespace Style {

auto Evaluation<Brightness, Ref<FilterEffect>>::operator()(const Brightness& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> brightnessMatrix = brightnessColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, brightnessMatrix);
}

auto Evaluation<Contrast, Ref<FilterEffect>>::operator()(const Contrast& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> contrastMatrix = contrastColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, contrastMatrix);
}

auto Evaluation<Grayscale, Ref<FilterEffect>>::operator()(const Grayscale& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> grayscaleMatrix = grayscaleColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, grayscaleMatrix);
}

auto Evaluation<HueRotate, Ref<FilterEffect>>::operator()(const HueRotate& value) -> Ref<FilterEffect>
{
    auto inputParameters = Vector<float> { evaluate<float>(value) };
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_HUEROTATE, WTF::move(inputParameters));
}

auto Evaluation<Invert, Ref<FilterEffect>>::operator()(const Invert& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> invertMatrix = invertColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, invertMatrix);
}

auto Evaluation<OpacityParameters, Ref<FilterEffect>>::operator()(const OpacityParameters& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> opacityMatrix = opacityColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, opacityMatrix);
}

auto Evaluation<Saturate, Ref<FilterEffect>>::operator()(const Saturate& value) -> Ref<FilterEffect>
{
    auto inputParameters = Vector<float> { evaluate<float>(value) };
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_SATURATE, WTF::move(inputParameters));
}

auto Evaluation<Sepia, Ref<FilterEffect>>::operator()(const Sepia& value) -> Ref<FilterEffect>
{
    ColorMatrix<5, 4> sepiaMatrix = sepiaColorMatrix(evaluate<float>(value));
    return FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX, sepiaMatrix);
}

auto Evaluation<Blur, Ref<FilterEffect>>::operator()(const Blur& value, const Style::ComputedStyle& style) -> Ref<FilterEffect>
{
    auto stdDeviation = evaluate<float>(value, style.usedZoomForLength());
    return FEGaussianBlur::create(stdDeviation, stdDeviation, EdgeModeType::None);
}

auto Evaluation<DropShadow, Ref<FilterEffect>>::operator()(const DropShadow& value, const Style::ComputedStyle& style) -> Ref<FilterEffect>
{
    auto zoom = style.usedZoomForLength();

    // FIXME: Style::roundForImpreciseConversion<int> only being used to match FilterOperation behavior.
    auto x = Style::roundForImpreciseConversion<int>(evaluate<float>(value.location.x(), zoom));
    auto y = Style::roundForImpreciseConversion<int>(evaluate<float>(value.location.y(), zoom));
    auto stdDeviation = Style::roundForImpreciseConversion<int>(evaluate<float>(value.stdDeviation, zoom));

    return FEDropShadow::create(stdDeviation, stdDeviation, x, y, value.color.resolveColor(style.color()), 1);
}

} // namespace Style
} // namespace WebCore
