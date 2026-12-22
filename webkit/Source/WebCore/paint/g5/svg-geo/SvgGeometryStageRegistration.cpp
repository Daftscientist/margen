// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installSvgGeometryLayoutFamily(RenderStageServices&);
void installSvgGeometryPaintFamily(RenderStageServices&);
static void installSvgGeometryStages(RenderStageServices& services, Document&)
{
    installSvgGeometryLayoutFamily(services);
    installSvgGeometryPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installSvgGeometryStages);
    return true;
}();
} // namespace WebCore
