// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 Q. Typed operation families for the scrollable area of a layer (RenderLayerScrollableArea).
//
// RenderLayerScrollableArea (rendertree) keeps the scroll offset and position, the scroll geometry the layer
// publishes, the scrollbars and overflow control objects, hit testing of the controls, and the scroll
// operations and notifications. What it used to execute inline is split by stage:
//
//  - RenderLayerScrollableAreaLayoutClient (boxlayout): working out the scroll dimensions and origin, the
//    scrollbar presence and steps, and the placement of the overflow controls after layout and after a style change.
//  - RenderLayerScrollableAreaPaintClient (paint): the overflow controls, the scroll corner, the resizer
//    and the overlay scrollbars.
//
// Scrolling and its coordination stay in rendertree: they ask the page's ScrollingNodeRegistry (G1), which
// is an installed service and never a concrete coordinator.
//
// One family serves all the renderers: an operation is overloaded on the renderer it runs on. The forwarding members in
// the rendering/ files keep the original signatures (vtable slots and every caller outside the halves); the integrated
// families call the private ...Implementation members, the original bodies, in layout/algorithms/g5/q/ and
// paint/g5/q/. An operation without its service stops with a capability assertion instead of a silent default.

#include "RenderStageServices.h"
#include "RenderLayerScrollableArea.h"
#include <wtf/OptionSet.h>

namespace WebCore {


class RenderLayerScrollableAreaLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderLayerScrollableArea.
    virtual void computeScrollDimensions(RenderLayerScrollableArea& renderer) = 0;
    virtual void computeHasCompositedScrollableOverflow(RenderLayerScrollableArea& renderer, LayoutUpToDate layoutUpToDate) = 0;
    virtual void updateScrollbarsAfterStyleChange(RenderLayerScrollableArea& renderer, const Style::ComputedStyle* oldStyle) = 0;
    virtual std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderLayerScrollableArea& renderer) = 0;
    virtual void updateScrollbarSteps(RenderLayerScrollableArea& renderer) = 0;
};

class RenderLayerScrollableAreaPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderLayerScrollableArea.
    virtual void paintOverflowControls(RenderLayerScrollableArea& renderer, GraphicsContext& context, OptionSet<PaintBehavior> paintBehavior, const IntPoint& paintOffset, const IntRect& damageRect, bool paintingOverlayControls) = 0;
    virtual void paintScrollCorner(RenderLayerScrollableArea& renderer, GraphicsContext& context, const IntPoint& paintOffset, const IntRect& scrollCornerRect, const IntRect& damageRect) = 0;
    virtual void paintResizer(RenderLayerScrollableArea& renderer, GraphicsContext& context, const LayoutPoint& paintOffset, const IntRect& resizerRect, const LayoutRect& damageRect) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderLayerScrollableAreaLayoutFamily(RenderStageServices&);
void installRenderLayerScrollableAreaPaintFamily(RenderStageServices&);

} // namespace WebCore
