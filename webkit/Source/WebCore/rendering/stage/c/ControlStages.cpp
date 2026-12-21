// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 C1 and C2. Where the control renderers (rendertree) find the layout and paint families of their
// services context. The renderers' own files hold the forwarding members that call these.

#include "config.h"

#include <WebCore/ControlStageState.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/TextControlStageClients.h>
#include <wtf/NeverDestroyed.h>

namespace WebCore {

ControlStageBundle::ControlStageBundle(RenderStageServices& services)
    : context(services)
    , nativeLayout(services.family<NativeControlLayoutClient>())
    , nativePaint(services.family<NativeControlPaintClient>())
    , textLayout(services.family<TextControlLayoutClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
static ControlStageBundle& controlStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<ControlStageBundle>>> bundles;
    static ControlStageBundle* last = nullptr;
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
    bundles->append(makeUnique<ControlStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

NativeControlLayoutClient& nativeControlLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? controlStageBundle(*services).nativeLayout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "Native control layout capability is unavailable");
    return *client;
}

NativeControlPaintClient& nativeControlPaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? controlStageBundle(*services).nativePaint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "Native control paint capability is unavailable");
    return *client;
}

TextControlLayoutClient& textControlLayoutClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? controlStageBundle(*services).textLayout.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "Text control layout capability is unavailable");
    return *client;
}

} // namespace WebCore
