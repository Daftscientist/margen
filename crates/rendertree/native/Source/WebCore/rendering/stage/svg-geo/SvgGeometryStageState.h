// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1A and S2A. The typed stage handles of the SVG geometry renderers of one services context.
//
// The handles are shared by every SVG geometry renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so the renderers keep their size and
// no renderer allocates or removes anything when it first executes an operation or is destroyed. Each handle is
// a weak context plus a stable family slot, revoked when the owning service detaches; a renderer that is bound
// to another context resolves that context's bundle on its next request. Defined and held in SvgGeometryStages.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class SvgGeometryLayoutClient;
class SvgGeometryPaintClient;

struct SvgGeometryStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(SvgGeometryStageBundle);
    explicit SvgGeometryStageBundle(RenderStageServices&); // Defined with the typed clients in SvgGeometryStages.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<SvgGeometryLayoutClient> layout;
    RenderStageFamilyHandle<SvgGeometryPaintClient> paint;
};

// The family of the renderer's context. Executing a family operation without its service stops with a
// capability assertion: a required layout or paint operation is never replaced by a silent default. None of the
// tree half's own operations (creating, editing, traversing and destroying SVG renderers, style changes, bounding
// boxes, path queries and hit testing) calls one of them.
SvgGeometryLayoutClient& svgGeometryLayoutClient(const RenderObject&);
SvgGeometryPaintClient& svgGeometryPaintClient(const RenderObject&);

} // namespace WebCore
