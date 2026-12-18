// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 H. Typed operation families for RenderLayer.
//
// RenderLayer (rendertree) keeps the layer tree and its stored state: topology, z-order and normal-flow
// lists, stacking contexts, dirty bits, transforms, clip rects, bounding boxes, repaint rects, hit testing,
// reflections, the filter and scrollable-area objects it owns, and the tree dumps. What it used to execute
// inline is split by stage:
//
//  - RenderLayerLayoutClient (boxlayout): the layer position update that follows layout, style change and
//    scrolling (positions, pagination, the ancestor-dependent flags it propagates).
//  - RenderLayerPaintClient (paint): layer painting (the paint-order walk, fragments, transparency
//    layers, clip paths, filters, masks, transformed layers, the SVG paint-order children and resource
//    layers).
//  - RenderLayerCompositingClient (compositing): creating and destroying the layer's backing, the
//    compositor's removal and content notifications, backing repaints, and the facts the compositor asks
//    the layer for (3D transforms, composited clip paths and masks, bitmap-only content). Compositing has
//    no crate owner yet; it is its own stage, not paint (docs/cut/G5-design.md D3, DECISIONS.md).
//
// The forwarding members in RenderLayer.cpp keep the original signatures (every caller outside the halves);
// the integrated families call the private ...Implementation members, the original bodies, from the layout,
// paint and compositing translation units. An operation without its service stops with a capability
// assertion instead of a silent default.

#include "RenderLayer.h"
#include "RenderStageServices.h"
#include <optional>
#include <wtf/OptionSet.h>

namespace WebCore {

class AffineTransform;
class FloatRect;
class GraphicsContext;
class LayoutRect;
class LayoutSize;
class RegionContext;
class RenderLayerBacking;
class RenderObject;

class RenderLayerLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void updateLayerPositionsAfterStyleChange(RenderLayer&, bool environmentChanged) = 0;
    virtual void updateLayerPositionsAfterLayout(RenderLayer&, bool didFullRepaint, bool environmentChanged) = 0;
    virtual void updateLayerPositionsAfterOverflowScroll(RenderLayer&) = 0;
    virtual void updateLayerPositionsAfterDocumentScroll(RenderLayer&) = 0;
};

class RenderLayerPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paint(RenderLayer&, GraphicsContext&, const LayoutRect& damageRect, const LayoutSize& subpixelOffset, OptionSet<PaintBehavior>, RenderObject* subtreePaintRoot, OptionSet<RenderLayer::PaintLayerFlag>, RenderLayer::SecurityOriginPaintPolicy, RegionContext*) = 0;
    virtual void paintLayer(RenderLayer&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<RenderLayer::PaintLayerFlag>) = 0;
    virtual void paintLayerWithEffects(RenderLayer&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<RenderLayer::PaintLayerFlag>) = 0;
    virtual void paintLayerByApplyingTransform(RenderLayer&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<RenderLayer::PaintLayerFlag>, const LayoutSize& translationOffset) = 0;
    virtual void paintLayerContents(RenderLayer&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<RenderLayer::PaintLayerFlag>, std::optional<WTF::Range<unsigned>> svgPaintOrderItemRange) = 0;
    virtual void paintResourceLayerForSVG(RenderLayer&, GraphicsContext&, const AffineTransform& layerContentTransform) = 0;
};

class RenderLayerCompositingClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual RenderLayerBacking* ensureBacking(RenderLayer&) = 0;
    virtual void clearBacking(RenderLayer&, OptionSet<UpdateBackingSharingFlags>, bool layerBeingDestroyed) = 0;
    virtual void removeSelfFromCompositor(RenderLayer&) = 0;
    virtual void removeDescendantsFromCompositor(RenderLayer&) = 0;
    virtual void disconnectFromBackingProviderLayer(RenderLayer&, OptionSet<UpdateBackingSharingFlags>) = 0;
    virtual void contentChanged(RenderLayer&, ContentChangeType, const std::optional<FloatRect>& dirtyRect) = 0;
    virtual void setBackingNeedsRepaint(RenderLayer&, GraphicsLayerShouldClipToLayer) = 0;
    virtual void setBackingNeedsRepaintInRect(RenderLayer&, const LayoutRect&, GraphicsLayerShouldClipToLayer) = 0;
    virtual bool canRender3DTransforms(const RenderLayer&) = 0;
    virtual bool willCompositeClipPath(const RenderLayer&) = 0;
    virtual bool hasCompositedMask(const RenderLayer&) = 0;
    virtual bool isBitmapOnly(const RenderLayer&) = 0;
#if ENABLE(RE_DYNAMIC_CONTENT_SCALING)
    virtual bool allowsDynamicContentScaling(const RenderLayer&) = 0;
#endif
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderLayerLayoutFamily(RenderStageServices&);
void installRenderLayerPaintFamily(RenderStageServices&);
void installRenderLayerCompositingFamily(RenderStageServices&);

// Tree-half helpers that the halves call. They stay defined in rendering/RenderLayer.cpp (calls go from the
// halves down to the tree, never back up).

// The next scrolling scope; one counter for the whole process, shared by layer creation and the layer
// position update, so that two layers never get the same scope.
ScrollingScope NODELETE nextScrollingScope();

// The clip box of a transparency layer: hit testing (tree) and transparency layers (paint) both use it.
enum TransparencyClipBoxBehavior {
    PaintingTransparencyClipBox,
    HitTestingTransparencyClipBox
};

enum TransparencyClipBoxMode {
    DescendantsOfTransparencyClipBox,
    RootOfTransparencyClipBox
};

LayoutRect transparencyClipBox(const RenderLayer&, const RenderLayer* rootLayer, TransparencyClipBoxBehavior, TransparencyClipBoxMode, OptionSet<PaintBehavior> = { }, const LayoutRect* paintDirtyRect = nullptr);

} // namespace WebCore
