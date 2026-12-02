// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <WebCore/EmbeddingHost.h>
#include <WebCore/EmptyClients.h>
#include <WebCore/EmptyFrameLoaderClient.h>
#include <WebCore/VisitedLinkStore.h>
#include <functional>
#include <string>
#include <vector>

namespace Margen {

#if MARGEN_INTERACTION
using PickerSpec = WebCore::PickerSpec;
using PendingPicker = WebCore::PendingPicker;
#endif

// What the WebCore clients need from the page that owns them: the page runtime's embedding contract.
using ClientHost = WebCore::EmbeddingHost;

// Starts from WebCore's do-nothing chrome client and forwards what the host cares about.
class MargenChromeClient final : public WebCore::EmptyChromeClient {
public:
    explicit MargenChromeClient(ClientHost& host)
        : m_host(host)
    {
    }

    WebCore::FloatRect windowRect() const override;
    void invalidateContentsAndRootView(const WebCore::IntRect&) override;
#if MARGEN_INTERACTION
    void setCursor(const WebCore::Cursor&) override;

    void elementDidFocus(WebCore::Element&, const WebCore::FocusOptions&) override;
    void elementDidBlur(WebCore::Element&) override;

    RefPtr<WebCore::PopupMenu> createPopupMenu(WebCore::PopupMenuClient&) const override;
    RefPtr<WebCore::ColorChooser> createColorChooser(WebCore::ColorChooserClient&, const WebCore::Color&) override;
    RefPtr<WebCore::DateTimeChooser> createDateTimeChooser(WebCore::DateTimeChooserClient&) override;
    void runOpenPanel(WebCore::LocalFrame&, WebCore::FileChooser&) override;
#endif // MARGEN_INTERACTION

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

// :visited comes from the host's set; the engine records nothing itself.
class MargenVisitedLinkStore final : public WebCore::VisitedLinkStore {
public:
    explicit MargenVisitedLinkStore(ClientHost& host)
        : m_host(host)
    {
    }

    bool isLinkVisited(WebCore::Page&, WebCore::SharedStringHash, const URL& baseURL, const AtomString& attributeURL) final;
    void addVisitedLink(WebCore::Page&, WebCore::SharedStringHash) final { }

private:
    ClientHost& m_host;
};

} // namespace Margen
