/*
 * Copyright (C) Research In Motion Limited 2009-2010. All rights reserved.
 * Copyright (C) 2022-2023 Apple Inc. All rights reserved.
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

// LegacyRenderSVGResourceMasker's paint half (G5 S2B): applying a mask and drawing the mask content. These are
// LegacyRenderSVGResourceMasker member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceMasker.cpp, which keeps the mask bounds, the mask cache and the resource
// bounding box. The members that file forwards are defined here as LegacyRenderSVGResourceMasker::<name>Implementation;
// the ones only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceMasker.h"

#include "ContainerNodeInlines.h"
#include "Element.h"
#include "ElementChildIteratorInlines.h"
#include "FloatPoint.h"
#include "GraphicsContext.h"
#include "GraphicsContextStateSaver.h"
#include "Image.h"
#include "ImageBuffer.h"
#include "IntRect.h"
#include "LegacyRenderSVGResourceMaskerInlines.h"
#include "SVGRenderingContext.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

auto LegacyRenderSVGResourceMasker::applyResourceImplementation(RenderElement& renderer, const Style::ComputedStyle&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) -> OptionSet<ApplyResult>
{
    ASSERT(context);
    ASSERT_UNUSED(resourceMode, !resourceMode);

    auto result = m_masker.ensure(renderer, [] {
        return makeUnique<MaskerData>();
    });

    bool missingMaskerData = result.isNewEntry;
    MaskerData* maskerData = result.iterator->value.get();
    AffineTransform absoluteTransform = SVGRenderingContext::calculateTransformationToOutermostCoordinateSystem(renderer);
    FloatRect decoratedBounds = renderer.decoratedBoundingBox();

    // Masks define a clipping region via x/y/width/height attributes.
    // We need to get the effective area to mask.
    SVGRenderSupport::applyResourceEffectsToRect(renderer, decoratedBounds);

    // Ignore 2D rotation, as it doesn't affect the size of the mask.
    FloatSize scale(absoluteTransform.xScale(), absoluteTransform.yScale());

    // Determine scale factor for the mask. The size of intermediate ImageBuffers shouldn't be bigger than kMaxFilterSize.
    ImageBuffer::sizeNeedsClamping(decoratedBounds.size(), scale);

    if (!maskerData->maskImage && !decoratedBounds.isEmpty()) {
        auto maskColorSpace = DestinationColorSpace::SRGB();
        auto drawColorSpace = DestinationColorSpace::SRGB();

        if (style().colorInterpolation() == ColorInterpolation::LinearRGB) {
#if USE(CG) || USE(SKIA)
            maskColorSpace = DestinationColorSpace::LinearSRGB();
#endif
            drawColorSpace = DestinationColorSpace::LinearSRGB();
        }
        // FIXME (149470): This image buffer should not be unconditionally unaccelerated. Making it match the context breaks alpha masking, though.
        maskerData->maskImage = context->createScaledImageBuffer(decoratedBounds, scale, maskColorSpace, RenderingMode::Unaccelerated);
        if (!maskerData->maskImage)
            return { };

        if (!drawContentIntoMaskImage(maskerData, drawColorSpace, &renderer))
            maskerData->maskImage = nullptr;
    }

    if (!maskerData->maskImage)
        return { };

    SVGRenderingContext::clipToImageBuffer(*context, decoratedBounds, scale, maskerData->maskImage, missingMaskerData);
    return { ApplyResult::ResourceApplied };
}

bool LegacyRenderSVGResourceMasker::drawContentIntoMaskImage(MaskerData* maskerData, const DestinationColorSpace& colorSpace, RenderObject* object)
{
    RefPtr maskImage = maskerData->maskImage.get();
    auto& maskImageContext = maskImage->context();
    auto objectBoundingBox = object->objectBoundingBox();

    if (!drawContentIntoContext(maskImageContext, objectBoundingBox))
        return false;

#if !USE(CG) && !USE(SKIA)
    maskImage->transformToColorSpace(colorSpace);
#else
    UNUSED_PARAM(colorSpace);
#endif

    // Create the luminance mask.
    if (style().maskType() == MaskType::Luminance)
        maskImage->convertToLuminanceMask();

    return true;
}

bool LegacyRenderSVGResourceMasker::drawContentIntoContext(GraphicsContext& context, const FloatRect& objectBoundingBox)
{
    // Eventually adjust the mask image context according to the target objectBoundingBox.
    AffineTransform maskContentTransformation;

    Ref maskElement = this->maskElement();
    if (maskElement->maskContentUnits() == SVGUnitTypes::SVG_UNIT_TYPE_OBJECTBOUNDINGBOX) {
        maskContentTransformation.translate(objectBoundingBox.location());
        maskContentTransformation.scale(objectBoundingBox.size());
        context.concatCTM(maskContentTransformation);
    }

    // Draw the content into the ImageBuffer.
    for (Ref child : childrenOfType<SVGElement>(maskElement)) {
        CheckedPtr renderer = child->renderer();
        if (!renderer)
            continue;
        if (renderer->needsLayout())
            return false;
        const CheckedRef style = renderer->style();
        if (style->display() == Style::DisplayType::None)
            continue;
        SVGRenderingContext::renderSubtreeToContext(context, *renderer, maskContentTransformation);
    }

    return true;
}

bool LegacyRenderSVGResourceMasker::drawContentIntoContext(GraphicsContext& context, const FloatRect& destinationRect, const FloatRect& sourceRect, ImagePaintingOptions options)
{
    GraphicsContextStateSaver stateSaver(context);

    context.translate(destinationRect.location());

    if (destinationRect.size() != sourceRect.size())
        context.scale(destinationRect.size() / sourceRect.size());

    context.translate(-sourceRect.location());

    FloatRect objectBoundingBox { { }, destinationRect.size() };
    Ref maskElement = this->maskElement();
    auto maskRegion = SVGLengthContext::resolveRectangle(maskElement.get(), maskElement->maskUnits(), objectBoundingBox);

    // The content is one picture: it is combined with what is there as a whole, not shape by shape.
    context.setCompositeOperation(options.compositeOperator(), options.blendMode());
    TransparencyLayerScope layerScope(context, 1);
    context.setCompositeOperation(CompositeOperator::SourceOver);

    if (!context.drawLuminanceMask()) {
        context.clip(maskRegion);
        return drawContentIntoContext(context, objectBoundingBox);
    }

    context.setDrawLuminanceMask(false);
    auto visibleRegion = intersection(maskRegion, FloatRect { context.clipBounds() });
    auto ctm = context.getCTM(GraphicsContext::DefinitelyIncludeDeviceScale);
    RefPtr maskImage = context.createScaledImageBuffer(visibleRegion, FloatSize { static_cast<float>(ctm.xScale()), static_cast<float>(ctm.yScale()) }, DestinationColorSpace::SRGB(), RenderingMode::Unaccelerated);
    if (!maskImage)
        return true;
    if (!drawContentIntoContext(maskImage->context(), objectBoundingBox))
        return false;
    maskImage->convertToLuminanceMask();
    context.drawImageBuffer(*maskImage, visibleRegion);
    return true;
}

} // namespace WebCore
