// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderBoxModelLayoutFamily(RenderStageServices&);
void installRenderBoxModelPaintFamily(RenderStageServices&);
static void installRenderBoxModelStages(RenderStageServices& services, Document&)
{
    installRenderBoxModelLayoutFamily(services);
    installRenderBoxModelPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderBoxModelStages);
    return true;
}();
} // namespace WebCore
