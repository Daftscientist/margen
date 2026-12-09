// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include <WebCore/FrameViewStageClients.h>
#include "RenderStageServices.h"
namespace WebCore {
static void installFrameViewStages(RenderStageServices& services, Document&)
{
    installFrameViewLayoutFamily(services);
    installFrameViewPaintFamily(services);
    installFrameViewStyleFamily(services);
}
// Compiled directly into each tool (never hidden in WebCore's thin archive): this registers only an
// immutable factory; every client is per document.
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installFrameViewStages);
    return true;
}();
} // namespace WebCore
