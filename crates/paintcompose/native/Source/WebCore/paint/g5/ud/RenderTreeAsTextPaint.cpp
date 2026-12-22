/*
 * Copyright (C) 2004-2017 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// The paint half of the render tree dump (G5 D): the line that describes a composited layer's backing. The
// dump (rendering/RenderTreeAsText.cpp, rendertree) writes the tree's geometry, style and dirty state and
// asks this half for what only the compositor knows. The statement below moved here unchanged from
// writeLayerUsingGeometryType; the integrated paint family that reaches it is at the end of this file.

#include "config.h"

#include "GraphicsLayer.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include <WebCore/TreeDumpStageClients.h>
#include <wtf/RefCounted.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

static void writeCompositedLayerState(TextStream& ts, const RenderLayer& layer)
{
    ts << " (composited "_s << layer.compositor().reasonsForCompositing(layer)
        << ", bounds=" << layer.backing()->compositedBounds()
        << ", drawsContent=" << layer.backing()->graphicsLayer()->drawsContent()
        << ", paints into ancestor=" << layer.backing()->paintsIntoCompositedAncestor() << ")";
}

// The integrated paint family of the render tree dump: the operation runs the original statement.
class IntegratedRenderTreeDumpPaint final : public RenderTreeDumpPaintClient, public RefCounted<IntegratedRenderTreeDumpPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the callers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void writeCompositedLayerState(TextStream& ts, const RenderLayer& layer) final { WebCore::writeCompositedLayerState(ts, layer); }
};

void installRenderTreeDumpPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderTreeDumpPaintClient>(adoptRef(*new IntegratedRenderTreeDumpPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
