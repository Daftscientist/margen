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

// MARK: Matrix

static RefPtr<const TransformFunctionBase> createMatrixTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-1/#funcdef-transform-matrix
    // matrix() = matrix( <number>#{6} )

    auto function = requiredFunctionDowncast<CSSValueMatrix, CSSPrimitiveValue, 6>(state, value);
    if (!function)
        return { };

    if (auto conversionData = state.cssToLengthConversionData(); !conversionData.evaluationTimeZoomEnabled()) {
        auto zoom = conversionData.zoom();
        return MatrixTransformFunction::create(
            toStyleFromCSSValue<Number<>>(state, protect(function->item(0))).value,
            toStyleFromCSSValue<Number<>>(state, protect(function->item(1))).value,
            toStyleFromCSSValue<Number<>>(state, protect(function->item(2))).value,
            toStyleFromCSSValue<Number<>>(state, protect(function->item(3))).value,
            toStyleFromCSSValue<Number<>>(state, protect(function->item(4))).value * zoom,
            toStyleFromCSSValue<Number<>>(state, protect(function->item(5))).value * zoom
        );
    }

    return MatrixTransformFunction::create(
        toStyleFromCSSValue<Number<>>(state, protect(function->item(0))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(1))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(2))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(3))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(4))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(5))).value
    );
}

static RefPtr<const TransformFunctionBase> createMatrix3dTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-2/#funcdef-matrix3d
    // matrix3d() = matrix3d( <number>#{16} )

    auto function = requiredFunctionDowncast<CSSValueMatrix3d, CSSPrimitiveValue, 16>(state, value);
    if (!function)
        return { };

    TransformationMatrix matrix(
        toStyleFromCSSValue<Number<>>(state, protect(function->item(0))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(1))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(2))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(3))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(4))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(5))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(6))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(7))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(8))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(9))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(10))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(11))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(12))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(13))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(14))).value,
        toStyleFromCSSValue<Number<>>(state, protect(function->item(15))).value
    );

    if (auto conversionData = state.cssToLengthConversionData(); !conversionData.evaluationTimeZoomEnabled())
        matrix.zoom(conversionData.zoom());

    return Matrix3DTransformFunction::create(WTF::move(matrix));
}

// MARK: Rotate


static RefPtr<const TransformFunctionBase> createRotate3dTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-2/#funcdef-rotate3d
    // rotate3d() = rotate3d( <number> , <number> , <number> , [ <angle> | <zero> ] )

    auto function = requiredFunctionDowncast<CSSValueRotate3d, CSSPrimitiveValue, 4>(state, value);
    if (!function)
        return { };

    auto x = toStyleFromCSSValue<Number<>>(state, protect(function->item(0)));
    auto y = toStyleFromCSSValue<Number<>>(state, protect(function->item(1)));
    auto z = toStyleFromCSSValue<Number<>>(state, protect(function->item(2)));
    auto angle = toStyleFromCSSValue<Angle<>>(state, protect(function->item(3)));

    return RotateTransformFunction::create(x, y, z, angle, TransformFunctionType::Rotate3D);
}




// MARK: Skew




// MARK: Scale


static RefPtr<const TransformFunctionBase> createScale3dTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-2/#funcdef-scale3d
    // scale3d() = scale3d( [ <number> | <percentage> ]#{3} )

    auto function = requiredFunctionDowncast<CSSValueScale3d, CSSPrimitiveValue, 3>(state, value);
    if (!function)
        return { };

    auto sx = toStyleFromCSSValue<NumberOrPercentageResolvedToNumber<>>(state, protect(function->item(0)));
    auto sy = toStyleFromCSSValue<NumberOrPercentageResolvedToNumber<>>(state, protect(function->item(1)));
    auto sz = toStyleFromCSSValue<NumberOrPercentageResolvedToNumber<>>(state, protect(function->item(2)));

    return ScaleTransformFunction::create(sx, sy, sz, TransformFunctionType::Scale3D);
}




// MARK: Translate


static RefPtr<const TransformFunctionBase> createTranslate3dTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-2/#funcdef-translate3d
    // translate3d() = translate3d( <length-percentage> , <length-percentage> , <length> )

    auto function = requiredFunctionDowncast<CSSValueTranslate3d, CSSPrimitiveValue, 3>(state, value);
    if (!function)
        return { };

    auto tx = toStyleFromCSSValue<TranslateTransformFunction::X>(state, protect(function->item(0)));
    auto ty = toStyleFromCSSValue<TranslateTransformFunction::Y>(state, protect(function->item(1)));
    auto tz = toStyleFromCSSValue<TranslateTransformFunction::Z>(state, protect(function->item(2)));

    return TranslateTransformFunction::create(WTF::move(tx), WTF::move(ty), WTF::move(tz), TransformFunctionType::Translate3D);
}




// MARK: Perspective

static RefPtr<const TransformFunctionBase> createPerspectiveTransformFunction(const CSSFunctionValue& value, BuilderState& state)
{
    // https://drafts.csswg.org/css-transforms-2/#funcdef-perspective
    // perspective() = perspective( [ <length [0,∞]> | none ] )

    auto function = requiredFunctionDowncast<CSSValuePerspective, CSSValue, 1>(state, value);
    if (!function)
        return { };

    Ref parameter = function->item(0);
    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(parameter)) {
        switch (keywordValue->valueID()) {
        case CSSValueNone:
            return PerspectiveTransformFunction::create(CSS::Keyword::None { });
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return { };
        }
    }

    RefPtr primitiveValue = requiredDowncast<CSSPrimitiveValue>(state, parameter);
    if (!primitiveValue)
        return { };

    if (primitiveValue->isLength())
        return PerspectiveTransformFunction::create(toStyleFromCSSValue<Length<CSS::NonnegativeUnzoomed>>(state, *primitiveValue));

    // FIXME: Support for <number> parameters for `perspective` is a quirk that should go away when 3d transforms are finalized.
    if (auto conversionData = state.cssToLengthConversionData(); !conversionData.evaluationTimeZoomEnabled())
        return PerspectiveTransformFunction::create(Length<CSS::NonnegativeUnzoomed> { toStyleFromCSSValue<Number<CSS::Nonnegative, float>>(state, *primitiveValue).value * conversionData.zoom() });
    return PerspectiveTransformFunction::create(Length<CSS::NonnegativeUnzoomed> { toStyleFromCSSValue<Number<CSS::Nonnegative, float>>(state, *primitiveValue).value });
}

// MARK: - Serialization


void Serialize<TransformationMatrix>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const TransformationMatrix& transform)
{
    if (transform.isAffine()) {
        auto values = [&] -> std::array<double, 6> {
            if (!style.evaluationTimeZoomEnabled()) {
                auto zoom = style.usedZoom();
                return { transform.a(), transform.b(), transform.c(), transform.d(), transform.e() / zoom, transform.f() / zoom };
            }
            return { transform.a(), transform.b(), transform.c(), transform.d(), transform.e(), transform.f() };
        }();
        builder.append(nameLiteral(CSSValueMatrix), '(', interleave(values, [&](auto& builder, auto& value) {
            CSS::serializationForCSS(builder, context, CSS::NumberRaw<> { value });
        }, ", "_s), ')');
        return;
    }

    auto values = [&] -> std::array<double, 16> {
        if (!style.evaluationTimeZoomEnabled()) {
            auto zoom = style.usedZoom();
            return {
                transform.m11(), transform.m12(), transform.m13(), transform.m14() * zoom,
                transform.m21(), transform.m22(), transform.m23(), transform.m24() * zoom,
                transform.m31(), transform.m32(), transform.m33(), transform.m34() * zoom,
                transform.m41() / zoom, transform.m42() / zoom, transform.m43() / zoom, transform.m44(),
            };
        }

        return {
            transform.m11(), transform.m12(), transform.m13(), transform.m14(),
            transform.m21(), transform.m22(), transform.m23(), transform.m24(),
            transform.m31(), transform.m32(), transform.m33(), transform.m34(),
            transform.m41(), transform.m42(), transform.m43(), transform.m44(),
        };
    }();
    builder.append(nameLiteral(CSSValueMatrix3d), '(', interleave(values, [&](auto& builder, auto& value) {
        CSS::serializationForCSS(builder, context, CSS::NumberRaw<> { value });
    }, ", "_s), ')');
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
