// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderBoxLayoutFamily(RenderStageServices&);
void installRenderBoxPaintFamily(RenderStageServices&);
static void installRenderBoxStages(RenderStageServices& services, Document&)
{
    installRenderBoxLayoutFamily(services);
    installRenderBoxPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderBoxStages);
    return true;
}();
} // namespace WebCore
