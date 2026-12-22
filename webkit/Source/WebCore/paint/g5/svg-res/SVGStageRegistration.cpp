// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installSVGResourceLayoutFamily(RenderStageServices&);
void installSVGResourcePaintFamily(RenderStageServices&);
void installSVGTextLayoutFamily(RenderStageServices&);
void installSVGTextPaintFamily(RenderStageServices&);
static void installSVGStages(RenderStageServices& services, Document&)
{
    installSVGResourceLayoutFamily(services);
    installSVGResourcePaintFamily(services);
    installSVGTextLayoutFamily(services);
    installSVGTextPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installSVGStages);
    return true;
}();
} // namespace WebCore
