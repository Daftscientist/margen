// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// The painting helpers of SVGRenderSupport: what intersects the painted rectangle, clipping and stroke style. The definitions
// are those of rendering/svg/SVGRenderSupport.cpp, which keeps the geometry and tree questions.

#include "config.h"
#include "SVGRenderSupport.h"

#include "DashArray.h"
#include "GraphicsContext.h"
#include "LegacyRenderSVGShapeInlines.h"
#include "PaintInfo.h"
#include "PathOperation.h"
#include "RenderElementInlines.h"
#include "RenderSVGShapeInlines.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGeometryElement.h"
#include "SVGLengthContext.h"
#include "SVGNames.h"
#include "SVGURIReference.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"

namespace WebCore {

bool SVGRenderSupport::paintInfoIntersectsRepaintRect(const FloatRect& localRepaintRect, const AffineTransform& localTransform, const PaintInfo& paintInfo)
{
    if (localTransform.isIdentity())
        return localRepaintRect.intersects(paintInfo.rect);

    return localTransform.mapRect(localRepaintRect).intersects(paintInfo.rect);
}

void SVGRenderSupport::clipContextToCSSClippingArea(GraphicsContext& context, const RenderElement& renderer)
{
    WTF::switchOn(renderer.style().clipPath(),
        [&](const Style::BasicShapePath& clipPath) {
            auto localToParentTransform = renderer.localToParentTransform();

            auto referenceBox = clipPathReferenceBox(renderer, clipPath.referenceBox());
            referenceBox = localToParentTransform.mapRect(referenceBox);

            auto path = Style::path(clipPath.shape(), referenceBox, renderer.style().usedZoomForLength());
            path.transform(valueOrDefault(localToParentTransform.inverse()));

            context.clipPath(path, Style::windRule(clipPath.shape()));
        },
        [&](const Style::BoxPath& clipPath) {
            auto referenceBox = clipPathReferenceBox(renderer, clipPath.referenceBox());
            context.clipPath(FloatRoundedRect { referenceBox }.path());
        },
        [&](const auto&) { }
    );
}

void SVGRenderSupport::applyStrokeStyleToContext(GraphicsContext& context, const Style::ComputedStyle& style, const RenderElement& renderer)
{
    auto element = dynamicDowncast<SVGElement>(protect(renderer.element()));
    if (!element) {
        ASSERT_NOT_REACHED();
        return;
    }

    auto usedZoom = style.usedZoomForLength();
    SVGLengthContext lengthContext(element.get());
    context.setStrokeThickness(lengthContext.valueForLength(style.strokeWidth(), usedZoom));
    context.setLineCap(style.capStyle());
    context.setLineJoin(style.joinStyle());
    if (style.joinStyle() == LineJoin::Miter)
        context.setMiterLimit(style.strokeMiterLimit().value.value);

    auto& dashes = style.strokeDashArray();
    if (dashes.isNone())
        context.setStrokeStyle(StrokeStyle::SolidStroke);
    else {
        float scaleFactor = 1;

        if (auto geometryElement = dynamicDowncast<SVGGeometryElement>(*element)) {
            ASSERT(renderer.isRenderOrLegacyRenderSVGShape());
            // The path-length property wins over the pathLength attribute.
            std::optional<float> pathLength;
            if (auto length = style.pathLength().tryValue())
                pathLength = Style::evaluate<float>(*length, usedZoom);
            else if (geometryElement->hasAttribute(SVGNames::pathLengthAttr))
                pathLength = geometryElement->pathLength();

            if (pathLength) {
                if (!*pathLength) {
                    context.setStrokeStyle(StrokeStyle::SolidStroke);
                    return;
                }
                if (*pathLength > 0) {
                    if (CheckedPtr shape = dynamicDowncast<LegacyRenderSVGShape>(renderer))
                        scaleFactor = shape->getTotalLength() / *pathLength;
                    else if (CheckedPtr shape = dynamicDowncast<RenderSVGShape>(renderer))
                        scaleFactor = shape->getTotalLength() / *pathLength;
                }
            }
        }
        
        bool canSetLineDash = false;
        auto dashArray = DashArray::map(dashes, [&lengthContext, usedZoom, scaleFactor, &canSetLineDash](auto& dash) -> DashArrayElement {
            auto value = lengthContext.valueForLength(dash, usedZoom) * scaleFactor;
            if (value > 0)
                canSetLineDash = true;
            return value;
        });

        if (canSetLineDash)
            context.setLineDash(dashArray, lengthContext.valueForLength(style.strokeDashOffset(), usedZoom) * scaleFactor);
        else
            context.setStrokeStyle(StrokeStyle::SolidStroke);
    }
}

} // namespace WebCore
