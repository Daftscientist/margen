// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderGridLayoutFamily(RenderStageServices&);
void installRenderGridPaintFamily(RenderStageServices&);
static void installRenderGridStages(RenderStageServices& services, Document&)
{
    installRenderGridLayoutFamily(services);
    installRenderGridPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderGridStages);
    return true;
}();
} // namespace WebCore
