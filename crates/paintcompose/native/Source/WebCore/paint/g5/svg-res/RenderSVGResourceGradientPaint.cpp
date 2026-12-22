/*
 * Copyright (C) 2023, 2024 Igalia S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

// RenderSVGResourceGradient's paint half (G5 S1B): preparing a gradient for a fill or a stroke and building it. These
// are RenderSVGResourceGradient member definitions moved here unchanged from
// rendering/svg/RenderSVGResourceGradient.cpp, which keeps construction. The members that file forwards are defined
// here as RenderSVGResourceGradient::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "RenderSVGResourceGradient.h"

#include "Gradient.h"
#include "GraphicsContext.h"
#include "RenderObjectNode.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGResourceGradientInlines.h"
#include "RenderSVGShape.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

GradientColorStops RenderSVGResourceGradient::stopsByApplyingColorFilter(const GradientColorStops& stops, const Style::ComputedStyle& style) const
{
    if (style.appleColorFilter().isNone())
        return stops;

    Style::ColorResolver colorResolver { style };
    return stops.mapColors([&](auto& color) {
        return colorResolver.colorApplyingColorFilter(color);
    });
}

GradientSpreadMethod RenderSVGResourceGradient::platformSpreadMethodFromSVGType(SVGSpreadMethodType method) const
{
    switch (method) {
    case SVGSpreadMethodUnknown:
    case SVGSpreadMethodPad:
        return GradientSpreadMethod::Pad;
    case SVGSpreadMethodReflect:
        return GradientSpreadMethod::Reflect;
    case SVGSpreadMethodRepeat:
        return GradientSpreadMethod::Repeat;
    }

    ASSERT_NOT_REACHED();
    return GradientSpreadMethod::Pad;
}

ColorInterpolationMethod RenderSVGResourceGradient::gradientColorInterpolationMethod() const
{
    switch (style().colorInterpolation()) {
    case ColorInterpolation::Auto:
    case ColorInterpolation::SRGB:
        return { ColorInterpolationMethod::SRGB { }, AlphaPremultiplication::Unpremultiplied };
    case ColorInterpolation::LinearRGB:
        return { ColorInterpolationMethod::SRGBLinear { }, AlphaPremultiplication::Unpremultiplied };
    }

    ASSERT_NOT_REACHED();
    return { ColorInterpolationMethod::SRGB { }, AlphaPremultiplication::Unpremultiplied };
}

bool RenderSVGResourceGradient::buildGradientIfNeeded(const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style, AffineTransform& userspaceTransform)
{
    if (!m_gradient) {
        collectGradientAttributesIfNeeded();
        m_gradient = createGradient(style);

        if (!m_gradient)
            return false;
    }

    auto objectBoundingBox = targetRenderer.objectBoundingBox();
    if (gradientUnits() == SVGUnitTypes::SVG_UNIT_TYPE_OBJECTBOUNDINGBOX) {
        // Gradient is not applicable on 1d objects (empty objectBoundingBox), unless 'gradientUnits' is equal to 'userSpaceOnUse'.
        if (objectBoundingBox.isEmpty())
            return false;

        userspaceTransform.translate(objectBoundingBox.location());
        userspaceTransform.scale(objectBoundingBox.size());
    }

    auto gradientTransform = this->gradientTransform();
    if (!gradientTransform.isInvertible())
        return false;
    if (!gradientTransform.isIdentity())
        userspaceTransform.multiply(gradientTransform);

    return true;
}

bool RenderSVGResourceGradient::prepareFillOperationImplementation(GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style)
{
    AffineTransform userspaceTransform;
    if (!buildGradientIfNeeded(targetRenderer, style, userspaceTransform))
        return false;

    context.setAlpha(Style::evaluate<float>(style.fillOpacity()));
    context.setFillRule(style.fillRule());
    context.setFillGradient(Ref { *m_gradient }, userspaceTransform);
    return true;
}

bool RenderSVGResourceGradient::prepareStrokeOperationImplementation(GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style)
{
    AffineTransform userspaceTransform;
    if (!buildGradientIfNeeded(targetRenderer, style, userspaceTransform))
        return false;

    if (style.vectorEffect() == VectorEffect::NonScalingStroke) {
        if (CheckedPtr shape = dynamicDowncast<RenderSVGShape>(targetRenderer))
            userspaceTransform = shape->nonScalingStrokeTransform() * userspaceTransform;
    }

    context.setAlpha(Style::evaluate<float>(style.strokeOpacity()));
    SVGRenderSupport::applyStrokeStyleToContext(context, style, targetRenderer);
    context.setStrokeGradient(Ref { *m_gradient }, userspaceTransform);
    return true;
}

} // namespace WebCore
