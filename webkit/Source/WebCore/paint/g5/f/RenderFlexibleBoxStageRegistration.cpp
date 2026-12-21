// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installRenderFlexibleBoxLayoutFamily(RenderStageServices&);
void installRenderFlexibleBoxPaintFamily(RenderStageServices&);
void installRenderDeprecatedFlexibleBoxLayoutFamily(RenderStageServices&);
static void installFlexStages(RenderStageServices& services, Document&)
{
    installRenderFlexibleBoxLayoutFamily(services);
    installRenderFlexibleBoxPaintFamily(services);
    installRenderDeprecatedFlexibleBoxLayoutFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installFlexStages);
    return true;
}();
} // namespace WebCore
