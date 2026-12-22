// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B1. The typed RenderBox stage handles of one services context.
//
// The handles are shared by every renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so RenderBox keeps its size
// (SameSizeAsRenderBox) and no renderer allocates or removes anything when it first executes an
// operation or is destroyed. Each handle is a weak context plus a stable family slot, revoked when
// the owning service detaches; a renderer that is bound to another context resolves that context's
// bundle on its next request. Defined and held in RenderBox.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderBoxLayoutClient;
class RenderBoxPaintClient;

struct RenderBoxStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderBoxStageBundle);
    explicit RenderBoxStageBundle(RenderStageServices&); // Defined with the typed clients in RenderBox.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderBoxLayoutClient> layout;
    RenderStageFamilyHandle<RenderBoxPaintClient> paint;
};

} // namespace WebCore
