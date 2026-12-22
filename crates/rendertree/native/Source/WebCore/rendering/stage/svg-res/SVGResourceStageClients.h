// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1B and S2B. Typed operation families for the SVG resource renderers: the modern resources (RenderSVGResource*:
// clippers, maskers, gradients, patterns, markers and gradient stops) and the legacy ones (LegacyRenderSVGResource*,
// SVGResources).
//
// The resource renderers (rendertree) keep the resource tree: ids and registration, the client lists and cache
// invalidation, the gradient and pattern attributes, geometry queries, bounding boxes and hit testing. What they used to
// execute inline is split by stage:
//
//  - SVGResourceLayoutClient (boxlayout): the layout of resource containers and markers (viewport, layout size and layer
//    transform) and the layout of the resources of a different SVG root.
//  - SVGResourcePaintClient (paint): applying a resource to a painting context (clipping, masking, filtering, gradient
//    and pattern fills and strokes, solid colours), building gradients, patterns and their tile images, and clipping to a
//    marker's viewport.
//
// One family serves all the resource renderers: an operation is overloaded on the renderer it runs on. The forwarding
// members in the rendering/svg and rendering/svg/legacy files keep the original signatures (vtable slots and every caller
// outside the halves); the integrated families call the private ...Implementation members, the original bodies, in
// layout/algorithms/g5/svg-res/ and paint/g5/svg-res/. An operation without its service stops with a capability
// assertion instead of a silent default.

#include "RenderStageServices.h"
#include "StageOwnedPtr.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGResourceContainer.h"
#include "LegacyRenderSVGResourceFilter.h"
#include "LegacyRenderSVGResourceGradient.h"
#include "LegacyRenderSVGResourceLinearGradient.h"
#include "LegacyRenderSVGResourceMarker.h"
#include "LegacyRenderSVGResourceMasker.h"
#include "LegacyRenderSVGResourcePattern.h"
#include "LegacyRenderSVGResourceRadialGradient.h"
#include "LegacyRenderSVGResourceSolidColor.h"
#include "RenderSVGGradientStop.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGResourceGradient.h"
#include "RenderSVGResourceLinearGradient.h"
#include "RenderSVGResourceMarker.h"
#include "RenderSVGResourcePattern.h"
#include "RenderSVGResourceRadialGradient.h"
#include "SVGResources.h"
#include <wtf/OptionSet.h>

namespace WebCore {

struct PaintInfo;

class SVGResourceLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderSVGResourceContainer.
    virtual void layout(RenderSVGResourceContainer& renderer) = 0;

    // RenderSVGResourceMarker.
    virtual bool updateLayoutSizeIfNeeded(RenderSVGResourceMarker& renderer) = 0;
    virtual void layout(RenderSVGResourceMarker& renderer) = 0;

    // RenderSVGGradientStop.
    virtual void layout(RenderSVGGradientStop& renderer) = 0;

    // LegacyRenderSVGResourceContainer.
    virtual void layout(LegacyRenderSVGResourceContainer& renderer) = 0;

    // LegacyRenderSVGResourceMarker.
    virtual void layout(LegacyRenderSVGResourceMarker& renderer) = 0;
    virtual void calcViewport(LegacyRenderSVGResourceMarker& renderer) = 0;

    // SVGResources.
    virtual void layoutDifferentRootIfNeeded(SVGResources& renderer, const RenderElement& resourcesClient) = 0;
};

class SVGResourcePaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderSVGResourceClipper.
    virtual RefPtr<SVGGraphicsElement> shouldApplyPathClipping(const RenderSVGResourceClipper& renderer) = 0;

    // RenderSVGResourceGradient.
    virtual bool prepareFillOperation(RenderSVGResourceGradient& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) = 0;
    virtual bool prepareStrokeOperation(RenderSVGResourceGradient& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) = 0;

    // RenderSVGResourceLinearGradient.
    virtual StageOwnedPtr<Gradient> createGradient(RenderSVGResourceLinearGradient& renderer, const Style::ComputedStyle& style) = 0;

    // RenderSVGResourceRadialGradient.
    virtual StageOwnedPtr<Gradient> createGradient(RenderSVGResourceRadialGradient& renderer, const Style::ComputedStyle& style) = 0;

    // RenderSVGResourcePattern.
    virtual bool prepareFillOperation(RenderSVGResourcePattern& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) = 0;
    virtual bool prepareStrokeOperation(RenderSVGResourcePattern& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) = 0;

    // LegacyRenderSVGResourceMarker.
    virtual void applyViewportClip(LegacyRenderSVGResourceMarker& renderer, PaintInfo& paintInfo) = 0;

    // LegacyRenderSVGResourceClipper.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceClipper& resource, RenderElement& renderer, const Style::ComputedStyle&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;

    // LegacyRenderSVGResourceFilter.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceFilter& resource, RenderElement& renderer, const Style::ComputedStyle&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;
    virtual void postApplyResource(LegacyRenderSVGResourceFilter& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path*, const RenderElement*) = 0;
    virtual void clearEffectResult(SVGFilterRenderer& filter, FilterEffect& effect) = 0;

    // LegacyRenderSVGResourceGradient.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceGradient& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;
    virtual void postApplyResource(LegacyRenderSVGResourceGradient& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) = 0;

    // LegacyRenderSVGResourceLinearGradient.
    virtual StageOwnedPtr<Gradient> buildGradient(const LegacyRenderSVGResourceLinearGradient& renderer, const Style::ComputedStyle& style) = 0;

    // LegacyRenderSVGResourceRadialGradient.
    virtual StageOwnedPtr<Gradient> buildGradient(const LegacyRenderSVGResourceRadialGradient& renderer, const Style::ComputedStyle& style) = 0;

    // LegacyRenderSVGResourceMasker.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceMasker& resource, RenderElement& renderer, const Style::ComputedStyle&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;

    // LegacyRenderSVGResourcePattern.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourcePattern& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;
    virtual void postApplyResource(LegacyRenderSVGResourcePattern& resource, RenderElement&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) = 0;

    // LegacyRenderSVGResourceSolidColor.
    virtual OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceSolidColor& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) = 0;
    virtual void postApplyResource(LegacyRenderSVGResourceSolidColor& resource, RenderElement&, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installSVGResourceLayoutFamily(RenderStageServices&);
void installSVGResourcePaintFamily(RenderStageServices&);

} // namespace WebCore
