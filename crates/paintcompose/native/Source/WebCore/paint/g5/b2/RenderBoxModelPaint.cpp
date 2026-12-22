/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 *           (C) 2005, 2006 Samuel Weinig (sam.weinig@gmail.com)
 * Copyright (C) 2005-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2010-2018 Google Inc. All rights reserved.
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
 *
 */

#include "config.h"
#include "RenderBoxModelObject.h"

#include "BitmapImage.h"
#include "Document.h"
#include "GraphicsContext.h"
#include "HTMLImageElement.h"
#include "ImageQualityController.h"
#include "InlineIteratorInlineBox.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include <WebCore/PaintCompositingClient.h>
#include "RenderLayer.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleAnimationCoordinator.h"
#include "StyleableRenderAdapter.h"
#include "TextBoxPainter.h"

#include <WebCore/FrameViewStageClients.h>
#include <WebCore/RenderBoxModelStageClients.h>
#include <wtf/RefCounted.h>

namespace WebCore {
static RenderBoxModelPaintCounters s_counters;
RenderBoxModelPaintCounters renderBoxModelPaintCounters() { return s_counters; }

DecodingMode RenderBoxModelObject::decodingModeForImageDrawImplementation(const Image& image, const PaintInfo& paintInfo) const
{
    // Some document types force synchronous decoding.
    if (document().isImageDocument())
        return DecodingMode::Synchronous;

    // A PaintBehavior may force synchronous decoding.
    if (paintInfo.paintBehavior.contains(PaintBehavior::Snapshotting))
        return DecodingMode::Synchronous;


    auto* bitmapImage = dynamicDowncast<BitmapImage>(image);
    if (!bitmapImage)
        return DecodingMode::Synchronous;

    auto defaultDecodingMode = [&]() -> DecodingMode {
        if (paintInfo.paintBehavior.contains(PaintBehavior::ForceSynchronousImageDecode))
            return DecodingMode::Synchronous;

        // First tile paint.
        if (paintInfo.paintBehavior.contains(PaintBehavior::DefaultAsynchronousImageDecode)) {
            // No image has been painted in this element yet and it should not flicker with previous painting.
            auto observer = bitmapImage->imageObserver();
            bool mayOverlapOtherClients = observer && observer->numberOfClients() > 1 && bitmapImage->currentFrameDecodingOptions().decodingMode() == DecodingMode::Asynchronous;
            if (element() && !element()->hasEverPaintedImages() && !mayOverlapOtherClients)
                return DecodingMode::Asynchronous;
        }

        // FIXME: Calling isVisibleInViewport() is not cheap. Find a way to make this faster.
        return isVisibleInViewport() ? DecodingMode::Synchronous : DecodingMode::Asynchronous;
    };

    if (RefPtr imgElement = dynamicDowncast<HTMLImageElement>(element())) {
        // <img decoding="sync"> forces synchronous decoding.
        if (imgElement->decodingMode() == DecodingMode::Synchronous)
            return DecodingMode::Synchronous;

        // <img decoding="async"> forces asynchronous decoding but make sure this
        // will not cause flickering.
        if (imgElement->decodingMode() == DecodingMode::Asynchronous) {
            if (bitmapImage->isAsyncDecodingEnabledForTesting() || bitmapImage->isAnimated())
                return DecodingMode::Asynchronous;

            // Choose a decodingMode such that the image does not flicker.
            return defaultDecodingMode();
        }
    }

    // isAsyncDecodingEnabledForTesting() forces async image decoding regardless of the size.
    if (bitmapImage->isAsyncDecodingEnabledForTesting())
        return DecodingMode::Asynchronous;

    // Animated image case.
    if (bitmapImage->isAnimated()) {
        if (bitmapImage->isLargeForDecoding() && settings().animatedImageAsyncDecodingEnabled())
            return DecodingMode::Asynchronous;
        return DecodingMode::Synchronous;
    }

    // Large image case.
    if (!(bitmapImage->isLargeForDecoding() && settings().largeImageAsyncDecodingEnabled()))
        return DecodingMode::Synchronous;

    // Choose a decodingMode such that the image does not flicker.
    return defaultDecodingMode();
}

InterpolationQuality RenderBoxModelObject::chooseInterpolationQualityImplementation(GraphicsContext& context, Image& image, const void* layer, const LayoutSize& size) const
{
    return view().imageQualityController().chooseInterpolationQuality(context, const_cast<RenderBoxModelObject*>(this), image, layer, size);
}

// The transform and offset from a renderer to one of its containers. Text is masked flat, so three points say it all.
static AffineTransform affineTransformToContainer(const RenderLayerModelObject& renderer, const RenderLayerModelObject& container)
{
    auto map = [&](FloatPoint point) {
        return renderer.localToContainerPoint(point, &container, { MapCoordinatesMode::UseTransforms });
    };
    auto origin = map({ });
    auto x = map({ 1, 0 }) - origin;
    auto y = map({ 0, 1 }) - origin;
    return { x.width(), x.height(), y.width(), y.height(), origin.x(), origin.y() };
}

// paint() leaves out what has a self-painting layer. The text in there belongs to the element all the same
// (CSS Backgrounds 4, 3.2), so paint it too, clipped as its layers clip it. The context is that of `parent`.
static void paintTextOfDescendantLayers(const RenderLayerModelObject& parent, const PaintInfo& parentInfo)
{
    for (CheckedPtr<RenderObject> descendant = parent.nextInPreOrder(&parent); descendant;) {
        CheckedPtr renderer = dynamicDowncast<RenderLayerModelObject>(*descendant);
        if (!renderer || !renderer->hasLayer()) {
            descendant = descendant->nextInPreOrder(&parent);
            continue;
        }

        GraphicsContextStateSaver stateSaver(parentInfo.context());
        auto transform = affineTransformToContainer(*renderer, parent);
        if (transform.isInvertible()) {
            auto info = parentInfo;
            info.applyTransform(transform);
            CheckedPtr box = dynamicDowncast<RenderBox>(*renderer);
            if (box && box->hasNonVisibleOverflow())
                info.context().clip(box->overflowClipRect({ }));
            if (renderer->hasSelfPaintingLayer())
                renderer->paint(info, box ? LayoutPoint { -box->locationOffset() } : LayoutPoint { });
            paintTextOfDescendantLayers(*renderer, info);
        }
        descendant = descendant->nextInPreOrderAfterChildren(&parent);
    }
}

void RenderBoxModelObject::paintMaskForTextFillBoxImplementation(GraphicsContext& context, const FloatRect& paintRect, const InlineIterator::InlineBoxIterator& inlineBox, const LayoutRect& scrolledPaintRect)
{
    // Now add the text to the clip. We do this by painting using a special paint phase that signals to
    // the painter it should just modify the clip.
    PaintInfo maskInfo(context, LayoutRect { paintRect }, PaintPhase::TextClip, PaintBehavior::ForceBlackText);
    if (inlineBox) {
        auto paintOffset = scrolledPaintRect.location() - toLayoutSize(LayoutPoint(inlineBox->visualRectIgnoringBlockDirection().location()));

        for (auto box = inlineBox->firstLeafBox(), end = inlineBox->endLeafBox(); box != end; box.traverseLineRightwardOnLine()) {
            if (!box->isText())
                continue;
            TextBoxPainter { box->modernPath().inlineContent(), box->modernPath().box(), box->modernPath().box().style(), maskInfo, paintOffset }.paint();
        }
        return;
    }

    auto* renderBox = dynamicDowncast<RenderBox>(*this);
    auto localOffset = renderBox ? renderBox->locationOffset() : LayoutSize();
    paint(maskInfo, scrolledPaintRect.location() - localOffset);

    GraphicsContextStateSaver stateSaver(context);
    maskInfo.applyTransform(AffineTransform::makeTranslation(toFloatSize(FloatPoint { scrolledPaintRect.location() })));
    paintTextOfDescendantLayers(*this, maskInfo);
}

bool RenderBoxModelObject::fixedBackgroundPaintsInLocalCoordinatesImplementation() const
{
    if (!isDocumentElementRenderer())
        return false;

    if (view().frameView().paintBehavior().contains(PaintBehavior::FlattenCompositingLayers))
        return false;

    auto* rootLayer = view().layer();
    if (!rootLayer || !rootLayer->isComposited())
        return false;

    // A composited layer exists only when the tree has a compositing client (PaintCompositingClient.h).
    auto* compositing = paintCompositingClient(*this);
    return compositing && compositing->backgroundLayerPaintsFixedRootBackground(*rootLayer);
}

bool RenderBoxModelObject::hasRunningAcceleratedAnimationsImplementation() const
{
    if (auto styleable = StyleableRenderAdapter::fromRenderer(*this))
        return StyleAnimationCoordinator::hasRunningAcceleratedAnimations(*styleable);
    return false;
}

class IntegratedRenderBoxModelPaint final : public RenderBoxModelPaintClient, public RefCounted<IntegratedRenderBoxModelPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* box = dynamicDowncast<RenderBoxModelObject>(renderer)) {
            ++s_counters.detached;
            cleanUp(*box);
        }
    }
    DecodingMode decodingModeForImageDraw(const RenderBoxModelObject& renderer, const Image& image, const PaintInfo& paintInfo) final { ++s_counters.operations; return renderer.decodingModeForImageDrawImplementation(image, paintInfo); }
    InterpolationQuality chooseInterpolationQuality(const RenderBoxModelObject& renderer, GraphicsContext& context, Image& image, const void* layer, const LayoutSize& size) final { ++s_counters.operations; return renderer.chooseInterpolationQualityImplementation(context, image, layer, size); }
    void paintMaskForTextFillBox(RenderBoxModelObject& renderer, GraphicsContext& context, const FloatRect& paintRect, const InlineIterator::InlineBoxIterator& inlineBox, const LayoutRect& scrolledPaintRect) final { ++s_counters.operations; return renderer.paintMaskForTextFillBoxImplementation(context, paintRect, inlineBox, scrolledPaintRect); }
    bool fixedBackgroundPaintsInLocalCoordinates(const RenderBoxModelObject& renderer) final { ++s_counters.operations; return renderer.fixedBackgroundPaintsInLocalCoordinatesImplementation(); }
    bool hasRunningAcceleratedAnimations(const RenderBoxModelObject& renderer) final { ++s_counters.operations; return renderer.hasRunningAcceleratedAnimationsImplementation(); }
    void rendererWillBeDestroyed(RenderBoxModelObject& renderer) final
    {
        ++s_counters.destroyed;
        cleanUp(renderer);
    }
private:
    static void cleanUp(RenderBoxModelObject& renderer)
    {
        ++s_counters.cleanups;
        if (renderer.renderTreeBeingDestroyed())
            return;
        // Detach may precede the first paint: do not require a missing paint capability.
        if (auto* state = renderer.view().paintStateIfAvailable())
            state->imageQualityController().rendererWillBeDestroyed(renderer);
    }
};
void installRenderBoxModelPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderBoxModelPaintClient>(adoptRef(*new IntegratedRenderBoxModelPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}
} // namespace WebCore
