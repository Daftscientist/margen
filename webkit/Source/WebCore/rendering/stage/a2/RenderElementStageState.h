// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 A2. Per-renderer cache of the typed RenderElement stage handles.
//
// RenderElement.cpp keeps these in a table keyed by the renderer, not in the renderer itself, so
// RenderElement and every renderer kind keep their size. This header is light on purpose: it
// names the typed clients by forward declaration only. The handles own no renderer and no
// upper object: each is a weak context plus a stable family slot, revoked when
// the owning service detaches (see the lifecycle hooks in the family
// implementations). The state is created on the first execution request, so a
// renderer that never executes a stage operation allocates nothing and has no entry.

#include "RenderStageServices.h"
#include <optional>
#include <wtf/FastMalloc.h>

namespace WebCore {

class RenderElementLayoutClient;
class RenderElementPaintClient;
class RenderElementStyleClient;

struct RenderElementStageState {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderElementStageState);
    std::optional<RenderStageFamilyHandle<RenderElementLayoutClient>> layout;
    std::optional<RenderStageFamilyHandle<RenderElementPaintClient>> paint;
    std::optional<RenderStageFamilyHandle<RenderElementStyleClient>> style;
    // Each family binds on its own first execution request, so an operation pays for the one
    // family it uses. Defined with the typed clients in RenderElement.cpp.
    void bindLayout(RenderStageServices&);
    void bindPaint(RenderStageServices&);
    void bindStyle(RenderStageServices&);
};

} // namespace WebCore
