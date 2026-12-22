// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 U and D. Where the render tree builder and the render tree dump (rendertree) find the layout and
// paint families of their services context. The builder's and the dump's own files hold the callers.

#include "config.h"

#include "RenderLayer.h"
#include "RenderObject.h"
#include <WebCore/TreeBuilderStageClients.h>
#include <WebCore/TreeDumpStageClients.h>
#include <WebCore/TreeStageState.h>
#include <wtf/NeverDestroyed.h>

namespace WebCore {

TreeStageBundle::TreeStageBundle(RenderStageServices& services)
    : context(services)
    , builderLayout(services.family<RenderTreeBuilderLayoutClient>())
    , dumpPaint(services.family<RenderTreeDumpPaintClient>())
{
}

// The typed clients are shared by the callers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the caller's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static TreeStageBundle& treeStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<TreeStageBundle>>> bundles;
    static TreeStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<TreeStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

RenderTreeBuilderLayoutClient& renderTreeBuilderLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? treeStageBundle(*services).builderLayout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "Render tree builder layout capability is unavailable");
    return *client;
}

RenderTreeDumpPaintClient& renderTreeDumpPaintClient(const RenderLayer& layer)
{
    auto* services = renderStageServices(layer.renderer());
    auto* client = services ? treeStageBundle(*services).dumpPaint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "Render tree dump paint capability is unavailable");
    return *client;
}

} // namespace WebCore
