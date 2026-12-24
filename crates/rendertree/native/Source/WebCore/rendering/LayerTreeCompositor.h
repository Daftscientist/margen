// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/LayoutSize.h>
#include <WebCore/ScrollingNodeID.h>
#include <WebCore/StyleDifference.h>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class GraphicsLayer;
class RenderLayer;
class RenderWidget;

namespace Style {
class ComputedStyle;
}

// Compositing as the layer tree sees it. The compositor (RenderLayerCompositor) and the backing of a composited layer
// (RenderLayerBacking) belong to compositing, above the tree; the tree tells them what changed and asks a few facts, all
// through these two interfaces.

// The layer compositor of a view. RenderView::layerTreeCompositor() returns null for a view that composites nothing: then
// there is nobody to tell, and no layer is composited.
class LayerTreeCompositor {
public:
    virtual ~LayerTreeCompositor() = default;

    virtual bool hasContentCompositingLayers() const = 0;
    virtual bool useCoordinatedScrollingForLayer(const RenderLayer&) const = 0;

    virtual bool canRender3DTransforms() const = 0;

    // What the document's update driver tells the compositor of the whole view.
    virtual void enableCompositingMode(bool enable = true) = 0;
    virtual void setRenderingIsSuppressed(bool) = 0;
    virtual void updateEventRegions() = 0;

    virtual void layerWillBeRemoved(RenderLayer& parent, RenderLayer& child) = 0;
    virtual void layerStyleChanged(Style::Difference, RenderLayer&, const Style::ComputedStyle* oldStyle) = 0;
    virtual void establishesTopLayerWillChangeForLayer(RenderLayer&) = 0;
    virtual void widgetDidChangeSize(RenderWidget&) = 0;
    // What layout tells it: a layer has overflow to scroll by moving its composited contents.
    virtual void layerGainedCompositedScrollableOverflow(RenderLayer&) = 0;
    // Whether a fixed-position layer is within the area it is laid out in; one outside it gets no backing.
    virtual bool fixedLayerIntersectsViewport(const RenderLayer&) const = 0;
    virtual void scheduleCompositingLayerUpdate() = 0;
    // A layer scrolled: updates the composited layers below updateRoot now.
    virtual void updateCompositingLayersAfterScroll(RenderLayer& updateRoot, bool usesCompositedScrolling) = 0;
};

enum class ScrollCoordinationRole {
    ViewportConstrained = 1 << 0,
    Scrolling           = 1 << 1,
    ScrollingProxy      = 1 << 2,
    FrameHosting        = 1 << 3,
    PluginHosting       = 1 << 4,
    Positioning         = 1 << 5,
};

// The backing of one composited layer.
class LayerBacking {
public:
    virtual ~LayerBacking() = default;

    virtual bool paintsIntoWindow() const = 0;
    virtual bool paintsIntoCompositedAncestor() const = 0;
    virtual bool canCompositeFilters() const = 0;
    virtual bool needsRepaintOnCompositedScroll() const = 0;
    virtual bool hasBackingSharingLayers() const = 0;
    virtual bool hasSVGPaintOrderSegments() const = 0;

    virtual bool maintainsEventRegion() const = 0;
    virtual bool needsEventRegionUpdate() const = 0;
    virtual void setNeedsEventRegionUpdate(bool needsUpdate = true) = 0;

    // The layer has been laid out: updates the geometry of the backing.
    virtual void updateAfterLayout(bool needsClippingUpdate, bool needsFullRepaint) = 0;

    virtual std::optional<ScrollingNodeID> scrollingNodeIDForRole(ScrollCoordinationRole) const = 0;
    virtual GraphicsLayer* layerForHorizontalScrollbar() const = 0;
    virtual GraphicsLayer* layerForVerticalScrollbar() const = 0;
    virtual GraphicsLayer* layerForScrollCorner() const = 0;

    // For the layer tree dumps.
    virtual uint64_t primaryLayerIDForDump() const = 0;
    virtual LayoutSize subpixelOffsetFromRenderer() const = 0;
    virtual void dump(TextStream&) const = 0;
};

} // namespace WebCore
