// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 Q. The typed stage handles of one services context, and the lookups of the scrollable area of a layer (RenderLayerScrollableArea).
//
// The handles are shared by every renderer of the context: a renderer resolves its services (the registry the base
// layer keeps) and takes the bundle of those services, so no renderer grew and none allocates or removes anything when
// it first executes an operation or is destroyed. Each handle is a weak context plus a stable family slot, revoked when
// the owning service detaches; a renderer that is bound to another context resolves that context's bundle on its next
// request. The bundles are held in RenderLayerScrollableArea.cpp, which also defines the lookups.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderObject;
class RenderLayerScrollableAreaLayoutClient;
class RenderLayerScrollableAreaPaintClient;

struct RenderLayerScrollableAreaStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderLayerScrollableAreaStageBundle);
    explicit RenderLayerScrollableAreaStageBundle(RenderStageServices&); // Defined with the typed clients in RenderLayerScrollableArea.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderLayerScrollableAreaLayoutClient> layout;
    RenderStageFamilyHandle<RenderLayerScrollableAreaPaintClient> paint;
};

// The layout or paint family of the context the renderer belongs to. Used by the forwarding members. The two that
// return a reference stop with a capability assertion when the service is missing; the IfAvailable ones return null
// instead, for the operations a tree with no such service may still reach.
RenderLayerScrollableAreaLayoutClient* renderLayerScrollableAreaLayoutClientIfAvailable(const RenderObject& renderer);
RenderLayerScrollableAreaPaintClient* renderLayerScrollableAreaPaintClientIfAvailable(const RenderObject& renderer);
RenderLayerScrollableAreaLayoutClient& renderLayerScrollableAreaLayoutClient(const RenderObject& renderer);
RenderLayerScrollableAreaPaintClient& renderLayerScrollableAreaPaintClient(const RenderObject& renderer);

} // namespace WebCore
