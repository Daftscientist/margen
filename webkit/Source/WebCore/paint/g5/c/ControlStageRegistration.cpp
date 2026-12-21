// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installNativeControlLayoutFamily(RenderStageServices&);
void installNativeControlPaintFamily(RenderStageServices&);
void installTextControlLayoutFamily(RenderStageServices&);
static void installControlStages(RenderStageServices& services, Document&)
{
    installNativeControlLayoutFamily(services);
    installNativeControlPaintFamily(services);
    installTextControlLayoutFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installControlStages);
    return true;
}();
} // namespace WebCore
