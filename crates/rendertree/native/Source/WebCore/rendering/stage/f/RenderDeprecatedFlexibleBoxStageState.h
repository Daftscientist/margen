// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 F. The typed RenderDeprecatedFlexibleBox stage handle of one services context.
//
// The handle is shared by every renderer of the context, as RenderFlexibleBoxStageBundle's are: no
// renderer allocates or removes anything, and the handle is revoked when the layout service detaches.
// Defined and held in RenderDeprecatedFlexibleBox.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderDeprecatedFlexibleBoxLayoutClient;

struct RenderDeprecatedFlexibleBoxStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderDeprecatedFlexibleBoxStageBundle);
    explicit RenderDeprecatedFlexibleBoxStageBundle(RenderStageServices&); // Defined with the typed client in RenderDeprecatedFlexibleBox.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderDeprecatedFlexibleBoxLayoutClient> layout;
};

} // namespace WebCore
