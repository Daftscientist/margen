// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderTableLayoutFamily(RenderStageServices&);
void installRenderTablePaintFamily(RenderStageServices&);
static void installRenderTableStages(RenderStageServices& services, Document&)
{
    installRenderTableLayoutFamily(services);
    installRenderTablePaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderTableStages);
    return true;
}();
} // namespace WebCore
