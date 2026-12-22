// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1B and S2B. The typed stage handles of one services context for the SVG resource renderers, and the lookups the renderers use.
//
// The handles are shared by every such renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so no renderer grows and none
// allocates or removes anything when it first executes an operation or is destroyed. Each handle is a weak
// context plus a stable family slot, revoked when the owning service detaches; a renderer that is bound to
// another context resolves that context's bundle on its next request. The bundles are held in
// rendering/stage/svg-res/SVGStages.cpp, which also defines the lookups.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderObject;
class SVGResourceLayoutClient;
class SVGResourcePaintClient;

struct SVGResourceStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(SVGResourceStageBundle);
    explicit SVGResourceStageBundle(RenderStageServices&); // Defined with the typed clients in SVGStages.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<SVGResourceLayoutClient> layout;
    RenderStageFamilyHandle<SVGResourcePaintClient> paint;
};

// The layout or paint family of the context the renderer belongs to. Executing a family operation without its
// service stops with a capability assertion: a required layout or paint operation is never replaced by a
// silent default. None of the tree half's own operations (creating, styling, editing, traversing and
// destroying these renderers) calls one of them.
SVGResourceLayoutClient& svgResourceLayoutClient(const RenderObject&);
SVGResourcePaintClient& svgResourcePaintClient(const RenderObject&);

} // namespace WebCore
