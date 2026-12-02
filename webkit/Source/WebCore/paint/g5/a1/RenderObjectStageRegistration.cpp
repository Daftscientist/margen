// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderObjectLayoutFamily(RenderStageServices&);
void installRenderObjectPaintFamily(RenderStageServices&);
static void installRenderObjectStages(RenderStageServices& services, Document&)
{
    installRenderObjectLayoutFamily(services);
    installRenderObjectPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installRenderObjectStages);
    return true;
}();
} // namespace WebCore
