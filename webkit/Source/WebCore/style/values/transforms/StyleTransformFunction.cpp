/*
 * Copyright (C) 2007, 2008, 2009, 2010, 2011, 2012 Apple Inc. All rights reserved.
 * Copyright (C) 2012 Google Inc. All rights reserved.
 * Copyright (C) 2012, 2013 Adobe Systems Incorporated. All rights reserved.
 * Copyright (C) 2024-2025 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER “AS IS” AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
 * OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "config.h"
#include "StyleTransformFunction.h"

#include "CSSFunctionValue.h"
#include "CSSKeywordValue.h"
#include "CSSTransformListValue.h"
#include "CSSValueList.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StyleMatrix3DTransformFunction.h"
#include "StyleMatrixTransformFunction.h"
#include "StylePerspectiveTransformFunction.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include "StyleRotateTransformFunction.h"
#include "StyleScaleTransformFunction.h"
#include "StyleSkewTransformFunction.h"
#include "StyleTranslateTransformFunction.h"
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

// MARK: - Serialization

void Serialize<TransformFunction>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const TransformFunction& value)
{
    auto translateLength = [&](const auto& length) {
        if (length.isKnownZero())
            serializationForCSS(builder, context, style, Length<CSS::AllUnzoomed> { 0_css_px });
        else
            serializationForCSS(builder, context, style, length);
    };

    auto includeLength = [](const auto& length) -> bool {
        return !length.isKnownZero() || length.isPercent();
    };

    Ref function = value.function();
    switch (function->type()) {
    case TransformFunctionType::TranslateX:
        builder.append(nameLiteral(CSSValueTranslateX), '(');
        translateLength(uncheckedDowncast<TranslateTransformFunction>(function.get()).x());
        builder.append(')');
        return;
    case TransformFunctionType::TranslateY:
        builder.append(nameLiteral(CSSValueTranslateY), '(');
        translateLength(uncheckedDowncast<TranslateTransformFunction>(function.get()).y());
        builder.append(')');
        return;
    case TransformFunctionType::TranslateZ:
        builder.append(nameLiteral(CSSValueTranslateZ), '(');
        translateLength(uncheckedDowncast<TranslateTransformFunction>(function.get()).z());
        builder.append(')');
        return;
    case TransformFunctionType::Translate:
    case TransformFunctionType::Translate3D: {
        Ref translate = uncheckedDowncast<TranslateTransformFunction>(function.get());
        if (!translate->is3DOperation()) {
            if (!includeLength(translate->y())) {
                builder.append(nameLiteral(CSSValueTranslate), '(');
                translateLength(translate->x());
                builder.append(')');
                return;
            }
            builder.append(nameLiteral(CSSValueTranslate), '(');
            translateLength(translate->x());
            builder.append(", "_s);
            translateLength(translate->y());
            builder.append(')');
            return;
        }
        builder.append(nameLiteral(CSSValueTranslate3d), '(');
        translateLength(translate->x());
        builder.append(", "_s);
        translateLength(translate->y());
        builder.append(", "_s);
        translateLength(translate->z());
        builder.append(')');
        return;
    }
    case TransformFunctionType::ScaleX:
        builder.append(nameLiteral(CSSValueScaleX), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<ScaleTransformFunction>(function.get()).x());
        builder.append(')');
        return;
    case TransformFunctionType::ScaleY:
        builder.append(nameLiteral(CSSValueScaleY), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<ScaleTransformFunction>(function.get()).y());
        builder.append(')');
        return;
    case TransformFunctionType::ScaleZ:
        builder.append(nameLiteral(CSSValueScaleZ), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<ScaleTransformFunction>(function.get()).z());
        builder.append(')');
        return;
    case TransformFunctionType::Scale:
    case TransformFunctionType::Scale3D: {
        Ref scale = uncheckedDowncast<ScaleTransformFunction>(function.get());
        if (!scale->is3DOperation()) {
            if (scale->x() == scale->y()) {
                builder.append(nameLiteral(CSSValueScale), '(');
                serializationForCSS(builder, context, style, scale->x());
                builder.append(')');
                return;
            }
            builder.append(nameLiteral(CSSValueScale), '(');
            serializationForCSS(builder, context, style, scale->x());
            builder.append(", "_s);
            serializationForCSS(builder, context, style, scale->y());
            builder.append(')');
            return;
        }
        builder.append(nameLiteral(CSSValueScale3d), '(');
        serializationForCSS(builder, context, style, scale->x());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, scale->y());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, scale->z());
        builder.append(')');
        return;
    }
    case TransformFunctionType::RotateX:
        builder.append(nameLiteral(CSSValueRotateX), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<RotateTransformFunction>(function.get()).angle());
        builder.append(')');
        return;
    case TransformFunctionType::RotateY:
        builder.append(nameLiteral(CSSValueRotateY), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<RotateTransformFunction>(function.get()).angle());
        builder.append(')');
        return;
    case TransformFunctionType::RotateZ:
        builder.append(nameLiteral(CSSValueRotateZ), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<RotateTransformFunction>(function.get()).angle());
        builder.append(')');
        return;
    case TransformFunctionType::Rotate:
        builder.append(nameLiteral(CSSValueRotate), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<RotateTransformFunction>(function.get()).angle());
        builder.append(')');
        return;
    case TransformFunctionType::Rotate3D: {
        Ref rotate = uncheckedDowncast<RotateTransformFunction>(function.get());
        builder.append(nameLiteral(CSSValueRotate3d), '(');
        serializationForCSS(builder, context, style, rotate->x());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, rotate->y());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, rotate->z());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, rotate->angle());
        builder.append(')');
        return;
    }
    case TransformFunctionType::SkewX:
        builder.append(nameLiteral(CSSValueSkewX), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<SkewTransformFunction>(function.get()).angleX());
        builder.append(')');
        return;
    case TransformFunctionType::SkewY:
        builder.append(nameLiteral(CSSValueSkewY), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<SkewTransformFunction>(function.get()).angleY());
        builder.append(')');
        return;
    case TransformFunctionType::Skew: {
        Ref skew = uncheckedDowncast<SkewTransformFunction>(function.get());
        if (skew->angleY().isZero()) {
            builder.append(nameLiteral(CSSValueSkew), '(');
            serializationForCSS(builder, context, style, skew->angleX());
            builder.append(')');
            return;
        }
        builder.append(nameLiteral(CSSValueSkew), '(');
        serializationForCSS(builder, context, style, skew->angleX());
        builder.append(", "_s);
        serializationForCSS(builder, context, style, skew->angleY());
        builder.append(')');
        return;
    }
    case TransformFunctionType::Perspective:
        builder.append(nameLiteral(CSSValuePerspective), '(');
        serializationForCSS(builder, context, style, uncheckedDowncast<PerspectiveTransformFunction>(function.get()).perspective());
        builder.append(')');
        return;
    case TransformFunctionType::Matrix:
    case TransformFunctionType::Matrix3D: {
        TransformationMatrix transform;
        function->apply(transform, { }, ZoomFactor::none());
        serializationForCSS(builder, context, style, transform);
        return;
    }
    }

    RELEASE_ASSERT_NOT_REACHED();
}


// MARK: - Blending


// MARK: - Platform

auto ToPlatform<TransformFunction>::operator()(const TransformFunction& value, const FloatSize& size, ZoomFactor zoom) -> Ref<TransformOperation>
{
    return protect(value.value)->toPlatform(size, zoom);
}

// MARK: - Logging

TextStream& operator<<(TextStream& ts, const TransformFunction& value)
{
    return ts << protect(value.function());
}

} // namespace Style
} // namespace WebCore
