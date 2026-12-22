// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 V. Typed operation families for the view model: RenderView,
// LocalFrameViewBase and LocalFrameViewLayoutContext.
//
// The view classes (rendertree) keep the viewport facts, zoom, scroll and
// anchoring state, the layout milestones and the layout scheduling state. What
// they used to execute inline is split by stage:
//
//  - FrameViewLayoutClient (boxlayout): the RenderView layout entry, the
//    Layout::InitialContainingBlock / Layout::LayoutState it owns, and the
//    layout driver (performLayout) with its phases and debug checks.
//  - FrameViewPaintClient (paint/compositing): the RenderView and frame view
//    paint entries, the per-view compositor and image quality controller, and
//    every operation that reaches a TiledBacking.
//  - FrameViewStyleClient (compose): the one place that needs a Styleable.
//
// The lower classes forward through these interfaces; the implementations call
// the private ...Implementation members of the lower classes (their original
// bodies, unchanged) from the upper translation units. A view without a service
// for a family cannot execute that family's operations and says so with a
// capability assertion instead of a silent no-op. Three answers have a truthful
// value without a paint service and give it (no compositing, no tracked
// repaints, no extended background).

#include "RenderCompositingClient.h"
#include "RenderStageServices.h"
#include <memory>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class Document;
class GraphicsContext;
class ImageQualityController;
class IntRect;
class IntSize;
class LayoutPoint;
class LayoutRect;
class LocalFrameViewBase;
class LocalFrameViewLayoutContext;
class Node;
class RegionContext;
class RenderBox;
class LayerTreeCompositor;
class RenderLayerCompositor;
class RenderView;
struct PaintInfo;

namespace Layout {
class InitialContainingBlock;
class LayoutState;
}

namespace LayoutIntegration {
class InlineContent;
}

enum class FrameViewSecurityOriginPaintPolicy : bool { AnyOrigin, AccessibleOriginOnly };

// What a RenderView owns on behalf of boxlayout. Created by the layout family
// when the view is constructed and destroyed with the view (virtual destructor:
// no destruction edge from rendertree). The view caches the two references so
// that its inline accessors stay two loads.
class RenderViewLayoutState {
public:
    virtual ~RenderViewLayoutState() = default;
    virtual Layout::InitialContainingBlock& initialContainingBlock() = 0;
    virtual Layout::LayoutState& layoutState() = 0;
    virtual void updateQuirksMode(Document&) = 0;
};

// What a RenderView owns on behalf of paint: the layer compositor and the image
// quality controller, both created on first use. Facts the lower classes need
// are plain virtual operations; the concrete accessors are the compatibility
// entries RenderView::compositor() and imageQualityController().
class RenderViewPaintState : public RenderCompositingAttachment {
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
    virtual LayerTreeCompositor* layerTreeCompositor() = 0; // Null when nothing composites the view.
    virtual RenderLayerCompositor& compositor() = 0;
    virtual ImageQualityController& imageQualityController() = 0;
};

// Detached inline content kept alive until the next safe point. Created by the
// layout family on first use; the layout context only holds it.
class DetachedInlineContentStore {
public:
    virtual ~DetachedInlineContentStore() = default;
    virtual void append(std::unique_ptr<LayoutIntegration::InlineContent>&&) = 0;
    virtual void clear() = 0;
};

class FrameViewLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual std::unique_ptr<RenderViewLayoutState> createViewLayoutState(RenderView&) = 0;
    // RenderView::layout(): the whole original body (pagination setup, the layout state
    // maintainer, the initial containing block size, the block-flow layout).
    virtual void layoutView(RenderView&) = 0;
    // LocalFrameViewLayoutContext::performLayout(): the layout driver with its phases.
    virtual void performLayout(LocalFrameViewLayoutContext&, bool canDeferUpdateLayerPositions) = 0;
    virtual std::unique_ptr<DetachedInlineContentStore> createDetachedInlineContentStore() = 0;
};

class FrameViewPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual RefPtr<RenderViewPaintState> createViewPaintState(RenderView&) = 0;
    virtual void paintView(RenderView&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintViewBoxDecorations(RenderView&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintContents(LocalFrameViewBase&, GraphicsContext&, const IntRect& dirtyRect, Node* subtreePaintRoot, FrameViewSecurityOriginPaintPolicy, RegionContext*) = 0;
    // The tiled backing (when the page has one) learns the layout viewport and reports its margins.
    virtual void layoutViewportOriginDidChange(LocalFrameViewBase&) = 0;
    virtual bool hasExtendedBackgroundRectForPainting(const LocalFrameViewBase&) = 0;
    virtual IntRect extendedBackgroundRectForPainting(const LocalFrameViewBase&) = 0;
};

class FrameViewStyleClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // The style-scope half of RenderView::unregisterPositionTryBox().
    virtual void forgetLastSuccessfulPositionOption(RenderView&, const RenderBox&) = 0;
};

// Observability for plumbing checks: how many operations each family executed.
// Each counter lives with its own family, in that family's stage translation unit.
struct FrameViewLayoutCounters {
    unsigned viewStates { 0 };
    unsigned viewLayouts { 0 };
    unsigned layoutDrives { 0 };
    unsigned detachedInlineStores { 0 };
    unsigned detachedInlineAppends { 0 };
};
struct FrameViewPaintCounters {
    unsigned paintStates { 0 };
    unsigned viewPaints { 0 };
    unsigned viewBoxDecorations { 0 };
    unsigned contentPaints { 0 };
    unsigned tiledBackingQueries { 0 };
};
struct FrameViewStyleCounters {
    unsigned positionOptionResets { 0 };
};
FrameViewLayoutCounters frameViewLayoutCounters();
FrameViewPaintCounters frameViewPaintCounters();
FrameViewStyleCounters frameViewStyleCounters();

// Explicit native attachment uses the same typed operation tables as integration.
void installFrameViewLayoutFamily(RenderStageServices&);
void installFrameViewPaintFamily(RenderStageServices&);
void installFrameViewStyleFamily(RenderStageServices&);

} // namespace WebCore
