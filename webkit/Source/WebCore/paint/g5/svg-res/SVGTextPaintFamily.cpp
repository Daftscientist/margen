// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1C. The integrated paint family of the SVG text renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the paint
// half of that renderer (<Renderer>Paint.cpp).

#include "config.h"

#include "RenderSVGText.h"
#include <WebCore/SVGTextStageClients.h>

namespace WebCore {

class IntegratedSVGTextPaint final : public SVGTextPaintClient, public RefCounted<IntegratedSVGTextPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paint(RenderSVGText& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintInlineChildren(RenderSVGText& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintInlineChildrenImplementation(paintInfo, paintOffset); }
};

void installSVGTextPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SVGTextPaintClient>(adoptRef(*new IntegratedSVGTextPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
