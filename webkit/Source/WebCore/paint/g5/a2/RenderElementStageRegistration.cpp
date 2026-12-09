// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderElementLayoutFamily(RenderStageServices&);
void installRenderElementPaintFamily(RenderStageServices&);
void installRenderElementStyleFamily(RenderStageServices&);
static void installRenderElementStages(RenderStageServices& services, Document&)
{
    installRenderElementLayoutFamily(services);
    installRenderElementPaintFamily(services);
    installRenderElementStyleFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderElementStages);
    return true;
}();
} // namespace WebCore
