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

#pragma once

#include "StyleBlurFunction.h"
#include "StyleBrightnessFunction.h"
#include "StyleContrastFunction.h"
#include "StyleDropShadowFunction.h"
#include "StyleGrayscaleFunction.h"
#include "StyleHueRotateFunction.h"
#include "StyleInvertFunction.h"
#include "StyleOpacityFunction.h"
#include "StyleSaturateFunction.h"
#include "StyleSepiaFunction.h"
#include <wtf/Ref.h>

// The filter effects the CSS filter functions stand for: `Style::evaluate<Ref<FilterEffect>>(function)` makes the
// FEColorMatrix, FEGaussianBlur or FEDropShadow that draws `brightness()`, `blur()`, `drop-shadow()` and the rest.
// Upstream these are declared with the style values (style/values/filter-effects) and defined next to them. They make
// drawing objects, so they moved out of the CSS crates (cssparse, cssstyle), which hold no drawing code, to the code that
// paints filters (CSSFilterRenderer), their only user. The filter values themselves, and their platform form
// (FilterOperation), stay with the CSS crates.

namespace WebCore {

class FilterEffect;

namespace Style {

template<> struct Evaluation<Brightness, Ref<FilterEffect>> { auto operator()(const Brightness&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Contrast, Ref<FilterEffect>> { auto operator()(const Contrast&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Grayscale, Ref<FilterEffect>> { auto operator()(const Grayscale&) -> Ref<FilterEffect>; };
template<> struct Evaluation<HueRotate, Ref<FilterEffect>> { auto operator()(const HueRotate&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Invert, Ref<FilterEffect>> { auto operator()(const Invert&) -> Ref<FilterEffect>; };
template<> struct Evaluation<OpacityParameters, Ref<FilterEffect>> { auto operator()(const OpacityParameters&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Saturate, Ref<FilterEffect>> { auto operator()(const Saturate&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Sepia, Ref<FilterEffect>> { auto operator()(const Sepia&) -> Ref<FilterEffect>; };
template<> struct Evaluation<Blur, Ref<FilterEffect>> { auto operator()(const Blur&, const Style::ComputedStyle&) -> Ref<FilterEffect>; };
template<> struct Evaluation<DropShadow, Ref<FilterEffect>> { auto operator()(const DropShadow&, const Style::ComputedStyle&) -> Ref<FilterEffect>; };

} // namespace Style
} // namespace WebCore
