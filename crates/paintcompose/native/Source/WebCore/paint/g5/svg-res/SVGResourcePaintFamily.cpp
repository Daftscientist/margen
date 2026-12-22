// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1B and S2B. The integrated paint family of the SVG resource renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the paint
// half of that renderer (<Renderer>Paint.cpp).

#include "config.h"

#include "LegacyRenderSVGResourceClipper.h"
#include "Gradient.h"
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
#include "SVGFilterRenderer.h"
#include "SVGGraphicsElement.h"
#include "SVGResources.h"
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

class IntegratedSVGResourcePaint final : public SVGResourcePaintClient, public RefCounted<IntegratedSVGResourcePaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    RefPtr<SVGGraphicsElement> shouldApplyPathClipping(const RenderSVGResourceClipper& renderer) final { return renderer.shouldApplyPathClippingImplementation(); }

    bool prepareFillOperation(RenderSVGResourceGradient& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) final { return renderer.prepareFillOperationImplementation(context, targetRenderer, style); }
    bool prepareStrokeOperation(RenderSVGResourceGradient& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) final { return renderer.prepareStrokeOperationImplementation(context, targetRenderer, style); }

    StageOwnedPtr<Gradient> createGradient(RenderSVGResourceLinearGradient& renderer, const Style::ComputedStyle& style) final { return renderer.createGradientImplementation(style); }

    StageOwnedPtr<Gradient> createGradient(RenderSVGResourceRadialGradient& renderer, const Style::ComputedStyle& style) final { return renderer.createGradientImplementation(style); }

    bool prepareFillOperation(RenderSVGResourcePattern& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) final { return renderer.prepareFillOperationImplementation(context, targetRenderer, style); }
    bool prepareStrokeOperation(RenderSVGResourcePattern& renderer, GraphicsContext& context, const RenderLayerModelObject& targetRenderer, const Style::ComputedStyle& style) final { return renderer.prepareStrokeOperationImplementation(context, targetRenderer, style); }

    void applyViewportClip(LegacyRenderSVGResourceMarker& renderer, PaintInfo& paintInfo) final { renderer.applyViewportClipImplementation(paintInfo); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceClipper& resource, RenderElement& renderer, const Style::ComputedStyle& a1, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, a1, context, resourceMode); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceFilter& resource, RenderElement& renderer, const Style::ComputedStyle& a1, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, a1, context, resourceMode); }
    void postApplyResource(LegacyRenderSVGResourceFilter& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* a3, const RenderElement* a4) final { resource.postApplyResourceImplementation(renderer, context, resourceMode, a3, a4); }
    void clearEffectResult(SVGFilterRenderer& filter, FilterEffect& effect) final { protect(filter)->clearEffectResult(effect); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceGradient& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, style, context, resourceMode); }
    void postApplyResource(LegacyRenderSVGResourceGradient& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) final { resource.postApplyResourceImplementation(renderer, context, resourceMode, path, shape); }

    StageOwnedPtr<Gradient> buildGradient(const LegacyRenderSVGResourceLinearGradient& renderer, const Style::ComputedStyle& style) final { return renderer.buildGradientImplementation(style); }

    StageOwnedPtr<Gradient> buildGradient(const LegacyRenderSVGResourceRadialGradient& renderer, const Style::ComputedStyle& style) final { return renderer.buildGradientImplementation(style); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceMasker& resource, RenderElement& renderer, const Style::ComputedStyle& a1, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, a1, context, resourceMode); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourcePattern& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, style, context, resourceMode); }
    void postApplyResource(LegacyRenderSVGResourcePattern& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) final { resource.postApplyResourceImplementation(renderer, context, resourceMode, path, shape); }

    OptionSet<LegacyRenderSVGResource::ApplyResult> applyResource(LegacyRenderSVGResourceSolidColor& resource, RenderElement& renderer, const Style::ComputedStyle& style, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode) final { return resource.applyResourceImplementation(renderer, style, context, resourceMode); }
    void postApplyResource(LegacyRenderSVGResourceSolidColor& resource, RenderElement& renderer, GraphicsContext*& context, OptionSet<RenderSVGResourceMode> resourceMode, const Path* path, const RenderElement* shape) final { resource.postApplyResourceImplementation(renderer, context, resourceMode, path, shape); }
};

void installSVGResourcePaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SVGResourcePaintClient>(adoptRef(*new IntegratedSVGResourcePaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
