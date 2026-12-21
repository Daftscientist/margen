// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderFragmentLayoutFamily(RenderStageServices&);
void installRenderFragmentPaintFamily(RenderStageServices&);
static void installRenderFragmentStages(RenderStageServices& services, Document&)
{
    installRenderFragmentLayoutFamily(services);
    installRenderFragmentPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderFragmentStages);
    return true;
}();
} // namespace WebCore
