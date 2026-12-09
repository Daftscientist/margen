// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B1. Per-renderer cache of the typed RenderBox stage handles.
//
// RenderBox.cpp keeps these in a table keyed by the renderer, not in the renderer itself, so
// RenderBox and every renderer kind derived from it keep their size (SameSizeAsRenderBox). The
// handles own no renderer and no upper object: each is a weak context plus a stable family slot,
// revoked when the owning service detaches. Each family binds on its own first execution request.

#include "RenderStageServices.h"
#include <optional>
#include <wtf/FastMalloc.h>

namespace WebCore {

class RenderBoxLayoutClient;
class RenderBoxPaintClient;

struct RenderBoxStageState {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderBoxStageState);
    std::optional<RenderStageFamilyHandle<RenderBoxLayoutClient>> layout;
    std::optional<RenderStageFamilyHandle<RenderBoxPaintClient>> paint;
    // Defined with the typed clients in RenderBox.cpp.
    void bindLayout(RenderStageServices&);
    void bindPaint(RenderStageServices&);
};

} // namespace WebCore
