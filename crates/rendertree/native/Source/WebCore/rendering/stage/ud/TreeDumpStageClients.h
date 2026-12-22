// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 D. The typed operation family of the render tree dump.
//
// The dump (rendering/RenderTreeAsText.cpp, rendertree) writes the tree's geometry, style and dirty state,
// which are tree facts. What a layer's compositing backing looks like (its reasons for compositing, bounds,
// whether it draws content, whether it paints into a composited ancestor) is the compositor's state, so
// the dump asks the paint stage for that one line. A layer has a backing only if a paint service made it,
// so the request is made only for a composited layer and the service is there.

#include "RenderStageServices.h"
#include <wtf/text/TextStream.h>

namespace WebCore {

class RenderLayer;

class RenderTreeDumpPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // Writes " (composited <reasons>, bounds=..., drawsContent=..., paints into ancestor=...)" for a composited layer.
    virtual void writeCompositedLayerState(TextStream&, const RenderLayer&) = 0;
};

void installRenderTreeDumpPaintFamily(RenderStageServices&);

} // namespace WebCore
