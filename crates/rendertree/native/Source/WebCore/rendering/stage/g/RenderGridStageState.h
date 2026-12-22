// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 G. The typed RenderGrid stage handles of one services context.
//
// The handles are shared by every renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so RenderGrid keeps its size
// and no renderer allocates or removes anything when it first executes an operation or is destroyed.
// Each handle is a weak context plus a stable family slot, revoked when the owning service detaches; a
// renderer that is bound to another context resolves that context's bundle on its next request.
// Defined and held in RenderGrid.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderGridLayoutClient;
class RenderGridPaintClient;

struct RenderGridStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderGridStageBundle);
    explicit RenderGridStageBundle(RenderStageServices&); // Defined with the typed clients in RenderGrid.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderGridLayoutClient> layout;
    RenderStageFamilyHandle<RenderGridPaintClient> paint;
};

} // namespace WebCore
