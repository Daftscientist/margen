// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 U and D. The typed stage handles of the tree builder and the tree dump of one services context.
//
// The handles are shared by everything in the context that asks: a caller resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so no renderer grows and nothing
// allocates or is removed when a family is first used. Each handle is a weak context plus a stable family
// slot, revoked when the owning service detaches; a caller bound to another context resolves that
// context's bundle on its next request. Defined and held in TreeStages.cpp.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderLayer;
class RenderObject;
class RenderTreeBuilderLayoutClient;
class RenderTreeDumpPaintClient;

struct TreeStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(TreeStageBundle);
    explicit TreeStageBundle(RenderStageServices&);
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderTreeBuilderLayoutClient> builderLayout;
    RenderStageFamilyHandle<RenderTreeDumpPaintClient> dumpPaint;
};

// The layout family of the context `renderer` belongs to. Stops with a capability assertion when the
// service is missing: the caller has already checked that layout was installed.
RenderTreeBuilderLayoutClient& renderTreeBuilderLayoutClient(const RenderObject& renderer);
// The paint family of the context a composited layer belongs to (a layer is composited only by a paint service).
RenderTreeDumpPaintClient& renderTreeDumpPaintClient(const RenderLayer&);

} // namespace WebCore
