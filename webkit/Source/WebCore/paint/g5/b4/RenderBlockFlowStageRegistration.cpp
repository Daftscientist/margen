// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderBlockFlowLayoutFamily(RenderStageServices&);
void installRenderBlockFlowPaintFamily(RenderStageServices&);
static void installRenderBlockFlowStages(RenderStageServices& services, Document&)
{
    installRenderBlockFlowLayoutFamily(services);
    installRenderBlockFlowPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderBlockFlowStages);
    return true;
}();
} // namespace WebCore
