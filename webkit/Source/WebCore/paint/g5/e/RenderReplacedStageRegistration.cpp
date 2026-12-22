// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderReplacedLayoutFamily(RenderStageServices&);
void installRenderReplacedPaintFamily(RenderStageServices&);
static void installRenderReplacedStages(RenderStageServices& services, Document&)
{
    installRenderReplacedLayoutFamily(services);
    installRenderReplacedPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderReplacedStages);
    return true;
}();
} // namespace WebCore
