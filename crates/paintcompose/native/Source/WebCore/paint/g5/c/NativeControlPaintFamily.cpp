// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 C1. The integrated paint family of the native control renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the paint
// half of that renderer (RenderXPaint.cpp).

#include "config.h"

#include "RenderFileUploadControl.h"
#include "GraphicsContext.h"
#include "RenderListBox.h"
#include "RenderListItem.h"
#include "RenderListMarker.h"
#include "RenderScrollbarPart.h"
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

class IntegratedNativeControlPaint final : public NativeControlPaintClient, public RefCounted<IntegratedNativeControlPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paintObject(RenderFileUploadControl& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintObjectImplementation(paintInfo, paintOffset); }
    void paintObject(RenderListBox& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintObjectImplementation(paintInfo, paintOffset); }
    void paint(RenderListItem& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paint(RenderListMarker& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintIntoRect(RenderScrollbarPart& renderer, GraphicsContext& graphicsContext, const LayoutPoint& paintOffset, const LayoutRect& rect) final { renderer.paintIntoRectImplementation(graphicsContext, paintOffset, rect); }
};

void installNativeControlPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<NativeControlPaintClient>(adoptRef(*new IntegratedNativeControlPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
