// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installSVGTextLayoutFamily(RenderStageServices&);
void installSVGTextPaintFamily(RenderStageServices&);
static void installSVGStages(RenderStageServices& services, Document&)
{
    installSVGTextLayoutFamily(services);
    installSVGTextPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installSVGStages);
    return true;
}();
} // namespace WebCore
