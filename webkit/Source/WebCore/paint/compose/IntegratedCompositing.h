// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// paintcompose, `compositing` part: the compositing client that the integrated engine installs.
//
// It implements PaintCompositingClient (paint/compose/PaintCompositingClient.h) on top of RenderLayerCompositor,
// RenderLayerBacking and the page's TiledBacking, and owns each RenderView's compositor. The paint bodies in
// paint/g5/** reach these classes only through that interface, so a program that paints without compositing
// does not link this file or the GPU layer code behind it.

namespace WebCore {

class Document;
class RenderStageServices;

// Installs the compositing client into one render tree's services. Its signature is that of an
// IntegratedRenderStageInstaller, so the composition root registers it with registerIntegratedRenderStageInstaller().
void installIntegratedCompositing(RenderStageServices&, Document&);

} // namespace WebCore
