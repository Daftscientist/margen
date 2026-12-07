// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "RenderSVGDOMUpdates.h"

#include "ContainerNodeInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGPath.h"
#include "LegacyRenderSVGResource.h"
#include "LegacyRenderSVGResourceFilterPrimitive.h"
#include "LegacyRenderSVGShape.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "RenderElement.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderImageResource.h"
#include "RenderLayer.h"
#include "RenderLayerInlines.h"
#include "RenderAncestorIterator.h"
#include "RenderLayerModelObject.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderObjectInlines.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGImage.h"
#include "RenderSVGPath.h"
#include "SVGTransformComputation.h"
#include "RenderSVGResourceFilter.h"
#include "RenderSVGResourceFilterPrimitive.h"
#include "RenderSVGResourceMarker.h"
#include "RenderSVGResourceMasker.h"
#include "RenderSVGResourcePattern.h"
#include "RenderSVGShape.h"
#include "RenderSVGText.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleTransformResolver.h"
#include "SVGRenderingContext.h"
#include "TransformOperationData.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSVGDOMUpdates);

// G3 SV2 (design D3/C4b): the SVG element -> renderer notifications that carry no arguments and no outcome. Each case is the
// body that the element ran on its own renderer, guard included, before it lost the renderer includes.
bool dispatchSVGElementStateDidChange(RenderElement& renderer, ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::SVGRepaintClientsOfReferencedResources:
        renderer.repaintClientsOfReferencedSVGResources();
        return true;
    case ElementRendererUpdate::SVGInvalidateMarker:
        if (CheckedPtr markerRenderer = dynamicDowncast<RenderSVGResourceMarker>(renderer))
            markerRenderer->invalidateMarker();
        return true;
    case ElementRendererUpdate::SVGInvalidateFilter:
        if (CheckedPtr filterRenderer = dynamicDowncast<RenderSVGResourceFilter>(renderer))
            filterRenderer->invalidateFilter();
        return true;
    case ElementRendererUpdate::SVGInvalidatePattern:
        if (CheckedPtr patternRenderer = dynamicDowncast<RenderSVGResourcePattern>(renderer))
            patternRenderer->invalidatePattern();
        return true;
    case ElementRendererUpdate::SVGDirtyVisibleContentStatus:
        if (auto* svgRenderer = dynamicDowncast<RenderLayerModelObject>(renderer); svgRenderer && lineageOfType<RenderSVGHiddenContainer>(*svgRenderer).first()) {
            if (auto* layer = svgRenderer->layer())
                layer->dirtyVisibleContentStatus();
        }
        return true;
    case ElementRendererUpdate::SVGInvalidateResourceImageBuffers:
        if (CheckedPtr svgRenderer = dynamicDowncast<RenderLayerModelObject>(renderer)) {
            CheckedPtr layer = svgRenderer->enclosingLayer();
            if (!layer)
                return true;
            if (CheckedPtr container = layer->enclosingHiddenOrResourceContainerForSVG()) {
                if (auto* maskRenderer = dynamicDowncast<RenderSVGResourceMasker>(container.get()))
                    maskRenderer->invalidateMask();
                if (auto* patternRenderer = dynamicDowncast<RenderSVGResourcePattern>(container.get()))
                    patternRenderer->invalidatePattern(RenderSVGResourcePattern::SuppressRepaint::Yes);
            }
        }
        return true;
    case ElementRendererUpdate::SVGMarkFilterEffectForRebuild:
        if (auto* filterPrimitiveRenderer = dynamicDowncast<RenderSVGResourceFilterPrimitive>(renderer)) {
            filterPrimitiveRenderer->markFilterEffectForRebuild();
            return true;
        }
        if (auto* filterPrimitiveRenderer = dynamicDowncast<LegacyRenderSVGResourceFilterPrimitive>(renderer)) {
            filterPrimitiveRenderer->markFilterEffectForRebuild();
            return true;
        }
        ASSERT_NOT_REACHED();
        return true;
    case ElementRendererUpdate::SVGMarkForLayoutAndParentResourceInvalidation:
        LegacyRenderSVGResource::markForLayoutAndParentResourceInvalidation(renderer);
        return true;
    case ElementRendererUpdate::SVGTextPositioningValuesChanged:
        if (auto* textAncestor = RenderSVGText::locateRenderSVGTextAncestor(renderer))
            textAncestor->setNeedsPositioningValuesUpdate();
        return true;
    default:
        return false;
    }
}

RenderSVGDOMUpdates& RenderSVGDOMUpdates::singleton()
{
    static NeverDestroyed<RenderSVGDOMUpdates> updates;
    return updates;
}

bool RenderSVGDOMUpdates::invalidateMaskResource(Element& element)
{
    if (CheckedPtr maskRenderer = dynamicDowncast<RenderSVGResourceMasker>(element.renderer())) {
        maskRenderer->invalidateMask();
        maskRenderer->repaintClientsOfReferencedSVGResources();
        return true;
    }
    return false;
}

bool RenderSVGDOMUpdates::markFilterEffectForRepaint(Element& element, FilterEffect* effect)
{
    CheckedPtr renderer = element.renderer();
    if (auto* filterPrimitiveRenderer = dynamicDowncast<RenderSVGResourceFilterPrimitive>(renderer.get())) {
        filterPrimitiveRenderer->markFilterEffectForRepaint(effect);
        return true;
    }

    if (auto* filterPrimitiveRenderer = dynamicDowncast<LegacyRenderSVGResourceFilterPrimitive>(renderer.get())) {
        filterPrimitiveRenderer->markFilterEffectForRepaint(effect);
        return true;
    }

    return false;
}

void RenderSVGDOMUpdates::setImageResourceCachedImage(Element& element, const Function<RefPtr<CachedImage>()>& cachedImage)
{
    if (CheckedPtr image = dynamicDowncast<RenderSVGImage>(element.renderer()); image && !image->imageResource().cachedImage()) {
        image->imageResource().setCachedImage(cachedImage());
        return;
    }

    if (CheckedPtr image = dynamicDowncast<LegacyRenderSVGImage>(element.renderer()); image && !image->imageResource().cachedImage()) {
        image->imageResource().setCachedImage(cachedImage());
        return;
    }
}

DOMSVGRenderLayer::ImageViewportChange RenderSVGDOMUpdates::imageViewportAttributeChanged(Element& element)
{
    if (is<RenderSVGImage>(element.renderer()))
        return ImageViewportChange::UpdateRenderer;

    if (CheckedPtr image = dynamicDowncast<LegacyRenderSVGImage>(element.renderer())) {
        if (!image->updateImageViewport())
            return ImageViewportChange::Unchanged;
        return ImageViewportChange::UpdateRenderer;
    }

    return ImageViewportChange::NotAnImage;
}

std::optional<float> RenderSVGDOMUpdates::shapeTotalLength(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return std::nullopt;

    if (CheckedPtr renderSVGShape = dynamicDowncast<LegacyRenderSVGShape>(*renderer))
        return renderSVGShape->getTotalLength();

    if (CheckedPtr renderSVGShape = dynamicDowncast<RenderSVGShape>(*renderer))
        return renderSVGShape->getTotalLength();

    ASSERT_NOT_REACHED();
    return std::nullopt;
}

std::optional<FloatPoint> RenderSVGDOMUpdates::shapePointAtLength(const Element& element, float distance)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return std::nullopt;

    if (CheckedPtr renderSVGShape = dynamicDowncast<LegacyRenderSVGShape>(*renderer))
        return renderSVGShape->getPointAtLength(distance);

    if (CheckedPtr renderSVGShape = dynamicDowncast<RenderSVGShape>(*renderer))
        return renderSVGShape->getPointAtLength(distance);

    ASSERT_NOT_REACHED();
    return std::nullopt;
}

std::optional<bool> RenderSVGDOMUpdates::shapeIsPointInFill(const Element& element, const FloatPoint& point)
{
    auto* renderer = element.renderer();
    if (!renderer)
        return std::nullopt;

    if (CheckedPtr renderSVGShape = dynamicDowncast<LegacyRenderSVGShape>(renderer))
        return renderSVGShape->isPointInFill(point);

    if (CheckedPtr renderSVGShape = dynamicDowncast<RenderSVGShape>(renderer))
        return renderSVGShape->isPointInFill(point);

    ASSERT_NOT_REACHED();
    return std::nullopt;
}

std::optional<bool> RenderSVGDOMUpdates::shapeIsPointInStroke(const Element& element, const FloatPoint& point)
{
    auto* renderer = element.renderer();
    if (!renderer)
        return std::nullopt;

    if (CheckedPtr renderSVGShape = dynamicDowncast<LegacyRenderSVGShape>(renderer))
        return renderSVGShape->isPointInStroke(point);

    if (CheckedPtr renderSVGShape = dynamicDowncast<RenderSVGShape>(renderer))
        return renderSVGShape->isPointInStroke(point);

    ASSERT_NOT_REACHED();
    return std::nullopt;
}

FloatRect RenderSVGDOMUpdates::objectBoundingBox(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer || renderer->isRenderSVGHiddenContainer() || renderer->objectBoundingBoxIsEmpty())
        return { };
    return renderer->objectBoundingBox();
}

FloatRect RenderSVGDOMUpdates::pathBoundingBox(const Element& element)
{
    if (CheckedPtr path = dynamicDowncast<RenderSVGPath>(element.renderer()); path && path->hasPath())
        return path->path().boundingRect();
    if (CheckedPtr path = dynamicDowncast<LegacyRenderSVGPath>(element.renderer()); path && path->hasPath())
        return path->path().boundingRect();
    return { };
}

std::optional<AffineTransform> RenderSVGDOMUpdates::layerBasedCTM(const Element& element, const Element* stopAt, bool screenScope)
{
    CheckedPtr renderer = dynamicDowncast<RenderLayerModelObject>(element.renderer());
    if (!renderer)
        return std::nullopt;
    auto trackingMode = screenScope ? TransformState::TrackSVGScreenCTMMatrix : TransformState::TrackSVGCTMMatrix;
    CheckedPtr stopAtRenderer = dynamicDowncast<RenderLayerModelObject>(stopAt ? stopAt->renderer() : nullptr);
    return SVGTransformComputation(*renderer).computeAccumulatedTransform(stopAtRenderer.get(), trackingMode);
}

bool RenderSVGDOMUpdates::isHiddenContainer(const Element& element)
{
    auto* renderer = element.renderer();
    return renderer && (renderer->isRenderSVGHiddenContainer() || renderer->isLegacyRenderSVGHiddenContainer());
}

bool RenderSVGDOMUpdates::isFilterPrimitive(const Element& element)
{
    auto* renderer = element.renderer();
    return renderer && renderer->isRenderOrLegacyRenderSVGResourceFilterPrimitive();
}

void RenderSVGDOMUpdates::setNeedsShapeUpdate(Element& element)
{
    if (auto* path = dynamicDowncast<RenderSVGPath>(element.renderer()))
        path->setNeedsShapeUpdate();
    if (auto* path = dynamicDowncast<LegacyRenderSVGPath>(element.renderer()))
        path->setNeedsShapeUpdate();
}

void RenderSVGDOMUpdates::setNeedsTransformUpdate(Element& element)
{
    if (CheckedPtr renderer = element.renderer())
        renderer->setNeedsTransformUpdate();
}

DOMSVGRenderLayer::CSSTransformInfo RenderSVGDOMUpdates::cssTransformInfo(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    CheckedPtr style = renderer ? &renderer->style() : nullptr;
    CSSTransformInfo info;
    info.hasStyle = !!style;
    info.hasSpecifiedTransform = style && (!style->transform().isNone() || !style->offsetPath().isNone());
    info.hasTranslateScaleOrRotate = style && (!style->translate().isNone() || !style->scale().isNone() || !style->rotate().isNone());
    return info;
}

AffineTransform RenderSVGDOMUpdates::cssTransform(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    // Note: objectBoundingBox is an emptyRect for elements like pattern or clipPath.
    // See the "Object bounding box units" section of http://dev.w3.org/csswg/css3-transforms/
    auto transform = Style::TransformResolver::computeTransform(renderer->style(), TransformOperationData(renderer->transformReferenceBoxRect(), renderer.get()));

    // Flatten any 3D transform.
    return transform.toAffineTransform();
}

FloatPoint RenderSVGDOMUpdates::cssTransformOrigin(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    return Style::TransformResolver::computeTransformOrigin(renderer->style(), renderer->transformReferenceBoxRect()).xy();
}

void RenderSVGDOMUpdates::renderElementToImageBuffer(Element& target, const GraphicsContext& destinationContext, const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>& completion)
{
    CheckedPtr renderer = target.renderer();
    if (!renderer)
        return;

    auto absoluteTransform = SVGRenderingContext::calculateTransformationToOutermostCoordinateSystem(*renderer);
    if (!absoluteTransform.isInvertible())
        return;

    // Ignore 2D rotation, as it doesn't affect the image size.
    FloatSize scale(absoluteTransform.xScale(), absoluteTransform.yScale());
    auto imageRect = renderer->repaintRectInLocalCoordinates();

    RefPtr imageBuffer = destinationContext.createScaledImageBuffer(imageRect, scale);
    if (!imageBuffer)
        return;

    auto& context = imageBuffer->context();
    SVGRenderingContext::renderSubtreeToContext(context, *renderer, AffineTransform());

    completion(WTF::move(imageBuffer), imageRect);
}

} // namespace WebCore
