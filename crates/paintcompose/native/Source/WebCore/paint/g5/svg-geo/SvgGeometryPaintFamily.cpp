// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1A and S2A. The integrated paint family of the SVG geometry renderers: each operation runs the original
// body, the private <name>Implementation member of the renderer, which is defined next to this file in the paint
// half of that renderer (RenderSVG...Paint.cpp).

#include "config.h"

#include "LegacyRenderSVGContainer.h"
#include "LegacyRenderSVGEllipse.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGPath.h"
#include "LegacyRenderSVGRect.h"
#include "LegacyRenderSVGRoot.h"
#include "LegacyRenderSVGShape.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "RenderSVGContainer.h"
#include "RenderSVGEllipse.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGImage.h"
#include "RenderSVGPath.h"
#include "RenderSVGRect.h"
#include "RenderSVGRoot.h"
#include "RenderSVGShape.h"
#include "SVGRenderSupport.h"
#include <WebCore/SvgGeometryStageClients.h>

namespace WebCore {

class IntegratedSvgGeometryPaint final : public SvgGeometryPaintClient, public RefCounted<IntegratedSvgGeometryPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void applyStrokeStyle(const RenderElement& renderer, GraphicsContext& context) final { SVGRenderSupport::applyStrokeStyleToContext(context, renderer.style(), renderer); }

    void paint(RenderSVGContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void fillShape(const RenderSVGEllipse& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const RenderSVGEllipse& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }

    void paint(RenderSVGForeignObject& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void paint(RenderSVGImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void strokeShape(const RenderSVGPath& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }
    void drawMarkers(RenderSVGPath& renderer, PaintInfo& paintInfo) final { renderer.drawMarkersImplementation(paintInfo); }

    void fillShape(const RenderSVGRect& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const RenderSVGRect& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }

    void paint(RenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintObject(RenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintObjectImplementation(paintInfo, paintOffset); }

    void fillShape(const RenderSVGShape& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const RenderSVGShape& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }
    void paint(RenderSVGShape& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void paint(LegacyRenderSVGContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void fillShape(const LegacyRenderSVGEllipse& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const LegacyRenderSVGEllipse& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }

    void paint(LegacyRenderSVGForeignObject& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void paint(LegacyRenderSVGImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void strokeShape(const LegacyRenderSVGPath& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }
    void drawMarkers(LegacyRenderSVGPath& renderer, PaintInfo& paintInfo) final { renderer.drawMarkersImplementation(paintInfo); }

    void fillShape(const LegacyRenderSVGRect& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const LegacyRenderSVGRect& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }

    void paintReplaced(LegacyRenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintReplacedImplementation(paintInfo, paintOffset); }

    void fillShape(const LegacyRenderSVGShape& renderer, GraphicsContext& context) final { renderer.fillShapeImplementation(context); }
    void strokeShape(const LegacyRenderSVGShape& renderer, GraphicsContext& context) final { renderer.strokeShapeImplementation(context); }
    void paint(LegacyRenderSVGShape& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void applyViewportClip(LegacyRenderSVGViewportContainer& renderer, PaintInfo& paintInfo) final { renderer.applyViewportClipImplementation(paintInfo); }
    void paint(LegacyRenderSVGViewportContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
};

void installSvgGeometryPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SvgGeometryPaintClient>(adoptRef(*new IntegratedSvgGeometryPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
