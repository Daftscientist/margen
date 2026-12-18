// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 H. The typed RenderLayer stage handles of one services context.
//
// The handles are shared by every layer of the context: a layer resolves the services of its renderer (the
// registry the base layer keeps) and takes the bundle of those services, so RenderLayer keeps its size and
// no layer allocates or removes anything when it first executes an operation or is destroyed. Each handle
// is a weak context plus a stable family slot, revoked when the owning service detaches; a layer whose
// renderer is bound to another context resolves that context's bundle on its next request. Defined and
// held in RenderLayer.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderLayerCompositingClient;
class RenderLayerLayoutClient;
class RenderLayerPaintClient;

struct RenderLayerStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderLayerStageBundle);
    explicit RenderLayerStageBundle(RenderStageServices&); // Defined with the typed clients in RenderLayer.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderLayerLayoutClient> layout;
    RenderStageFamilyHandle<RenderLayerPaintClient> paint;
    RenderStageFamilyHandle<RenderLayerCompositingClient> compositing;
};

} // namespace WebCore
