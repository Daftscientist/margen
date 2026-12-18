// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderBlockLayoutFamily(RenderStageServices&);
void installRenderBlockPaintFamily(RenderStageServices&);
static void installRenderBlockStages(RenderStageServices& services, Document&)
{
    installRenderBlockLayoutFamily(services);
    installRenderBlockPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderBlockStages);
    return true;
}();
} // namespace WebCore
