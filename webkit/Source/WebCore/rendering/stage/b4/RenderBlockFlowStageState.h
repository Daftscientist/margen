// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B4. The typed RenderBlockFlow and RenderLayoutState stage handles of one services context.
//
// The handles are shared by every renderer of the context: a renderer resolves its services (the registry
// the base layer keeps) and takes the bundle of those services, so RenderBlockFlow keeps its size and no
// renderer allocates or removes anything when it first executes an operation or is destroyed. Each handle is
// a weak context plus a stable family slot, revoked when the owning service detaches; a renderer that is
// bound to another context resolves that context's bundle on its next request. The block-flow bundle is
// defined and held in RenderBlockFlow.cpp, the layout-state bundle in RenderLayoutState.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderBlockFlowLayoutClient;
class RenderBlockFlowPaintClient;
class RenderLayoutStateClient;

struct RenderBlockFlowStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderBlockFlowStageBundle);
    explicit RenderBlockFlowStageBundle(RenderStageServices&); // Defined with the typed clients in RenderBlockFlow.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderBlockFlowLayoutClient> layout;
    RenderStageFamilyHandle<RenderBlockFlowPaintClient> paint;
};

struct RenderLayoutStateStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderLayoutStateStageBundle);
    explicit RenderLayoutStateStageBundle(RenderStageServices&); // Defined with the typed client in RenderLayoutState.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderLayoutStateClient> layoutState;
};

} // namespace WebCore
