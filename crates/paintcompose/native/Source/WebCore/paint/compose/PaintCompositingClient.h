// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// paintcompose: what the paint stage asks of compositing (plan docs/plans/paintcompose.md, first task, step 1).
//
// Compositing means GPU layers: RenderLayerCompositor, RenderLayerBacking, GraphicsLayer and the page's
// TiledBacking. The paint bodies in paint/g5/** used to call those classes directly, so every program that
// painted also linked the GPU layer code. They now ask this interface instead. Its one implementation
// (paint/compose/IntegratedCompositing.cpp, the `compositing` part of paintcompose) is installed only by a
// program that composites; the integrated engine installs it from its composition root
// (Source/Margen/MargenComposition.cpp).
//
// The interface is a typed family on the tree's RenderStageServices, not part of rendertree's
// RenderCompositingClient: only paint code calls these operations, and the rendertree crate (which carries
// RenderCompositingClient and implements it in its own tests) should not change when paint does.
//
// When no compositing client is installed, each caller gives the answer that RenderLayerCompositor gives with
// accelerated compositing turned off, which is how Margen's integrated engine runs (Engine.cpp calls
// setAcceleratedCompositingEnabled(false)). With compositing off no layer has a backing and the page has no
// tiled backing, and every answer follows from that. The rule is written next to each operation below.
//
// Forward declarations only (G1 D11): no concrete compositing type reaches the paint bodies.

#include "RenderCompositingClient.h"
#include "RenderStageServices.h"
#include <WebCore/PlatformLayerIdentifier.h>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/MonotonicTime.h>

namespace WebCore {

class BlendingKeyframes;
class Document;
class GraphicsLayerAnimation;
class IntRect;
class LayoutRect;
class LocalFrameViewBase;
class RenderElement;
class RenderLayer;
class LayerTreeCompositor;
class RenderLayerCompositor;
class RenderLayerModelObject;
class RenderObject;
class RenderView;
namespace Style { class ComputedStyle; }

// Whether a repaint of a layer's backing may be clipped to the layer's bounds: the paint-level form of
// GraphicsLayer::ShouldClipToLayer, so that the paint bodies do not include GraphicsLayer.h.
enum class CompositingRepaintClip : bool { DoNotClip, Clip };

// What a RenderView owns on behalf of compositing: its layer compositor, created on first use. The view's
// paint state (RenderViewPaintState in FrameViewStageClients.h) holds it and forwards to it. Without a
// compositing client the paint state holds none and answers: not compositing, nothing to repaint or update,
// no tracked repaints. Only compositor() has no answer then; it stops with a capability assertion.
class RenderViewCompositingState : public RenderCompositingAttachment {
public:
    virtual bool usesCompositing() const = 0;
    virtual void setIsInWindow(bool) = 0;
    virtual void repaintCompositedLayersIfCompositing() = 0;
    virtual bool didRecalcStyleWithNoPendingLayout() = 0;
    virtual void updateCompositingLayersAfterLayout() = 0;
    virtual void scheduleCompositingLayerUpdate() = 0;
    virtual void willRecalcStyle() = 0;
    virtual void setTracksRepaints(bool) = 0;
    virtual void resetTrackedRepaintRects() = 0;
    virtual LayerTreeCompositor& layerTreeCompositor() = 0; // compositor(), as the layer tree uses it.
    virtual RenderLayerCompositor& compositor() = 0;
};

class PaintCompositingClient : public RenderStageClient {
public:
    // The view's compositor, and the facts and notifications that reach it.
    virtual RefPtr<RenderViewCompositingState> createViewCompositingState(RenderView&) = 0;
    // The view's backing is a frame layer with a tiled backing. Absent client: false.
    virtual bool supportsFixedRootBackgroundCompositing(RenderView&) = 0;
    // Absent client: false.
    virtual bool hasAcceleratedCompositing(RenderView&) = 0;
    // These four only update compositor state. Absent client: nothing to do.
    virtual void rootLayerConfigurationChanged(RenderView&) = 0;
    virtual void rootOrBodyStyleChanged(RenderView&, RenderElement&, const Style::ComputedStyle* oldStyle) = 0;
    virtual void rootBackgroundColorOrTransparencyChanged(RenderView&) = 0;
    virtual void setRootElementCapturedInViewTransition(RenderView&, bool captured) = 0;

    // A layer's backing. Absent client: no layer has a backing, so the layer paints into the window (true),
    // the root background layer does not paint the fixed background (false), there is nothing to repaint and
    // there is no identifier.
    virtual bool paintsIntoWindow(const RenderLayer&) = 0;
    virtual bool backgroundLayerPaintsFixedRootBackground(const RenderLayer&) = 0;
    virtual void setBackingNeedsRepaintInRect(RenderLayer&, const LayoutRect&, CompositingRepaintClip) = 0;
    virtual std::optional<PlatformLayerIdentifier> primaryLayerID(const RenderLayer&) = 0;

    // Accelerated animations run on the renderer's layer backing. Absent client: there is no backing, so an
    // animation does not start (false) and the other notifications have nothing to do.
    virtual bool startAnimation(RenderLayerModelObject&, double timeOffset, const GraphicsLayerAnimation&, const BlendingKeyframes&) = 0;
    virtual void animationPaused(RenderLayerModelObject&, double timeOffset, const BlendingKeyframes&) = 0;
    virtual void animationFinished(RenderLayerModelObject&, const BlendingKeyframes&) = 0;
    virtual void transformRelatedPropertyDidChange(RenderLayerModelObject&) = 0;
    virtual void suspendAnimations(RenderLayerModelObject&, MonotonicTime) = 0;

    // The page's tiled backing (FrameViewHost::tiledBacking()), which only a compositing page has. Absent
    // client: no tiled backing, so nothing to tell it, no margins and no extended background (an empty rect).
    virtual void layoutViewportOriginDidChange(LocalFrameViewBase&) = 0;
    virtual bool hasExtendedBackgroundRectForPainting(const LocalFrameViewBase&) = 0;
    virtual IntRect extendedBackgroundRectForPainting(const LocalFrameViewBase&) = 0;
};

// The compositing client of the tree that `renderer` belongs to, or null when that tree has none.
inline PaintCompositingClient* paintCompositingClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? services->family<PaintCompositingClient>().get() : nullptr;
}

// The same, looked up from a document: it finds the tree's services even before the document's RenderView exists.
inline PaintCompositingClient* paintCompositingClient(const Document& document)
{
    auto* services = renderStageServices(document);
    return services ? services->family<PaintCompositingClient>().get() : nullptr;
}

} // namespace WebCore
