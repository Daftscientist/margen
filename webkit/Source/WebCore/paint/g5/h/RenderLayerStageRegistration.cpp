// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderLayerLayoutFamily(RenderStageServices&);
void installRenderLayerPaintFamily(RenderStageServices&);
void installRenderLayerCompositingFamily(RenderStageServices&);
static void installRenderLayerStages(RenderStageServices& services, Document&)
{
    installRenderLayerLayoutFamily(services);
    installRenderLayerPaintFamily(services);
    installRenderLayerCompositingFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderLayerStages);
    return true;
}();
} // namespace WebCore
