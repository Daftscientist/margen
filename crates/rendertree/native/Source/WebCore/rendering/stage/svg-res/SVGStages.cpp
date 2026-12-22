// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1B, S1C and S2B. Where the SVG resource and text renderers (rendertree) find the layout and paint families of their
// services context. The renderers' own files hold the forwarding members that call these.

#include "config.h"

#include <WebCore/SVGResourceStageState.h>
#include <WebCore/SVGResourceStageClients.h>
#include <WebCore/SVGTextStageState.h>
#include <WebCore/SVGTextStageClients.h>
#include <wtf/NeverDestroyed.h>

namespace WebCore {

SVGResourceStageBundle::SVGResourceStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<SVGResourceLayoutClient>())
    , paint(services.family<SVGResourcePaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static SVGResourceStageBundle& svgResourceStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<SVGResourceStageBundle>>> bundles;
    static SVGResourceStageBundle* last = nullptr;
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
    bundles->append(makeUnique<SVGResourceStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

SVGResourceLayoutClient& svgResourceLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgResourceStageBundle(*services).layout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG resource layout capability is unavailable");
    return *client;
}

SVGResourcePaintClient& svgResourcePaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgResourceStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG resource paint capability is unavailable");
    return *client;
}

SVGTextStageBundle::SVGTextStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<SVGTextLayoutClient>())
    , paint(services.family<SVGTextPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static SVGTextStageBundle& svgTextStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<SVGTextStageBundle>>> bundles;
    static SVGTextStageBundle* last = nullptr;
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
    bundles->append(makeUnique<SVGTextStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

SVGTextLayoutClient& svgTextLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgTextStageBundle(*services).layout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG text layout capability is unavailable");
    return *client;
}

SVGTextPaintClient& svgTextPaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? svgTextStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "SVG text paint capability is unavailable");
    return *client;
}

} // namespace WebCore
