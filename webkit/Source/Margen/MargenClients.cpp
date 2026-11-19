// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenClients.h"

#include <WebCore/Cursor.h>
#include <WebCore/FrameLoaderTypes.h>
#include <WebCore/MouseEventTypes.h>
#include <WebCore/NavigationAction.h>
#include <WebCore/ResourceRequest.h>
#include <wtf/text/CString.h>

namespace Margen {

using namespace WebCore;

FloatRect MargenChromeClient::windowRect() const
{
    int width = 0, height = 0;
    m_host.viewportSize(width, height);
    return FloatRect(0, 0, width, height);
}

void MargenChromeClient::invalidateContentsAndRootView(const IntRect& rect)
{
    const HostClient& client = m_host.hostClient();
    if (client.onInvalidate)
        client.onInvalidate(client.userData, m_host.pageId(), rect.x(), rect.y(), rect.width(), rect.height());
}

void MargenChromeClient::setCursor(const Cursor& cursor)
{
    const HostClient& client = m_host.hostClient();
    if (client.onCursorChange)
        client.onCursorChange(client.userData, m_host.pageId(), static_cast<int>(cursor.type()));
}

MargenFrameLoaderClient::MargenFrameLoaderClient(FrameLoader& frameLoader, ClientHost& host)
    : EmptyFrameLoaderClient(frameLoader)
    , m_host(host)
{
}

void MargenFrameLoaderClient::notify(const NavigationAction& action, const ResourceRequest& request, const char* target)
{
    const HostClient& client = m_host.hostClient();
    if (!client.onNavigate)
        return;
    // Only navigations caused by user input are reported. Script-less redirects (<meta http-equiv=refresh>)
    // carry no input event and are dropped: the engine ignores them (docs/API-PHASE1.md).
    if (!action.mouseEventData())
        return;

    NavigationRequest info;
    info.page = m_host.pageId();
    CString url = request.url().string().utf8();
    info.url = url.data();
    info.target = target;
    if (const auto& mouse = action.mouseEventData()) {
        if (mouse->shiftKey)
            info.modifiers |= ModShift;
        if (mouse->ctrlKey)
            info.modifiers |= ModCtrl;
        if (mouse->altKey)
            info.modifiers |= ModAlt;
        if (mouse->metaKey)
            info.modifiers |= ModMeta;
        switch (mouse->button) {
        case WebCore::MouseButton::Left:
            info.button = Margen::MouseButton::Left;
            break;
        case WebCore::MouseButton::Middle:
            info.button = Margen::MouseButton::Middle;
            break;
        case WebCore::MouseButton::Right:
            info.button = Margen::MouseButton::Right;
            break;
        default:
            break;
        }
        info.userInitiated = mouse->isTrusted;
    }
    client.onNavigate(client.userData, &info);
}

void MargenFrameLoaderClient::dispatchDecidePolicyForNavigationAction(const NavigationAction& action, const ResourceRequest& request, const ResourceResponse&, FormState*, const String&, std::optional<NavigationIdentifier>, std::optional<HitTestResult>&&, bool, NavigationUpgradeToHTTPSBehavior, SandboxFlags, PolicyDecisionMode, FramePolicyFunction&& function)
{
    notify(action, request, "_self");
    function(PolicyAction::Ignore);
}

void MargenFrameLoaderClient::dispatchDecidePolicyForNewWindowAction(const NavigationAction& action, const ResourceRequest& request, FormState*, const String& frameName, std::optional<HitTestResult>&&, FramePolicyFunction&& function)
{
    CString name = frameName.isEmpty() ? CString("_blank") : frameName.utf8();
    notify(action, request, name.data());
    function(PolicyAction::Ignore);
}

} // namespace Margen
