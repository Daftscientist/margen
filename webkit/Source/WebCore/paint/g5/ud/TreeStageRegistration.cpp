// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "RenderStageServices.h"
#include <WebCore/TreeBuilderStageClients.h>
#include <WebCore/TreeDumpStageClients.h>
namespace WebCore {
static void installTreeStages(RenderStageServices& services, Document&)
{
    installRenderTreeBuilderLayoutFamily(services);
    installRenderTreeDumpPaintFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installTreeStages);
    return true;
}();
} // namespace WebCore
