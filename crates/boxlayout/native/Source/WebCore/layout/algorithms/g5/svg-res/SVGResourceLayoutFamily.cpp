// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1B and S2B. The integrated layout family of the SVG resource renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the layout
// half of that renderer (<Renderer>Layout.cpp).

#include "config.h"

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
#include "SVGGraphicsElement.h"
#include "SVGResources.h"
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

class IntegratedSVGResourceLayout final : public SVGResourceLayoutClient, public RefCounted<IntegratedSVGResourceLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void layout(RenderSVGResourceContainer& renderer) final { renderer.layoutImplementation(); }

    bool updateLayoutSizeIfNeeded(RenderSVGResourceMarker& renderer) final { return renderer.updateLayoutSizeIfNeededImplementation(); }
    void layout(RenderSVGResourceMarker& renderer) final { renderer.layoutImplementation(); }

    void layout(RenderSVGGradientStop& renderer) final { renderer.layoutImplementation(); }

    void layout(LegacyRenderSVGResourceContainer& renderer) final { renderer.layoutImplementation(); }

    void layout(LegacyRenderSVGResourceMarker& renderer) final { renderer.layoutImplementation(); }
    void calcViewport(LegacyRenderSVGResourceMarker& renderer) final { renderer.calcViewportImplementation(); }

    void layoutDifferentRootIfNeeded(SVGResources& renderer, const RenderElement& resourcesClient) final { renderer.layoutDifferentRootIfNeededImplementation(resourcesClient); }
};

void installSVGResourceLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SVGResourceLayoutClient>(adoptRef(*new IntegratedSVGResourceLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
