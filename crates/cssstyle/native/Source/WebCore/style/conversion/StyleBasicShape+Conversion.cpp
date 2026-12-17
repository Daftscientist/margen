/*
 * Copyright (C) 2024 Samuel Weinig <sam@webkit.org>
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
#include "StyleBasicShape.h"

#include "AcceleratedEffectBasicShape.h"
#include "CSSBasicShapeValue.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "TransformOperationData.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto ToCSS<BasicShape>::operator()(const BasicShape& value, const Style::ComputedStyle& style, PathConversion conversion) -> CSS::BasicShape
{
    return WTF::switchOn(value,
        [&](const auto& shape) {
            return CSS::BasicShape { toCSS(shape, style) };
        },
        [&](const PathFunction& path) {
            return CSS::BasicShape { toCSS(path, style, conversion) };
        }
    );
}

auto ToStyle<CSS::BasicShape>::operator()(const CSS::BasicShape& value, const BuilderState& builderState, std::optional<float> zoom) -> BasicShape
{
    return WTF::switchOn(value,
        [&](const auto& shape) {
            return BasicShape { toStyle(shape, builderState) };
        },
        [&](const CSS::PathFunction& path) {
            return BasicShape { toStyle(path, builderState, zoom) };
        }
    );
}

Ref<CSSValue> CSSValueCreation<BasicShape>::operator()(CSSValuePool&, const Style::ComputedStyle& style, const BasicShape& value, PathConversion conversion)
{
    return CSSBasicShapeValue::create(toCSS(value, style, conversion));
}

BasicShape CSSValueConversion<BasicShape>::operator()(BuilderState& builderState, const CSSValue& value, std::optional<float> zoom)
{
    return toStyle(downcast<CSSBasicShapeValue>(value).shape(), builderState, zoom);
}

std::optional<WebCore::Path> tryPath(const BasicShape& shape, const TransformOperationData& transformData, ZoomFactor zoom)
{
    if (auto motionPathData = transformData.motionPathData) {
        auto containingBlockRect = motionPathData->offsetRect().rect();
        return WTF::switchOn(shape,
            [&]<ShapeWithCenterCoordinate T>(const T& shape) -> std::optional<WebCore::Path> {
                if (!shape->position)
                    return pathForCenterCoordinate(*shape, containingBlockRect, motionPathData->usedStartingPosition, zoom);
                return path(shape, containingBlockRect, zoom);
            },
            [&](const auto& shape) -> std::optional<WebCore::Path> {
                return path(shape, containingBlockRect, zoom);
            }
        );
    }
    return path(shape, transformData.boundingBox, zoom);
}

} // namespace Style
} // namespace WebCore
