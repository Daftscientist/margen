// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "RenderBoxModelObject.h"
#include "RenderStageServices.h"
namespace WebCore {
class RenderBoxModelLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual LayoutSize relativePositionOffset(const RenderBoxModelObject& renderer) = 0;
    virtual RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::PreferredSize& logicalHeight) = 0;
    virtual RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MinimumSize& logicalHeight) = 0;
    virtual RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MaximumSize& logicalHeight) = 0;
    virtual LayoutSize calculateImageIntrinsicDimensions(const RenderBoxModelObject& renderer, Style::Image* image, const LayoutSize& positioningAreaSize, RenderBoxModelObject::ScaleByUsedZoom scaleByUsedZoom) = 0;
    virtual void removeOutOfFlowBoxesIfNeededOnStyleChange(RenderBoxModelObject& renderer, RenderBlock& delegateBlock, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle) = 0;
};
struct RenderBoxModelLayoutCounters { unsigned operations { 0 }; unsigned cleanups { 0 }; };
RenderBoxModelLayoutCounters renderBoxModelLayoutCounters();
void installRenderBoxModelLayoutFamily(RenderStageServices&);
class RenderBoxModelPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual DecodingMode decodingModeForImageDraw(const RenderBoxModelObject& renderer, const Image& image, const PaintInfo& paintInfo) = 0;
    virtual InterpolationQuality chooseInterpolationQuality(const RenderBoxModelObject& renderer, GraphicsContext& context, Image& image, const void* layer, const LayoutSize& size) = 0;
    virtual void paintMaskForTextFillBox(RenderBoxModelObject& renderer, GraphicsContext& context, const FloatRect& paintRect, const InlineIterator::InlineBoxIterator& inlineBox, const LayoutRect& scrolledPaintRect) = 0;
    virtual bool fixedBackgroundPaintsInLocalCoordinates(const RenderBoxModelObject& renderer) = 0;
    virtual bool hasRunningAcceleratedAnimations(const RenderBoxModelObject& renderer) = 0;
    virtual void rendererWillBeDestroyed(RenderBoxModelObject&) = 0;
};
// cleanups counts every renderer cleanup; destroyed only the willBeDestroyed forwarding, detached only the stage detach hook.
struct RenderBoxModelPaintCounters { unsigned operations { 0 }; unsigned cleanups { 0 }; unsigned destroyed { 0 }; unsigned detached { 0 }; };
RenderBoxModelPaintCounters renderBoxModelPaintCounters();
void installRenderBoxModelPaintFamily(RenderStageServices&);
// Family identity is lower contract data. Emit one copy in rendertree, never in an upper adapter.
extern template const uint8_t renderStageFamilyKey<RenderBoxModelLayoutClient>;
extern template const uint8_t renderStageFamilyKey<RenderBoxModelPaintClient>;
} // namespace WebCore
