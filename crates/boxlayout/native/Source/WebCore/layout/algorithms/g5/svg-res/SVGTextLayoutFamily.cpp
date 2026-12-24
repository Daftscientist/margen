// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1C. The integrated layout family of the SVG text renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the layout
// half of that renderer (<Renderer>Layout.cpp).

#include "config.h"

#include "RenderSVGText.h"
#include <WebCore/SVGTextStageClients.h>

namespace WebCore {

class IntegratedSVGTextLayout final : public SVGTextLayoutClient, public RefCounted<IntegratedSVGTextLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void subtreeChildWasAdded(RenderSVGText& renderer, RenderObject* child) final { renderer.subtreeChildWasAddedImplementation(child); }
    void subtreeChildWillBeRemoved(RenderSVGText& renderer, RenderObject* child, Vector<SVGTextLayoutAttributes*, 2>& affectedAttributes) final { renderer.subtreeChildWillBeRemovedImplementation(child, affectedAttributes); }
    void subtreeChildWasRemoved(RenderSVGText& renderer, const Vector<SVGTextLayoutAttributes*, 2>& affectedAttributes) final { renderer.subtreeChildWasRemovedImplementation(affectedAttributes); }
    void subtreeTextDidChange(RenderSVGText& renderer, RenderSVGInlineText* text) final { renderer.subtreeTextDidChangeImplementation(text); }
    void layout(RenderSVGText& renderer) final { renderer.layoutImplementation(); }
};

void installSVGTextLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SVGTextLayoutClient>(adoptRef(*new IntegratedSVGTextLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
