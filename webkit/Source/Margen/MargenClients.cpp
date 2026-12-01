// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "MargenClients.h"

#include <WebCore/ColorChooser.h>
#include <WebCore/ColorChooserClient.h>
#include <WebCore/Color.h>
#include <WebCore/ColorConversion.h>
#include <WebCore/Cursor.h>
#include <WebCore/DateTimeChooser.h>
#include <WebCore/DateTimeChooserClient.h>
#include <WebCore/DateTimeChooserParameters.h>
#include <WebCore/Element.h>
#include <WebCore/FileChooser.h>
#include <WebCore/FrameLoaderTypes.h>
#include <WebCore/IntRect.h>
#include <WebCore/MouseEventTypes.h>
#include <WebCore/NavigationAction.h>
#include <WebCore/PopupMenu.h>
#include <WebCore/PopupMenuClient.h>
#include <WebCore/ResourceRequest.h>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/RefCounted.h>
#include <wtf/text/CString.h>
#include <wtf/text/StringBuilder.h>

namespace Margen {

using namespace WebCore;

namespace {

std::string toStd(const String& string)
{
    CString utf8 = string.utf8();
    return std::string(utf8.data(), utf8.length());
}

#if MARGEN_INTERACTION
// "#rrggbb", or "#rrggbbaa" when the colour is not opaque.
std::string colorToHex(const Color& color)
{
    auto srgb = color.toColorTypeLossy<SRGBA<uint8_t>>().resolved();
    char buffer[16];
    if (srgb.alpha == 255)
        std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x", srgb.red, srgb.green, srgb.blue);
    else
        std::snprintf(buffer, sizeof buffer, "#%02x%02x%02x%02x", srgb.red, srgb.green, srgb.blue, srgb.alpha);
    return buffer;
}

Color colorFromHex(const char* text)
{
    if (!text || text[0] != '#')
        return Color();
    size_t length = std::strlen(text + 1);
    if (length != 6 && length != 8)
        return Color();
    auto byte = [&](size_t index) { return static_cast<uint8_t>(std::strtoul(std::string(text + 1 + index * 2, 2).c_str(), nullptr, 16)); };
    return Color(SRGBA<uint8_t> { byte(0), byte(1), byte(2), length == 8 ? byte(3) : static_cast<uint8_t>(255) });
}

void setRect(PickerSpec& spec, const IntRect& rect)
{
    spec.x = rect.x();
    spec.y = rect.y();
    spec.width = rect.width();
    spec.height = rect.height();
}

class MargenColorChooser final : public ColorChooser, public RefCounted<MargenColorChooser> {
    WTF_MAKE_TZONE_ALLOCATED(MargenColorChooser);

public:
    static Ref<MargenColorChooser> create(ClientHost& host) { return adoptRef(*new MargenColorChooser(host)); }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void endChooser() final { close(); }
    void close()
    {
        if (m_id)
            m_host.closePicker(std::exchange(m_id, 0));
    }

    void setId(uint32_t id) { m_id = id; }

private:
    explicit MargenColorChooser(ClientHost& host)
        : m_host(host)
    {
    }

    ClientHost& m_host;
    uint32_t m_id { 0 };
};

class MargenDateTimeChooser final : public DateTimeChooser, public RefCounted<MargenDateTimeChooser> {
    WTF_MAKE_TZONE_ALLOCATED(MargenDateTimeChooser);

public:
    static Ref<MargenDateTimeChooser> create(ClientHost& host, DateTimeChooserClient& client) { return adoptRef(*new MargenDateTimeChooser(host, client)); }

    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void endChooser() final
    {
        m_client = nullptr;
        if (m_id)
            m_host.closePicker(std::exchange(m_id, 0));
    }

    void showChooser(const DateTimeChooserParameters& parameters) final
    {
        PickerSpec spec;
        spec.kind = PickerKind::DateTime;
        setRect(spec, parameters.anchorRectInRootView);
        spec.inputType = toStd(parameters.type);
        spec.value = toStd(parameters.currentValue);
        spec.minimum = parameters.minimum;
        spec.maximum = parameters.maximum;
        spec.step = parameters.step;
        Ref protectedThis { *this };
        PendingPicker pending;
        pending.complete = [protectedThis](const PickerResult& result) {
            protectedThis->m_id = 0;
            if (CheckedPtr client = protectedThis->m_client) {
                client->didChooseValue(String::fromUTF8(result.value ? result.value : ""));
                client->didEndChooser();
            }
        };
        pending.cancel = [protectedThis] {
            protectedThis->m_id = 0;
            if (CheckedPtr client = protectedThis->m_client)
                client->didEndChooser();
        };
        m_id = m_host.openPicker(WTF::move(spec), WTF::move(pending));
    }

private:
    MargenDateTimeChooser(ClientHost& host, DateTimeChooserClient& client)
        : m_host(host)
        , m_client(&client)
    {
    }

    ClientHost& m_host;
    CheckedPtr<DateTimeChooserClient> m_client;
    uint32_t m_id { 0 };
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(MargenColorChooser);
WTF_MAKE_TZONE_ALLOCATED_IMPL(MargenDateTimeChooser);

// The popup of a <select> menu list. The host shows the rows and answers with the chosen one.
class MargenPopupMenu final : public PopupMenu {
public:
    MargenPopupMenu(ClientHost& host, PopupMenuClient& client)
        : m_host(host)
        , m_client(&client)
    {
    }

    ~MargenPopupMenu() final { close(); }

    void show(const IntRect& rect, LocalFrameViewBase&, int selectedIndex) final
    {
        if (!m_client)
            return;
        close();
        PickerSpec spec;
        spec.kind = PickerKind::Select;
        setRect(spec, rect);
        spec.selectedIndex = selectedIndex;
        for (int i = 0; i < m_client->listSize(); ++i) {
            unsigned index = static_cast<unsigned>(i);
            int flags = 0;
            if (!m_client->itemIsEnabled(index))
                flags |= OptionDisabled;
            if (m_client->itemIsSeparator(index))
                flags |= OptionSeparator;
            if (m_client->itemIsLabel(index))
                flags |= OptionGroupLabel;
            spec.labels.push_back(toStd(m_client->itemText(index)));
            spec.flags.push_back(flags);
        }
        Ref protectedThis { *this };
        PendingPicker pending;
        pending.complete = [protectedThis](const PickerResult& result) {
            protectedThis->m_id = 0;
            if (auto* client = protectedThis->m_client) {
                if (result.index >= 0 && result.index < client->listSize())
                    client->valueChanged(static_cast<unsigned>(result.index));
                client->popupDidHide();
            }
        };
        pending.cancel = [protectedThis] {
            protectedThis->m_id = 0;
            if (auto* client = protectedThis->m_client)
                client->popupDidHide();
        };
        m_id = m_host.openPicker(WTF::move(spec), WTF::move(pending));
    }

    void hide() final
    {
        bool wasOpen = m_id;
        close();
        if (wasOpen && m_client)
            m_client->popupDidHide();
    }

    void updateFromElement() final { }

    void disconnectClient() final
    {
        close();
        m_client = nullptr;
    }

private:
    void close()
    {
        if (m_id)
            m_host.closePicker(std::exchange(m_id, 0));
    }

    ClientHost& m_host;
    PopupMenuClient* m_client;
    uint32_t m_id { 0 };
};
#endif // MARGEN_INTERACTION

} // namespace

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

#if MARGEN_INTERACTION
void MargenChromeClient::setCursor(const Cursor& cursor)
{
    const HostClient& client = m_host.hostClient();
    if (client.onCursorChange)
        client.onCursorChange(client.userData, m_host.pageId(), static_cast<int>(cursor.type()));
}

void MargenChromeClient::elementDidFocus(Element& element, const FocusOptions&)
{
    const HostClient& client = m_host.hostClient();
    if (!client.onFocusChange)
        return;
    IntRect rect = element.boundingBoxInRootViewCoordinates();
    client.onFocusChange(client.userData, m_host.pageId(), element.shouldUseInputMethod(), rect.x(), rect.y(), rect.width(), rect.height());
}

void MargenChromeClient::elementDidBlur(Element&)
{
    const HostClient& client = m_host.hostClient();
    if (client.onFocusChange)
        client.onFocusChange(client.userData, m_host.pageId(), false, 0, 0, 0, 0);
}

RefPtr<PopupMenu> MargenChromeClient::createPopupMenu(PopupMenuClient& client) const
{
    return adoptRef(*new MargenPopupMenu(m_host, client));
}

RefPtr<ColorChooser> MargenChromeClient::createColorChooser(ColorChooserClient& client, const Color& initial)
{
    auto chooser = MargenColorChooser::create(m_host);
    PickerSpec spec;
    spec.kind = PickerKind::Color;
    setRect(spec, client.elementRectRelativeToRootView());
    spec.color = colorToHex(initial);
    spec.supportsAlpha = client.supportsAlpha();
    WeakPtr weakClient { client };
    PendingPicker pending;
    pending.complete = [chooser, weakClient](const PickerResult& result) {
        chooser->setId(0);
        if (RefPtr strongClient = weakClient.get()) {
            Color color = colorFromHex(result.value);
            if (color.isValid())
                strongClient->didChooseColor(color);
            strongClient->didEndChooser();
        }
    };
    pending.cancel = [chooser, weakClient] {
        chooser->setId(0);
        if (RefPtr strongClient = weakClient.get())
            strongClient->didEndChooser();
    };
    chooser->setId(m_host.openPicker(WTF::move(spec), WTF::move(pending)));
    return chooser;
}

RefPtr<DateTimeChooser> MargenChromeClient::createDateTimeChooser(DateTimeChooserClient& client)
{
    return MargenDateTimeChooser::create(m_host, client);
}

void MargenChromeClient::runOpenPanel(LocalFrame&, FileChooser& chooser)
{
    PickerSpec spec;
    spec.kind = PickerKind::File;
    spec.multiple = chooser.settings().allowsMultipleFiles;
    StringBuilder accept;
    auto append = [&](const String& item) {
        if (!accept.isEmpty())
            accept.append(',');
        accept.append(item);
    };
    for (auto& type : chooser.settings().acceptMIMETypes)
        append(type);
    for (auto& extension : chooser.settings().acceptFileExtensions)
        append(extension);
    spec.accept = toStd(accept.toString());

    Ref<FileChooser> protectedChooser { chooser };
    PendingPicker pending;
    pending.complete = [protectedChooser](const PickerResult& result) {
        Vector<String> paths;
        for (auto& path : result.paths)
            paths.append(String::fromUTF8(path.c_str()));
        if (!paths.isEmpty())
            protectedChooser->chooseFiles(paths);
    };
    pending.cancel = [] { };
    m_host.openPicker(WTF::move(spec), WTF::move(pending));
}
#endif // MARGEN_INTERACTION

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

    struct Captured {
        std::string url;
        std::string target;
        unsigned modifiers { 0 };
        Margen::MouseButton button { Margen::MouseButton::None };
        bool userInitiated { false };
    };
    auto captured = std::make_shared<Captured>();
    captured->url = toStd(request.url().string());
    captured->target = target;
    if (const auto& mouse = action.mouseEventData()) {
        if (mouse->shiftKey)
            captured->modifiers |= ModShift;
        if (mouse->ctrlKey)
            captured->modifiers |= ModCtrl;
        if (mouse->altKey)
            captured->modifiers |= ModAlt;
        if (mouse->metaKey)
            captured->modifiers |= ModMeta;
        switch (mouse->button) {
        case WebCore::MouseButton::Left:
            captured->button = Margen::MouseButton::Left;
            break;
        case WebCore::MouseButton::Middle:
            captured->button = Margen::MouseButton::Middle;
            break;
        case WebCore::MouseButton::Right:
            captured->button = Margen::MouseButton::Right;
            break;
        default:
            break;
        }
        captured->userInitiated = mouse->isTrusted;
    }
    // Delivered after WebCore's event handling has returned: the host may reload or destroy the page.
    ClientHost& host = m_host;
    m_host.deferHostCall([&host, captured] {
        const HostClient& current = host.hostClient();
        if (!current.onNavigate)
            return;
        NavigationRequest info;
        info.page = host.pageId();
        info.url = captured->url.c_str();
        info.target = captured->target.c_str();
        info.modifiers = captured->modifiers;
        info.button = captured->button;
        info.userInitiated = captured->userInitiated;
        current.onNavigate(current.userData, &info);
    });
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

bool MargenVisitedLinkStore::isLinkVisited(WebCore::Page&, SharedStringHash, const URL& baseURL, const AtomString& attributeURL)
{
    const HostClient& client = m_host.hostClient();
    if (!client.isLinkVisited)
        return false;
    URL full(baseURL, attributeURL);
    if (!full.isValid())
        return false;
    CString url = full.string().utf8();
    return client.isLinkVisited(client.userData, url.data());
}

} // namespace Margen
