// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StyleRenderValueOverloads.h"
#include "RenderSVGDOMUpdates.h"

#include "Path.h"
#include "SVGElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGFilterEffectBuilder.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "SVGPathFromElement.h"

#include "ContainerNodeInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGPath.h"
#include "LegacyRenderSVGResource.h"
#include "LegacyRenderSVGResourceContainer.h"
#include "LegacyRenderSVGResourceFilterPrimitive.h"
#include "LegacyRenderSVGRoot.h"
#include "LegacyRenderSVGShape.h"
#include "LegacyRenderSVGTransformableContainer.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderSVGRoot.h"
#include "RenderSVGTransformableContainer.h"
#include "RenderSVGViewportContainer.h"
#include "RenderView.h"
#include "SVGRendererUpdateType.h"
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
#include "RenderSVGResourceContainer.h"
#include "RenderSVGResourceFilterPrimitive.h"
#include "RenderSVGResourceMarker.h"
#include "RenderSVGResourceMasker.h"
#include "RenderSVGResourcePattern.h"
#include "RenderSVGShape.h"
#include "RenderSVGText.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleTransformResolver.h"
#include "Settings.h"
#include "SVGClipPathElement.h"
#include "SVGGraphicsElement.h"
#include "SVGMaskElement.h"
#include "SVGTextPositioningElement.h"
#include "SVGUseElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGNames.h"
#include "RenderSVGInline.h"
#include "SVGRenderingContext.h"
#include "TransformOperationData.h"
#include "TransformState.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSVGDOMUpdates);

// G3 SV2 (design D3/C4b): the SVG element -> renderer notifications that carry no arguments and no outcome. Each case is the
// body that the element ran on its own renderer, guard included, before it lost the renderer includes.
bool dispatchSVGElementStateDidChange(RenderElement& renderer, ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::SVGResourceContainerIdChanged:
        if (CheckedPtr container = dynamicDowncast<LegacyRenderSVGResourceContainer>(renderer))
            container->idChanged();
        else if (CheckedPtr container = dynamicDowncast<RenderSVGResourceContainer>(renderer))
            container->idChanged();
        return true;
    case ElementRendererUpdate::SVGMarkAllClientsForRepaint:
        // SVGElement::buildPendingResourcesIfNeeded delivers this to the client's renderer.
        // The original walk excludes the client itself and visits only legacy resource ancestors,
        // including when LBSE is enabled (where that walk is empty).
        for (CheckedRef ancestor : ancestorsOfType<LegacyRenderSVGResourceContainer>(renderer))
            ancestor->markAllClientsForRepaint();
        return true;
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
        // Original SVG attribute callers send this notification only to the legacy engine.
        if (!renderer.document().settings().layerBasedSVGEngineEnabled())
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

bool RenderSVGDOMUpdates::markFilterEffectForRepaint(Element& element, RenderingResource* effectHandle)
{
    auto* effect = SVGFilterEffectBuilder::filterEffect(effectHandle);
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

RefPtr<RenderingResource> RenderSVGDOMUpdates::createFilterEffect(Element& primitive, const Vector<Ref<FilterEffect>>& inputs, const GraphicsContext& destination)
{
    return SVGFilterEffectBuilder::createFilterEffect(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), inputs, destination);
}

bool RenderSVGDOMUpdates::setFilterEffectAttribute(Element& primitive, RenderingResource& effect, const QualifiedName& attribute)
{
    return SVGFilterEffectBuilder::setFilterEffectAttribute(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), *SVGFilterEffectBuilder::filterEffect(&effect), attribute);
}

bool RenderSVGDOMUpdates::setFilterEffectAttributeFromChild(Element& primitive, RenderingResource& effect, const Element& child, const QualifiedName& attribute)
{
    return SVGFilterEffectBuilder::setFilterEffectAttributeFromChild(downcast<SVGFilterPrimitiveStandardAttributes>(primitive), *SVGFilterEffectBuilder::filterEffect(&effect), child, attribute);
}

bool RenderSVGDOMUpdates::filterEffectTaintsOrigin(const RenderingResource& effect)
{
    return SVGFilterEffectBuilder::filterEffect(&const_cast<RenderingResource&>(effect))->taintsOrigin();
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

void RenderSVGDOMUpdates::transformAttributeChanged(Element& element)
{
    auto& svgElement = downcast<SVGGraphicsElement>(element);
    if (svgElement.document().settings().layerBasedSVGEngineEnabled()) {
        svgElement.updateSVGRendererForElementChange(SVGRendererUpdateType::TransformAttributeOnly);
        return;
    }
    if (CheckedPtr renderer = svgElement.renderer()) {
        renderer->setNeedsTransformUpdate();
        svgElement.updateSVGRendererForElementChange();
    }
}

Path RenderSVGDOMUpdates::styledShapePath(const Element& element)
{
    auto* svgElement = dynamicDowncast<SVGElement>(element);
    return svgElement ? pathFromStyledShapeElement(*svgElement) : Path { };
}

FloatSize RenderSVGDOMUpdates::useContainerTranslation(const Element& element)
{
    if (element.document().settings().layerBasedSVGEngineEnabled()) {
        auto* transformableContainer = dynamicDowncast<RenderSVGTransformableContainer>(element.renderer());
        ASSERT(transformableContainer);
        return transformableContainer->additionalContainerTranslation();
    }

    auto* transformableContainer = dynamicDowncast<LegacyRenderSVGTransformableContainer>(element.renderer());
    ASSERT(transformableContainer && transformableContainer->isObjectBoundingBoxValid());
    return transformableContainer->additionalTranslation();
}

// MARK: SVGSVGElement (the bodies moved unchanged out of svg/SVGSVGElement.cpp).

static bool isEmbeddedThroughFrameContainingSVGDocument(const RenderElement& renderer)
{
    if (CheckedPtr svgRoot = dynamicDowncast<LegacyRenderSVGRoot>(renderer))
        return svgRoot->isEmbeddedThroughFrameContainingSVGDocument();

    if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(renderer))
        return svgRoot->isEmbeddedThroughFrameContainingSVGDocument();

    return false;
}

void RenderSVGDOMUpdates::svgRootUpdate(Element& element, RootUpdate update)
{
    switch (update) {
    case RootUpdate::LayerBasedViewportTransformFlags:
        if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(element.renderer())) {
            ASSERT(svgRoot->viewportContainer());
            protect(svgRoot->viewportContainer())->updateHasSVGTransformFlags();
        }
        return;
    case RootUpdate::LayerBasedViewBox:
        if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(element.renderer())) {
            ASSERT(svgRoot->viewportContainer());
            protect(svgRoot->viewportContainer())->updateHasSVGTransformFlags();
            svgRoot->setNeedsLayoutIfNeededAfterIntrinsicSizeChange();
        } else if (CheckedPtr viewportContainer = dynamicDowncast<RenderSVGViewportContainer>(element.renderer()))
            viewportContainer->updateHasSVGTransformFlags();
        return;
    case RootUpdate::LegacyViewBox:
        if (CheckedPtr renderer = element.renderer()) {
            renderer->setNeedsTransformUpdate();
            if (CheckedPtr svgRoot = dynamicDowncast<LegacyRenderSVGRoot>(*renderer))
                svgRoot->setNeedsLayoutIfNeededAfterIntrinsicSizeChange();
        }
        return;
    case RootUpdate::EmbeddedSizeAttribute:
        // FIXME: try to get rid of this custom handling of embedded SVG invalidation, maybe through abstraction.
        if (CheckedPtr renderer = element.renderer()) {
            if (isEmbeddedThroughFrameContainingSVGDocument(*renderer)) {
                protect(renderer->view())->setNeedsLayout(MarkingBehavior::MarkOnlyThis);
                if (RefPtr host = element.document().boundHost()) {
                    if (CheckedPtr ownerRenderer = host->ownerRenderer())
                        ownerRenderer->setNeedsLayoutAndInvalidateContentLogicalWidths();
                }
            }
        }
        return;
    case RootUpdate::EmbeddedViewBox:
        // FIXME: try to get rid of this custom handling of embedded SVG invalidation, maybe through abstraction.
        if (CheckedPtr renderer = element.renderer()) {
            if (isEmbeddedThroughFrameContainingSVGDocument(*renderer)) {
                if (RefPtr host = element.document().boundHost()) {
                    if (CheckedPtr ownerRenderer = host->ownerRenderer())
                        ownerRenderer->setNeedsLayoutAndInvalidateContentLogicalWidths();
                }
            }
        }
        return;
    }
}

AffineTransform RenderSVGDOMUpdates::screenScopeTransform(const Element& element, const AffineTransform& viewBoxTransform)
{
    AffineTransform transform;
    if (CheckedPtr renderer = element.renderer()) {
        float pageZoomFactor = 1;

        if (CheckedPtr legacyRenderSVGRoot = dynamicDowncast<LegacyRenderSVGRoot>(*renderer)) {
            // Only undo page zoom (from the RenderView), preserving any CSS 'zoom'
            // contributions on this element or its ancestors in the result to match
            // the rendered transform (bug #96361).
            float effectiveZoom = renderer->style().usedZoom();
            pageZoomFactor = renderer->view().pageZoomFactor();
            float cssZoomScale = effectiveZoom / pageZoomFactor;

            TransformState transformState(TransformState::ApplyTransformDirection, FloatPoint());
            renderer->mapLocalToContainer(nullptr, transformState, { MapCoordinatesMode::UseTransforms, MapCoordinatesMode::ApplyContainerFlip });

            auto accumulatedMatrix = transformState.releaseTrackedTransform();
            AffineTransform cssTransform = accumulatedMatrix->toAffineTransform();

            if (pageZoomFactor != 1) {
                cssTransform.setE(cssTransform.e() / pageZoomFactor);
                cssTransform.setF(cssTransform.f() / pageZoomFactor);
            }

            // The accumulated matrix maps from the border-box origin to the screen.
            // SVG content starts at the content box (after border+padding), so we
            // must include that offset. Convert to CSS pixels (divide by page zoom)
            // before composing. Compose BEFORE scaling a,b,c,d by CSS zoom, so the
            // border+padding offset is not multiplied by the CSS zoom scale.
            FloatSize borderAndPadding(legacyRenderSVGRoot->borderLeft() + legacyRenderSVGRoot->paddingLeft(), legacyRenderSVGRoot->borderTop() + legacyRenderSVGRoot->paddingTop());
            // Border+padding values are in layout units; use reciprocal
            // because FloatSize::scale() only multiplies, not divides.
            borderAndPadding.scale(1.0f / pageZoomFactor);
            cssTransform = cssTransform * AffineTransform::makeTranslation(borderAndPadding);

            // The a, b, c, d components from mapLocalToContainer reflect only CSS
            // transforms, not the CSS 'zoom' property. Scale them by the CSS zoom
            // so the CTM reflects the visual scaling from 'zoom'.
            if (cssZoomScale != 1)
                cssTransform = cssTransform * AffineTransform::makeScale({ cssZoomScale, cssZoomScale });

            transform = cssTransform;
        } else {
            // Non-legacy SVG root (e.g., inner <svg>) — fallback to point mapping.
            FloatPoint location = renderer->localToAbsolute(FloatPoint(), MapCoordinatesMode::UseTransforms);
            transform.translate(location.x() - viewBoxTransform.e(), location.y() - viewBoxTransform.f());
        }

        // Subtract scroll offset in screen space (adjust e/f directly).
        if (RefPtr view = element.document().frameView()) {
            LayoutPoint scrollPosition = view->scrollPosition();
            scrollPosition.scale(1 / pageZoomFactor);
            transform.setE(transform.e() - scrollPosition.x().toDouble());
            transform.setF(transform.f() - scrollPosition.y().toDouble());
        }
    }
    return transform;
}

DOMSVGRenderLayer::RootViewportSize RenderSVGDOMUpdates::rootViewportSizeExcludingZoom(const Element& element)
{
    RootViewportSize result;
    if (!element.renderer())
        return result;

    result.status = RootViewportSize::Status::Measured;
    if (CheckedPtr svgRoot = dynamicDowncast<LegacyRenderSVGRoot>(element.renderer()))
        result.size = svgRoot->contentBoxRect().size() / svgRoot->style().usedZoom();
    else if (auto* svgViewportContainer = dynamicDowncast<LegacyRenderSVGViewportContainer>(element.renderer()))
        result.size = svgViewportContainer->viewport().size();
    else if (auto* svgRoot = dynamicDowncast<RenderSVGRoot>(element.renderer()))
        result.size = svgRoot->contentBoxRect().size() / svgRoot->style().usedZoom();
    else if (auto* svgViewportContainer = dynamicDowncast<RenderSVGViewportContainer>(element.renderer()))
        result.size = svgViewportContainer->viewport().size();
    else {
        ASSERT_NOT_REACHED();
        result.status = RootViewportSize::Status::UnknownRenderer;
    }
    return result;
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
    auto transform = Style::TransformResolver::computeTransform(renderer->style(), Style::transformOperationData(renderer->transformReferenceBoxRect(), renderer.get()));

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

// G3 Z: renderer-only resource algorithms of the clip-path, mask and text positioning elements, free functions of the render layer
// (they were members of the svgdom classes, declared there for the render consumers; the bodies are unchanged).
RefPtr<SVGGraphicsElement> shouldApplyPathClipping(const SVGClipPathElement& clipPath)
{
    // If the current clip-path gets clipped itself, we have to fall back to masking.
    if (clipPath.renderer() && clipPath.renderer()->hasClipPath())
        return nullptr;

    auto rendererRequiresMaskClipping = [](auto& renderer) -> bool {
        // Only shapes or paths are supported for direct clipping. We need to fall back to masking for texts.
        if (is<RenderSVGText>(renderer))
            return true;
        auto& style = renderer.style();
        if (style.display() == Style::DisplayType::None || style.usedVisibility() != Visibility::Visible)
            return false;
        // Current shape in clip-path gets clipped too. Fall back to masking.
        return renderer.hasClipPath();
    };

    RefPtr<SVGGraphicsElement> useGraphicsElement;

    // If clip-path only contains one visible shape or path, we can use path-based clipping. Invisible
    // shapes don't affect the clipping and can be ignored. If clip-path contains more than one
    // visible shape, the additive clipping may not work, caused by the clipRule. EvenOdd
    // as well as NonZero can cause self-clipping of the elements.
    // See also http://www.w3.org/TR/SVG/painting.html#FillRuleProperty
    for (RefPtr childNode = clipPath.firstChild(); childNode; childNode = childNode->nextSibling()) {
        RefPtr graphicsElement = dynamicDowncast<SVGGraphicsElement>(*childNode);
        if (!graphicsElement)
            continue;
        CheckedPtr renderer = graphicsElement->renderer();
        if (!renderer)
            continue;

        // For <use> elements, check visibility of the target element and skip if no visible target.
        if (RefPtr useElement = dynamicDowncast<SVGUseElement>(*graphicsElement)) {
            CheckedPtr clipChildRenderer = useElement->rendererClipChild();
            if (!clipChildRenderer)
                continue;
            if (rendererRequiresMaskClipping(*clipChildRenderer))
                return nullptr;
        } else {
            // For non-<use> elements, check normally.
            if (rendererRequiresMaskClipping(*renderer))
                return nullptr;
        }

        // Fallback to masking, if there is more than one clipping path.
        if (useGraphicsElement)
            return nullptr;

        useGraphicsElement = WTF::move(graphicsElement);
    }

    return useGraphicsElement;
}

FloatRect calculateClipContentRepaintRect(SVGClipPathElement& clipPath, RepaintRectCalculation repaintRectCalculation)
{
    ASSERT(clipPath.renderer());
    auto transformationMatrixFromChild = [&](const RenderLayerModelObject& child) -> std::optional<AffineTransform> {
        if (!clipPath.document().settings().layerBasedSVGEngineEnabled())
            return std::nullopt;

        if (!child.isTransformed())
            return std::nullopt;

        ASSERT(child.isSVGLayerAwareRenderer());
        ASSERT(!child.isRenderSVGRoot());

        auto transform = SVGTransformComputation(child).computeAccumulatedTransform(downcast<RenderLayerModelObject>(clipPath.renderer()), TransformState::TrackSVGCTMMatrix);
        return transform.isIdentity() ? std::nullopt : std::make_optional(WTF::move(transform));
    };

    FloatRect clipContentRepaintRect;
    // This is a rough heuristic to appraise the clip size and doesn't consider clip on clip.
    for (RefPtr childNode = clipPath.firstChild(); childNode; childNode = childNode->nextSibling()) {
        CheckedPtr renderer = dynamicDowncast<RenderElement>(childNode->renderer());
        if (!renderer || !childNode->isSVGElement())
            continue;
        if (!renderer->isRenderSVGShape() && !renderer->isRenderSVGText() && !childNode->hasTagName(SVGNames::useTag))
            continue;
        CheckedRef style = renderer->style();
        // For <use> elements, skip visibility check on the <use> itself, check target instead.
        if (style->display() == Style::DisplayType::None || (style->usedVisibility() != Visibility::Visible && !childNode->hasTagName(SVGNames::useTag)))
            continue;

        // For <use> elements, verify the target is visible and valid
        if (RefPtr useElement = dynamicDowncast<SVGUseElement>(childNode)) {
            if (!useElement->rendererClipChild())
                continue;
        }

        auto r = renderer->repaintRectInLocalCoordinates(repaintRectCalculation);
        if (auto transform = transformationMatrixFromChild(downcast<RenderLayerModelObject>(*renderer)))
            r = transform->mapRect(r);
        clipContentRepaintRect.unite(r);
    }
    return clipContentRepaintRect;
}

FloatRect calculateMaskContentRepaintRect(SVGMaskElement& maskElement, RepaintRectCalculation repaintRectCalculation)
{
    ASSERT(maskElement.renderer());
    auto transformationMatrixFromChild = [&](const RenderLayerModelObject& child) -> std::optional<AffineTransform> {
        if (!maskElement.document().settings().layerBasedSVGEngineEnabled())
            return std::nullopt;

        if (!child.isTransformed())
            return std::nullopt;

        ASSERT(child.isSVGLayerAwareRenderer());
        ASSERT(!child.isRenderSVGRoot());

        auto transform = SVGTransformComputation(child).computeAccumulatedTransform(downcast<RenderLayerModelObject>(maskElement.renderer()), TransformState::TrackSVGCTMMatrix);
        return transform.isIdentity() ? std::nullopt : std::make_optional(WTF::move(transform));
    };
    FloatRect maskRepaintRect;
    for (RefPtr childNode = maskElement.firstChild(); childNode; childNode = childNode->nextSibling()) {
        CheckedPtr renderer = dynamicDowncast<RenderElement>(childNode->renderer());
        if (!renderer || !childNode->isSVGElement())
            continue;
        CheckedRef style = renderer->style();
        if (style->display() == Style::DisplayType::None || style->usedVisibility() != Visibility::Visible)
            continue;
        auto r = renderer->repaintRectInLocalCoordinates(repaintRectCalculation);
        if (auto transform = transformationMatrixFromChild(downcast<RenderLayerModelObject>(*renderer)))
            r = transform->mapRect(r);
        maskRepaintRect.unite(r);
    }
    return maskRepaintRect;
}

RefPtr<SVGTextPositioningElement> textPositioningElementFromRenderer(RenderBoxModelObject& renderer)
{
    if (!is<RenderSVGText>(renderer) && !is<RenderSVGInline>(renderer))
        return nullptr;

    ASSERT(renderer.element());
    RefPtr element = downcast<SVGElement>(renderer.element());
    return dynamicDowncast<SVGTextPositioningElement>(WTF::move(element));
}

} // namespace WebCore
