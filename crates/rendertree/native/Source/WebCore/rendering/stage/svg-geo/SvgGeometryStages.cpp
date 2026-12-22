// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1A and S2A. Where the SVG geometry renderers (rendertree) find the layout and paint families of their
// services context. The renderers' own files hold the forwarding members that call these.

#include "config.h"

#include <WebCore/SvgGeometryStageClients.h>
#include <WebCore/SvgGeometryStageState.h>
#include <wtf/NeverDestroyed.h>

namespace WebCore {

SvgGeometryStageBundle::SvgGeometryStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<SvgGeometryLayoutClient>())
    , paint(services.family<SvgGeometryPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static SvgGeometryStageBundle& svgGeometryStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<SvgGeometryStageBundle>>> bundles;
    static SvgGeometryStageBundle* last = nullptr;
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
    bundles->append(makeUnique<SvgGeometryStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

SvgGeometryLayoutClient& svgGeometryLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgGeometryStageBundle(*services).layout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG geometry layout capability is unavailable");
    return *client;
}

SvgGeometryPaintClient& svgGeometryPaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgGeometryStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG geometry paint capability is unavailable");
    return *client;
}

} // namespace WebCore
