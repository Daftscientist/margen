// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 modern (L3). The typed LineLayout stage handle of one services context.
//
// The handle is shared by every LineLayout of the context: a request resolves the services of the
// block the lines belong to and takes the bundle of those services, so no LineLayout and no renderer
// allocates or removes anything. The handle is a weak context plus a stable family slot, revoked when
// the layout service detaches. Defined and held in
// layout/integration/inline/LayoutIntegrationLineLayout.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class LineLayoutLayoutClient;

struct LineLayoutStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(LineLayoutStageBundle);
    explicit LineLayoutStageBundle(RenderStageServices&); // Defined with the typed client lookup in LayoutIntegrationLineLayout.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<LineLayoutLayoutClient> layout;
};

} // namespace WebCore
