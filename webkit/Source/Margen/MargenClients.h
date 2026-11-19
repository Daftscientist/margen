// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <WebCore/EmptyClients.h>
#include <WebCore/EmptyFrameLoaderClient.h>

namespace Margen {

// What the WebCore clients need from the page that owns them.
class ClientHost {
public:
    virtual ~ClientHost() = default;
    virtual PageId pageId() const = 0;
    virtual const HostClient& hostClient() const = 0;
    virtual void viewportSize(int& width, int& height) const = 0;
};

// Starts from WebCore's do-nothing chrome client and forwards what the host cares about.
class MargenChromeClient final : public WebCore::EmptyChromeClient {
public:
    explicit MargenChromeClient(ClientHost& host)
        : m_host(host)
    {
    }

    WebCore::FloatRect windowRect() const override;
    void invalidateContentsAndRootView(const WebCore::IntRect&) override;
    void setCursor(const WebCore::Cursor&) override;

private:
    ClientHost& m_host;
};

// Starts from WebCore's do-nothing frame loader client and turns navigation requests into host callbacks.
// The engine never navigates by itself: every policy decision answers "ignore" after notifying the host.
class MargenFrameLoaderClient final : public WebCore::EmptyFrameLoaderClient {
public:
    MargenFrameLoaderClient(WebCore::FrameLoader&, ClientHost&);

    void dispatchDecidePolicyForNavigationAction(const WebCore::NavigationAction&, const WebCore::ResourceRequest&, const WebCore::ResourceResponse& redirectResponse, WebCore::FormState*, const String&, std::optional<WebCore::NavigationIdentifier>, std::optional<WebCore::HitTestResult>&&, bool, WebCore::NavigationUpgradeToHTTPSBehavior, WebCore::SandboxFlags, WebCore::PolicyDecisionMode, WebCore::FramePolicyFunction&&);
    void dispatchDecidePolicyForNewWindowAction(const WebCore::NavigationAction&, const WebCore::ResourceRequest&, WebCore::FormState*, const String& frameName, std::optional<WebCore::HitTestResult>&&, WebCore::FramePolicyFunction&&);

private:
    void notify(const WebCore::NavigationAction&, const WebCore::ResourceRequest&, const char* target);

    ClientHost& m_host;
};

} // namespace Margen
