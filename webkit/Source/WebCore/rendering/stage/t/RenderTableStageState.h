// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 T. The typed table stage handles of one services context, and the lookups of the table renderers.
//
// The handles are shared by every table renderer of the context: a renderer resolves its services (the
// registry the base layer keeps) and takes the bundle of those services, so no table renderer grows and
// none allocates or removes anything when it first executes an operation or is destroyed. Each handle is
// a weak context plus a stable family slot, revoked when the owning service detaches; a renderer that is
// bound to another context resolves that context's bundle on its next request. The bundles are held in
// RenderTable.cpp, which also defines the lookups.

#include "RenderStageServices.h"
#include <wtf/FastMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

class RenderObject;
class RenderTableLayoutClient;
class RenderTablePaintClient;

struct RenderTableStageBundle {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(RenderTableStageBundle);
    explicit RenderTableStageBundle(RenderStageServices&); // Defined with the typed clients in RenderTable.cpp.
    WeakPtr<RenderStageServices> context;
    RenderStageFamilyHandle<RenderTableLayoutClient> layout;
    RenderStageFamilyHandle<RenderTablePaintClient> paint;
};

// The layout or paint family of the context renderer belongs to. Used by the forwarding members of
// RenderTable, RenderTableSection, RenderTableRow and RenderTableCell. The two that return a reference stop
// with a capability assertion when the service is missing; renderTableLayoutClientIfAvailable returns null
// instead, for the one request a tree without a layout service may make (the table's sizing strategy).
RenderTableLayoutClient* renderTableLayoutClientIfAvailable(const RenderObject& renderer);
RenderTableLayoutClient& renderTableLayoutClient(const RenderObject& renderer);
RenderTablePaintClient& renderTablePaintClient(const RenderObject& renderer);

} // namespace WebCore
