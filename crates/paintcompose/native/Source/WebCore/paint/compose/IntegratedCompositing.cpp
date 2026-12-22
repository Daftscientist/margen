/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 * Copyright (c) 2026 Margen contributors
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

// paintcompose, `compositing` part: the integrated compositing client (PaintCompositingClient.h).
//
// The bodies are the ones the paint families used to run inline, moved unchanged:
//  - paint/g5/a1/RenderObjectPaint.cpp: the primary layer identifier, the backing repaint of a composited
//    repaint container, the view-transition capture notification and the graphics-layer tree dump;
//  - paint/g5/a2/RenderElementPaint.cpp: the compositor queries and the accelerated-animation calls on the
//    layer backing;
//  - paint/g5/b1/RenderBoxPaint.cpp: the root and body notifications to the compositor;
//  - paint/g5/b2/RenderBoxModelPaint.cpp: whether the root background layer paints the fixed background;
//  - paint/g5/v/FrameViewPaint.cpp: the per-view compositor (it used to sit in the view's paint state), the
//    paints-into-window check, the root background notification and the tiled-backing operations.

#include "config.h"
#include <WebCore/IntegratedCompositing.h>
#include <WebCore/PaintCompositingClient.h>

#include "BlendingKeyframes.h"
#include "Document.h"
#include "DocumentHost.h"
#include "FrameViewHost.h"
#include "GraphicsLayer.h"
#include "LocalFrameViewBase.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerModelObject.h"
#include "RenderObject.h"
#include "RenderStageServices.h"
#include "RenderView.h"
#include "TiledBacking.h"
#include <wtf/RefCounted.h>

namespace WebCore {

// The compositor of one RenderView, created on first use. The view's paint state holds this object; it is
// destroyed before the view's image quality controller, as the compositor was before.
class IntegratedRenderViewCompositingState final : public RenderViewCompositingState, public RefCounted<IntegratedRenderViewCompositingState> {
public:
    explicit IntegratedRenderViewCompositingState(RenderView& view)
        : m_view(view)
    {
    }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach() final { }
    bool usesCompositing() const final { return m_compositor && m_compositor->usesCompositing(); }
    void setIsInWindow(bool isInWindow) final
    {
        if (m_compositor)
            m_compositor->setIsInWindow(isInWindow);
    }
    void repaintCompositedLayersIfCompositing() final
    {
        auto& layerCompositor = compositor();
        if (layerCompositor.usesCompositing())
            layerCompositor.repaintCompositedLayers();
    }
    bool didRecalcStyleWithNoPendingLayout() final { return compositor().didRecalcStyleWithNoPendingLayout(); }
    void updateCompositingLayersAfterLayout() final { compositor().updateCompositingLayers(CompositingUpdateType::AfterLayout); }
    void scheduleCompositingLayerUpdate() final { compositor().scheduleCompositingLayerUpdate(); }
    void willRecalcStyle() final { compositor().willRecalcStyle(); }
    void setTracksRepaints(bool tracksRepaints) final { compositor().setTracksRepaints(tracksRepaints); }
    void resetTrackedRepaintRects() final { compositor().resetTrackedRepaintRects(); }
    LayerTreeCompositor& layerTreeCompositor() final { return compositor(); }
    RenderLayerCompositor& compositor() final
    {
        if (!m_compositor)
            m_compositor = makeUnique<RenderLayerCompositor>(m_view);
        return *m_compositor;
    }

private:
    RenderView& m_view;
    std::unique_ptr<RenderLayerCompositor> m_compositor;
};

static IntRect extendedBackgroundRectFor(const LocalFrameViewBase& view)
{
    CheckedPtr tiledBacking = view.host().tiledBacking();
    if (!tiledBacking)
        return IntRect();

    CheckedPtr renderView = view.renderView();
    if (!renderView)
        return IntRect();

    LayoutRect extendedRect = renderView->unextendedBackgroundRect();
    if (!tiledBacking->hasMargins())
        return snappedIntRect(extendedRect);

    extendedRect.moveBy(LayoutPoint(-tiledBacking->leftMarginWidth(), -tiledBacking->topMarginHeight()));
    extendedRect.expand(LayoutSize(tiledBacking->leftMarginWidth() + tiledBacking->rightMarginWidth(), tiledBacking->topMarginHeight() + tiledBacking->bottomMarginHeight()));
    return snappedIntRect(extendedRect);
}

class IntegratedCompositing final : public PaintCompositingClient, public RefCounted<IntegratedCompositing> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    RefPtr<RenderViewCompositingState> createViewCompositingState(RenderView& view) final
    {
        return adoptRef(*new IntegratedRenderViewCompositingState(view));
    }
    bool supportsFixedRootBackgroundCompositing(RenderView& view) final { return view.compositor().supportsFixedRootBackgroundCompositing(); }
    bool hasAcceleratedCompositing(RenderView& view) final { return view.compositor().hasAcceleratedCompositing(); }
    void rootLayerConfigurationChanged(RenderView& view) final { view.compositor().rootLayerConfigurationChanged(); }
    void rootOrBodyStyleChanged(RenderView& view, RenderElement& renderer, const Style::ComputedStyle* oldStyle) final { view.compositor().rootOrBodyStyleChanged(renderer, oldStyle); }
    void rootBackgroundColorOrTransparencyChanged(RenderView& view) final { view.compositor().rootBackgroundColorOrTransparencyChanged(); }
    void setRootElementCapturedInViewTransition(RenderView& view, bool captured) final { view.compositor().setRootElementCapturedInViewTransition(captured); }

    bool paintsIntoWindow(const RenderLayer& layer) final
    {
        auto* backing = layer.backing();
        return !backing || backing->paintsIntoWindow();
    }
    bool backgroundLayerPaintsFixedRootBackground(const RenderLayer& layer) final
    {
        auto* backing = layer.backing();
        return backing && backing->backgroundLayerPaintsFixedRootBackground();
    }
    void setBackingNeedsRepaintInRect(RenderLayer& layer, const LayoutRect& rect, CompositingRepaintClip clip) final
    {
        layer.setBackingNeedsRepaintInRect(rect, clip == CompositingRepaintClip::Clip ? GraphicsLayer::ShouldClipToLayer::Clip : GraphicsLayer::ShouldClipToLayer::DoNotClip);
    }
    std::optional<PlatformLayerIdentifier> primaryLayerID(const RenderLayer& layer) final
    {
        auto* layerBacking = layer.backing();
        if (!layerBacking)
            return { };

        RefPtr graphicsLayer = layerBacking->graphicsLayer();
        if (!graphicsLayer)
            return { };

        return graphicsLayer->primaryLayerID();
    }

    bool startAnimation(RenderLayerModelObject& renderer, double timeOffset, const GraphicsLayerAnimation& animation, const BlendingKeyframes& keyframes) final
    {
        if (!renderer.layer() || !renderer.layer()->backing())
            return false;
        return renderer.layer()->backing()->startAnimation(timeOffset, animation, keyframes);
    }
    void animationPaused(RenderLayerModelObject& renderer, double timeOffset, const BlendingKeyframes& keyframes) final
    {
        if (!renderer.layer() || !renderer.layer()->backing())
            return;
        renderer.layer()->backing()->animationPaused(timeOffset, keyframes.acceleratedAnimationName());
    }
    void animationFinished(RenderLayerModelObject& renderer, const BlendingKeyframes& keyframes) final
    {
        if (!renderer.layer() || !renderer.layer()->backing())
            return;
        renderer.layer()->backing()->animationFinished(keyframes.acceleratedAnimationName());
    }
    void transformRelatedPropertyDidChange(RenderLayerModelObject& renderer) final
    {
        if (!renderer.layer() || !renderer.layer()->backing())
            return;
        renderer.layer()->backing()->transformRelatedPropertyDidChange();
    }
    void suspendAnimations(RenderLayerModelObject& renderer, MonotonicTime time) final
    {
        if (!renderer.layer() || !renderer.layer()->backing())
            return;
        renderer.layer()->backing()->suspendAnimations(time);
    }

    void layoutViewportOriginDidChange(LocalFrameViewBase& view) final
    {
        if (TiledBacking* tiledBacking = view.host().tiledBacking()) {
            FloatRect layoutViewport = view.layoutViewportRect();
            layoutViewport.moveBy(view.unscaledScrollOrigin()); // tiledBacking deals in top-left relative coordinates.
            tiledBacking->setLayoutViewportRect(layoutViewport);
        }
    }
    bool hasExtendedBackgroundRectForPainting(const LocalFrameViewBase& view) final
    {
        CheckedPtr tiledBacking = view.host().tiledBacking();
        if (!tiledBacking)
            return false;

        return tiledBacking->hasMargins();
    }
    IntRect extendedBackgroundRectForPainting(const LocalFrameViewBase& view) final { return extendedBackgroundRectFor(view); }
};

void installIntegratedCompositing(RenderStageServices& services, Document&)
{
    RELEASE_ASSERT(services.installFamily<PaintCompositingClient>(adoptRef(*new IntegratedCompositing)) == RenderStageStatus::Ok);
}

#if ENABLE(TREE_DEBUGGING)

void printGraphicsLayerTreeForLiveDocuments()
{
    for (auto& document : Document::allDocuments()) {
        if (!document->renderView())
            continue;
        if (document->host() && document->host()->isRootFrame()) {
            WTFLogAlways("Graphics layer tree for root document %p %s", document.ptr(), document->url().string().utf8().data());
            showGraphicsLayerTreeForCompositor(document->renderView()->compositor());
        }
    }
}

#endif // ENABLE(TREE_DEBUGGING)

} // namespace WebCore
