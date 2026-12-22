// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 A2. Typed operation families for RenderElement and RenderLayerModelObject.
//
// RenderElement and RenderLayerModelObject (rendertree) keep the renderer
// kind, the applied style, the layer topology and the style-difference
// bookkeeping. What they used to execute inline is split by stage:
//
//  - RenderElementLayoutClient (boxlayout): child layout recursion, the
//    layout-box/line-layout style notifications and the inline-geometry anchor
//    queries.
//  - RenderElementPaintClient (paint/compositing): outline and inline-block
//    painting, the damage computed after layout, and everything that reaches a
//    layer backing or the compositor.
//  - RenderElementStyleClient (compose, G4): direct style resolution and the
//    anchor scroll snapshots that the compose stage owns.
//
// The lower classes forward through these interfaces; the implementations call
// the private ...Implementation members of the lower classes (their original
// bodies, unchanged) from the upper translation units. A renderer without a
// service for a family has no way to execute that family's operations, and says
// so with a capability assertion instead of a silent no-op.

#include "RenderElement.h"
#include "RenderLayerModelObject.h"
#include "RenderStageServices.h"
#include <wtf/MonotonicTime.h>
#include <wtf/OptionSet.h>

namespace WebCore {

class BlendingKeyframes;
class GraphicsLayerAnimation;
class RenderBox;
enum class PaintPhase : uint16_t;
struct PaintInfo;
namespace Style { class PseudoElementRequest; }

class RenderElementLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderElement::layout(): lay out the children that need it, then clear this renderer's flag.
    virtual void layoutChildren(RenderElement&) = 0;
    // Called only when the renderer owns a layout box. The formatting-context root and the
    // containing line layout learn about the pending style change / the applied style.
    virtual void layoutBoxStyleWillChange(RenderElement&, const Style::ComputedStyle& newStyle, Style::Difference) = 0;
    virtual void layoutBoxStyleDidChange(RenderElement&) = 0;
    // Anchor rectangles read the inline geometry of the line boxes.
    virtual LayoutRect absoluteAnchorRect(const RenderElement&, bool* insideFixed) = 0;
    virtual MarginRect absoluteAnchorRectWithScrollMargin(const RenderElement&, bool* insideFixed) = 0;
#if ENABLE(TEXT_AUTOSIZING)
    virtual void adjustComputedFontSizesOnBlocks(RenderElement&, float size, float visibleWidth) = 0;
    virtual void resetTextAutosizing(RenderElement&) = 0;
#endif
};

class RenderElementPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintAsInlineBlock(RenderElement&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintOutline(RenderElement&, PaintInfo&, const LayoutRect&) = 0;
    virtual void issueRepaintForOutlineAuto(RenderElement&, float outlineSize) = 0;
    virtual bool repaintAfterLayoutIfNeeded(RenderElement&, SingleThreadWeakPtr<const RenderLayerModelObject>&& repaintContainer, RequiresFullRepaint, const RenderObject::RepaintRects& oldRects, const RenderObject::RepaintRects& newRects) = 0;
    virtual bool supportsFixedRootBackgroundCompositing(const RenderElement&) = 0;

    // RenderLayerModelObject: layer backing, compositor and SVG painting.
    virtual bool startAnimation(RenderLayerModelObject&, double timeOffset, const GraphicsLayerAnimation&, const BlendingKeyframes&) = 0;
    virtual void animationPaused(RenderLayerModelObject&, double timeOffset, const BlendingKeyframes&) = 0;
    virtual void animationFinished(RenderLayerModelObject&, const BlendingKeyframes&) = 0;
    virtual void transformRelatedPropertyDidChange(RenderLayerModelObject&) = 0;
    virtual void suspendAnimations(RenderLayerModelObject&, MonotonicTime) = 0;
    virtual bool hasAcceleratedCompositing(const RenderLayerModelObject&) = 0;
    virtual bool shouldPaintSVGRenderer(const RenderLayerModelObject&, const PaintInfo&, OptionSet<PaintPhase> relevantPaintPhases) = 0;
    virtual void paintSVGClippingMask(const RenderLayerModelObject&, PaintInfo&, const FloatRect& objectBoundingBox) = 0;
    virtual void paintSVGMask(const RenderLayerModelObject&, PaintInfo&, const LayoutPoint& adjustedPaintOffset) = 0;
    virtual void paintSVGEventRegion(RenderLayerModelObject&, PaintInfo&, const LayoutPoint& paintOffset) = 0;
};

class RenderElementStyleClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // The resolver half of RenderElement::resolvePseudoElementStyle(); the caller has already
    // decided that a resolution is needed and loads the pending resources of the result.
    virtual std::unique_ptr<Style::ComputedStyle> resolvePseudoElementStyle(Element&, const Style::PseudoElementRequest&, const Style::ComputedStyle& parentStyle) = 0;
    // After a laid-out anchor-positioned box: snapshot the scroll positions of its anchors.
    virtual void captureAnchorScrollSnapshots(RenderBox&) = 0;
};

// Observability for plumbing checks: how many operations each family executed.
// Each counter lives with its own family, in that family's stage translation unit.
struct RenderElementLayoutCounters {
    unsigned layoutChildren { 0 };
    unsigned boxStyleWillChange { 0 };
    unsigned boxStyleDidChange { 0 };
    unsigned anchorRects { 0 };
};
struct RenderElementPaintCounters {
    unsigned paintAsInlineBlock { 0 };
    unsigned paintOutline { 0 };
    unsigned repaintAfterLayout { 0 };
    unsigned layerOperations { 0 };
};
struct RenderElementStyleCounters {
    unsigned pseudoStyleResolutions { 0 };
    unsigned anchorSnapshots { 0 };
};
RenderElementLayoutCounters renderElementLayoutCounters();
RenderElementPaintCounters renderElementPaintCounters();
RenderElementStyleCounters renderElementStyleCounters();

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderElementLayoutFamily(RenderStageServices&);
void installRenderElementPaintFamily(RenderStageServices&);
void installRenderElementStyleFamily(RenderStageServices&);

} // namespace WebCore
