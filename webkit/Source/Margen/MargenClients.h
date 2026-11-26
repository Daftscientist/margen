// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <WebCore/EmptyClients.h>
#include <WebCore/EmptyFrameLoaderClient.h>
#include <WebCore/VisitedLinkStore.h>
#include <functional>
#include <string>
#include <vector>

namespace Margen {

#if MARGEN_INTERACTION
// What a picker request carries, as owned data. The page turns it into the C-shaped PickerRequest.
struct PickerSpec {
    PickerKind kind { PickerKind::File };
    double x { 0 }, y { 0 }, width { 0 }, height { 0 };
    bool multiple { false };
    std::string accept;
    std::string color;
    bool supportsAlpha { false };
    std::string inputType;
    std::string value;
    double minimum { 0 }, maximum { 0 }, step { 0 };
    std::vector<std::string> labels;
    std::vector<int> flags;
    int selectedIndex { -1 };
};

// What happens when the host answers (or the request is cancelled).
struct PendingPicker {
    std::function<void(const PickerResult&)> complete;
    std::function<void()> cancel;
};

#endif // MARGEN_INTERACTION

// What the WebCore clients need from the page that owns them.
class ClientHost {
public:
    virtual ~ClientHost() = default;
    virtual PageId pageId() const = 0;
    virtual const HostClient& hostClient() const = 0;
    virtual void viewportSize(int& width, int& height) const = 0;
#if MARGEN_INTERACTION
    // Registers an open picker and asks the host for it (after the current engine call returns, so that
    // WebCore has finished wiring the chooser it is about to receive). Returns the picker id.
    virtual uint32_t openPicker(PickerSpec&&, PendingPicker&&) = 0;
    // The element side went away: forget the request without calling anything.
    virtual void closePicker(uint32_t id) = 0;
#endif
    // Queues a host callback to run once the engine call in progress returns to Margen's own code, so the
    // host may reload or destroy the page from inside the callback.
    virtual void deferHostCall(std::function<void()>&&) = 0;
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
