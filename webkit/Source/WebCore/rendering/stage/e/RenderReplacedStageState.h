// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 E. The typed stage handles of one services context, and the lookups of the replaced-content renderers (RenderReplaced, RenderImage, RenderWidget, RenderReplica).
//
// The handles are shared by every renderer of the context: a renderer resolves its services (the registry the base
// layer keeps) and takes the bundle of those services, so no renderer grew and none allocates or removes anything when
// it first executes an operation or is destroyed. Each handle is a weak context plus a stable family slot, revoked when
// the owning service detaches; a renderer that is bound to another context resolves that context's bundle on its next
// request. The bundles are held in RenderReplaced.cpp, which also defines the lookups.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderObject;
class RenderReplacedLayoutClient;
class RenderReplacedPaintClient;

struct RenderReplacedStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderReplacedStageBundle);
    explicit RenderReplacedStageBundle(RenderStageServices&); // Defined with the typed clients in RenderReplaced.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderReplacedLayoutClient> layout;
    RenderStageFamilyHandle<RenderReplacedPaintClient> paint;
};

// The layout or paint family of the context the renderer belongs to. Used by the forwarding members. The two that
// return a reference stop with a capability assertion when the service is missing; the IfAvailable ones return null
// instead, for the operations a tree with no such service may still reach.
RenderReplacedLayoutClient* renderReplacedLayoutClientIfAvailable(const RenderObject& renderer);
RenderReplacedPaintClient* renderReplacedPaintClientIfAvailable(const RenderObject& renderer);
RenderReplacedLayoutClient& renderReplacedLayoutClient(const RenderObject& renderer);
RenderReplacedPaintClient& renderReplacedPaintClient(const RenderObject& renderer);

} // namespace WebCore
