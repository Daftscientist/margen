// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderLayerScrollableAreaLayoutFamily(RenderStageServices&);
void installRenderLayerScrollableAreaPaintFamily(RenderStageServices&);
static void installRenderLayerScrollableAreaStages(RenderStageServices& services, Document&)
{
    installRenderLayerScrollableAreaLayoutFamily(services);
    installRenderLayerScrollableAreaPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderLayerScrollableAreaStages);
    return true;
}();
} // namespace WebCore
