// SPDX-License-Identifier: LGPL-2.1-or-later
// G5 modern (L3): installs the layout family of LayoutIntegration::LineLayout when the integrated
// engine attaches its stages to a document's render tree. The line layout has no paint family: its one
// paint member, LineLayout::paint, is called by paint code only.
#include "config.h"
#include "RenderStageServices.h"
namespace WebCore {
void installLineLayoutLayoutFamily(RenderStageServices&);
static void installModernLayoutStages(RenderStageServices& services, Document&)
{
    installLineLayoutLayoutFamily(services);
}
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installModernLayoutStages);
    return true;
}();
} // namespace WebCore
