// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderAnimationServices.h"

#include "BlendingKeyframes.h"
#include "ContainerNodeInlines.h"
#include "CSSAnimation.h"
#include "Document.h"
#include "Element.h"
#include "FloatQuad.h"
#include "FrameViewHost.h"
#include "GraphicsLayerAnimation.h"
#include "KeyframeEffect.h"
#include "LegacyRenderSVGModelObject.h"
#include "LocalFrameViewBase.h"
#include "NodeRendererInlines.h"
#include "RenderBlock.h"
#include "RenderBox.h"
#include "RenderBoxModelObject.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderSVGModelObject.h"
#include "RenderView.h"
#include "ScrollingConstraints.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleRenderValueOverloads.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"
#include "WebAnimation.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

bool RenderAnimationServices::hasBox(const Styleable& target) const
{
    return StyleableRenderAdapter::renderer(target);
}

bool RenderAnimationServices::isBeingRendered(const Styleable& target) const
{
    return hasBox(target);
}

const Style::ComputedStyle* RenderAnimationServices::boxStyle(const Styleable& target) const
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target))
        return &renderer->style();
    return nullptr;
}

std::optional<LayoutSize> RenderAnimationServices::borderBoxSize(const Styleable& target) const
{
    if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(StyleableRenderAdapter::renderer(target)))
        return renderBox->borderBoxSize();
    return std::nullopt;
}

std::optional<TransformOperationData> RenderAnimationServices::transformOperationData(const Styleable& target) const
{
    CheckedPtr renderer = StyleableRenderAdapter::renderer(target);
    CheckedPtr box = dynamicDowncast<RenderBox>(renderer.get());
    if (!box)
        return std::nullopt;
    auto rendererBox = snapRectToDevicePixels(box->borderBoxRect(), protect(box->document())->deviceScaleFactor());
    return Style::transformOperationData(rendererBox, renderer.get());
}

bool RenderAnimationServices::isSkippedContent(const Element& element) const
{
    CheckedPtr renderer = element.renderer();
    return renderer && renderer->isSkippedContent();
}

bool RenderAnimationServices::hasBackdropBox(const Element& element) const
{
    CheckedPtr renderer = element.renderer();
    return renderer && renderer->pseudoElementRenderer(PseudoElementType::Backdrop).get();
}

bool RenderAnimationServices::isAncestorContainerOfAnchors(const Styleable& target) const
{
    CheckedPtr<const RenderObject> targetRenderer = StyleableRenderAdapter::renderer(target);
    if (!targetRenderer)
        return false;

    // FIXME: could optimize this loop?
    CheckedRef view = targetRenderer->view();
    for (CheckedRef anchor : view->anchors()) {
        if (targetRenderer->isAncestorContainerOfRenderer(anchor))
            return true;
    }
    return false;
}

bool RenderAnimationServices::forceLayout(const Styleable& target)
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target); !renderer || !renderer->parent())
        return false;

    RefPtr frameView = target.element.document().frameView();
    if (!frameView)
        return false;

    frameView->host().forceLayout();
    return true;
}

void RenderAnimationServices::transformAnimationDidFinish(const Styleable& target)
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target)) {
        if (CheckedPtr scrollContainer = renderer->enclosingScrollableContainer()) {
            CheckedPtr layer = scrollContainer->layer();
            CheckedPtr scrollableArea = layer ? layer->scrollableArea() : nullptr;
            if (scrollableArea && !scrollableArea->scrollOffset().isZero())
                renderer->setNeedsLayoutForOverflowChange();
        }
    }
}

bool RenderAnimationServices::isComposited(const Styleable& target) const
{
    CheckedPtr renderer = StyleableRenderAdapter::renderer(target);
    return renderer && renderer->isComposited();
}

// The GraphicsLayerAnimation that runs a keyframe effect on a compositing layer.
static Ref<const GraphicsLayerAnimation> backingAnimationForCompositedRenderer(KeyframeEffect& effect)
{
    Ref effectAnimation = *effect.animation();

    // FIXME: The iterationStart and endDelay AnimationEffectTiming properties do not have
    // corresponding GraphicsLayerAnimation properties.
    auto animation = GraphicsLayerAnimation::create();
    animation->setDuration(effect.iterationDuration().time()->seconds());
    animation->setDelay(effect.delay().time()->seconds());
    animation->setIterationCount(effect.iterations());
    animation->setTimingFunction(protect(effect.timingFunction())->clone());
    animation->setPlaybackRate(effectAnimation->playbackRate());
    animation->setCompositeOperation(effect.composite());

    switch (effect.fill()) {
    case FillMode::None:
    case FillMode::Auto:
        animation->setFillMode(GraphicsLayerAnimation::FillMode::None);
        break;
    case FillMode::Backwards:
        animation->setFillMode(GraphicsLayerAnimation::FillMode::Backwards);
        break;
    case FillMode::Forwards:
        animation->setFillMode(GraphicsLayerAnimation::FillMode::Forwards);
        break;
    case FillMode::Both:
        animation->setFillMode(GraphicsLayerAnimation::FillMode::Both);
        break;
    }

    switch (effect.direction()) {
    case PlaybackDirection::Normal:
        animation->setDirection(GraphicsLayerAnimation::Direction::Normal);
        break;
    case PlaybackDirection::Alternate:
        animation->setDirection(GraphicsLayerAnimation::Direction::Alternate);
        break;
    case PlaybackDirection::Reverse:
        animation->setDirection(GraphicsLayerAnimation::Direction::Reverse);
        break;
    case PlaybackDirection::AlternateReverse:
        animation->setDirection(GraphicsLayerAnimation::Direction::AlternateReverse);
        break;
    }

    // In the case of CSS Animations, we must set the default timing function for keyframes to match
    // the current value set for animation-timing-function on the target element which affects only
    // keyframes and not the animation-wide timing.
    if (RefPtr cssAnimation = dynamicDowncast<CSSAnimation>(effectAnimation))
        animation->setDefaultTimingFunctionForKeyframes(cssAnimation->backingStyleAnimation().timingFunction().value.ptr());

    return animation;
}

bool RenderAnimationServices::startAcceleratedAnimation(const Styleable& target, double timeOffset, KeyframeEffect& effect, const BlendingKeyframes& keyframes)
{
    CheckedPtr renderer = StyleableRenderAdapter::renderer(target);
    return renderer && renderer->startAnimation(timeOffset, backingAnimationForCompositedRenderer(effect), keyframes);
}

void RenderAnimationServices::pauseAcceleratedAnimation(const Styleable& target, double timeOffset, const BlendingKeyframes& keyframes)
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target))
        renderer->animationPaused(timeOffset, keyframes);
}

void RenderAnimationServices::endAcceleratedAnimation(const Styleable& target, const BlendingKeyframes& keyframes)
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target))
        renderer->animationFinished(keyframes);
}

void RenderAnimationServices::transformRelatedPropertyDidChange(const Styleable& target)
{
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target))
        renderer->transformRelatedPropertyDidChange();
}

RefPtr<Element> RenderAnimationServices::nearestScrollContainer(const Styleable& target) const
{
    // https://drafts.csswg.org/scroll-animations-1/#dom-scrolltimeline-source
    // The nearest ancestor box that establishes a scroll container.
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(target)) {
        if (CheckedPtr scrollContainer = renderer->enclosingScrollableContainer())
            return scrollContainer->element();
    }
    return nullptr;
}

// The scrollable area of a scroll timeline's source: the view's for the document's scrolling element, otherwise the
// one of the source box's layer.
static ScrollableArea* scrollableAreaForSourceRenderer(const RenderElement* renderer, Document& document)
{
    CheckedPtr renderBox = dynamicDowncast<RenderBox>(renderer);
    if (!renderBox)
        return nullptr;

    if (renderer->element() == Ref { document }->scrollingElement())
        return document.frameView();

    return renderBox->hasLayer() ? renderBox->layer()->scrollableArea() : nullptr;
}

std::optional<AnimationScrollOffsets> RenderAnimationServices::scrollOffsets(const Element& source) const
{
    CheckedPtr scrollableArea = scrollableAreaForSourceRenderer(source.renderer(), protect(source.document()));
    if (!scrollableArea)
        return std::nullopt;
    return AnimationScrollOffsets { scrollableArea->scrollOffset(), scrollableArea->maximumScrollOffset() };
}

std::optional<ViewTimelineSubjectGeometry> RenderAnimationServices::viewTimelineSubjectGeometry(const Styleable& subject, bool isVertical) const
{
    CheckedPtr subjectRenderer = StyleableRenderAdapter::renderer(subject);
    if (!subjectRenderer)
        return std::nullopt;

    CheckedPtr<const RenderBox> sourceRenderer = subjectRenderer->enclosingScrollableContainer();
    CheckedPtr sourceScrollableArea = scrollableAreaForSourceRenderer(sourceRenderer.get(), protect(subject.element.document()));
    if (!sourceScrollableArea)
        return std::nullopt;

    ViewTimelineSubjectGeometry geometry;
    geometry.scrollOffset = isVertical ? sourceScrollableArea->scrollOffset().y() : sourceScrollableArea->scrollOffset().x();
    geometry.maximumScrollOffset = isVertical ? sourceScrollableArea->maximumScrollOffset().y() : sourceScrollableArea->maximumScrollOffset().x();
    geometry.scrollContainerSize = isVertical ? sourceScrollableArea->visibleHeight() : sourceScrollableArea->visibleWidth();
    geometry.scrollContainerStyle = &sourceRenderer->style();

    // For subscrollers we need to ajust the point fed into localToContainerPoint as
    // the returned value can be outside of the scroller.
    auto pointForLocalToContainer = is<RenderLayerScrollableArea>(*sourceScrollableArea) ? FloatPoint { sourceScrollableArea->scrollOffset() } : FloatPoint { };

    // https://drafts.csswg.org/scroll-animations-1/#view-timelines-ranges
    // Transforms and sticky position offsets are ignored, but relative and absolute positioning are accounted for.
    OptionSet<MapCoordinatesMode> options { MapCoordinatesMode::IgnoreStickyOffsets };
    auto subjectOffsetFromSource = subjectRenderer->localToContainerPoint(pointForLocalToContainer, sourceRenderer.get(), options);
    geometry.subjectOffset = isVertical ? subjectOffsetFromSource.y() : subjectOffsetFromSource.x();

    // Ensure borders are subtracted.
    auto scrollerPaddingBoxOrigin = sourceRenderer->paddingBoxRect().location();
    geometry.subjectOffset -= isVertical ? scrollerPaddingBoxOrigin.y() : scrollerPaddingBoxOrigin.x();

    auto subjectBounds = [&] -> FloatSize {
        // For an SVG subject, map its local box through the SVG transform chain so the size stays
        // consistent with the (already transform-aware) offset, e.g. a rotated <foreignObject>.
        auto svgLocalBounds = [&]() -> std::optional<FloatRect> {
            if (auto* subjectRenderSVGModelObject = dynamicDowncast<RenderSVGModelObject>(subjectRenderer.get()))
                return subjectRenderSVGModelObject->borderBoxRectEquivalent();
            if (subjectRenderer->isRenderOrLegacyRenderSVGForeignObject() || is<LegacyRenderSVGModelObject>(subjectRenderer.get()))
                return subjectRenderer->objectBoundingBox();
            return std::nullopt;
        }();
        if (svgLocalBounds)
            return subjectRenderer->localToContainerQuad(FloatQuad { *svgLocalBounds }, sourceRenderer.get(), options).boundingBox().size();
        if (CheckedPtr subjectRenderBoxModelObject = dynamicDowncast<RenderBoxModelObject>(subjectRenderer.get()))
            return subjectRenderBoxModelObject->borderBoundingBox().size();
        return { };
    }();
    geometry.subjectSize = isVertical ? subjectBounds.height() : subjectBounds.width();

    // The nearest sticky positioned box from the subject up to the scroll container.
    CheckedPtr<const RenderElement> stickyContainer = [&]() -> const RenderElement* {
        for (CheckedPtr<const RenderElement> renderer = subjectRenderer.get(); renderer && renderer.get() != sourceRenderer.get(); renderer = renderer->containingBlock()) {
            if (renderer->isStickilyPositioned())
                return renderer.get();
        }
        return nullptr;
    }();
    if (CheckedPtr stickyBox = dynamicDowncast<RenderBoxModelObject>(stickyContainer.get())) {
        FloatRect constrainingRect = stickyBox->constrainingRectForStickyPosition();
        StickyPositionViewportConstraints constraints;
        stickyBox->computeStickyPositionConstraints(constraints, constrainingRect);
        geometry.stickyConstraints = AnimationStickyConstraints {
            .anchorsTop = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeTop),
            .anchorsBottom = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeBottom),
            .anchorsLeft = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeLeft),
            .anchorsRight = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeRight),
            .containingBlockRect = constraints.containingBlockRect(),
            .stickyBoxRect = constraints.stickyBoxRect(),
            .topOffset = constraints.topOffset(),
            .bottomOffset = constraints.bottomOffset(),
            .leftOffset = constraints.leftOffset(),
            .rightOffset = constraints.rightOffset(),
        };
    }

    return geometry;
}

void registerRenderAnimationServices()
{
    static NeverDestroyed<RenderAnimationServices> services;
    setAnimationRenderServices(services.get());
}

} // namespace WebCore
