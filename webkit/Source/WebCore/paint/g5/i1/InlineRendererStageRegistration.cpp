// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installInlineRendererLayoutFamily(RenderStageServices&);
void installInlineRendererPaintFamily(RenderStageServices&);
static void installInlineRendererStages(RenderStageServices& services, Document&)
{
    installInlineRendererLayoutFamily(services);
    installInlineRendererPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installInlineRendererStages);
    return true;
}();
} // namespace WebCore
