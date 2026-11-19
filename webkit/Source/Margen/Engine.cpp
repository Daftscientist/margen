// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"

#include "Internal.h"
#include "MargenClients.h"
#include "MargenPlatformStrategies.h"
#include "MargenResources.h"
#include "WebKitDefaults.h"
#include "snapshot/SnapshotCapture.h"
#include "snapshot/SnapshotModel.h"
#include <JavaScriptCore/InitializeThreading.h>
#include <WebCore/CachedResourceLoader.h>
#include <WebCore/Color.h>
#include <WebCore/DestinationColorSpace.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentLoader.h>
#include <WebCore/DocumentResourceLoader.h>
#include <WebCore/DocumentView.h>
#include <WebCore/DocumentWriter.h>
#include <WebCore/EmptyClients.h>
#include <WebCore/EventHandler.h>
#include <WebCore/FloatSize.h>
#include <WebCore/FrameLoader.h>
#include <WebCore/GraphicsContext.h>
#include <WebCore/HandleUserInputEventResult.h>
#include <WebCore/ImageBuffer.h>
#include <WebCore/IntRect.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/LocalFrameView.h>
#include <WebCore/MouseEventTypes.h>
#include <WebCore/Page.h>
#include <WebCore/PageConfiguration.h>
#include <WebCore/PixelBuffer.h>
#include <WebCore/PixelBufferFormat.h>
#include <WebCore/PlatformMouseEvent.h>
#include <WebCore/RenderTreeAsText.h>
#include <WebCore/SandboxFlags.h>
#include <WebCore/Settings.h>
#include <WebCore/SharedBuffer.h>
#include <cstdlib>
#include <mutex>
#include <pal/SessionID.h>
#include <wtf/MainThread.h>
#include <wtf/MonotonicTime.h>
#include <wtf/RunLoop.h>
#include <wtf/URL.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

namespace {
Engine::Impl* liveEngine = nullptr;
} // namespace

// ---------------------------------------------------------------------------------------------------
// Page

struct Page::Impl final : public ClientHost {
    Impl(Engine::Impl& engine, PageId id, std::string name, int width, int height, float dpr)
        : engine(engine)
        , id(id)
        , name(std::move(name))
        , width(width)
        , height(height)
        , dpr(dpr)
    {
    }

    ~Impl() { page = nullptr; }

    // ClientHost
    PageId pageId() const final { return id; }
    const HostClient& hostClient() const final { return engine.client; }
    void viewportSize(int& w, int& h) const final
    {
        w = width;
        h = height;
    }

    LocalFrame* frame() const { return page ? page->localMainFrame() : nullptr; }

    // Creates a fresh WebCore page, frame and view; every loadHTML starts from one.
    bool createWebCorePage(std::string& error);
    // Waits for subresources the document refers to, then brings style and layout up to date.
    void settleAndLayout();

    Engine::Impl& engine;
    PageId id;
    std::string name;
    int width;
    int height;
    float dpr;
    MediaFeatures media;
    RefPtr<WebCore::Page> page;
};

bool Page::Impl::createWebCorePage(std::string& error)
{
    page = nullptr;

    auto configuration = pageConfigurationWithEmptyClients(std::nullopt, PAL::SessionID::defaultSessionID());
    configuration.chromeClient = makeUniqueRef<MargenChromeClient>(*this);
    configuration.mainFrameCreationParameters = PageConfiguration::LocalMainFrameCreationParameters {
        CompletionHandler<UniqueRef<LocalFrameLoaderClient>(LocalFrame&, FrameLoader&)> { [this](auto&, auto& frameLoader) {
            return makeUniqueRefWithoutRefCountedCheck<MargenFrameLoaderClient>(frameLoader, *this);
        } },
        SandboxFlags { }, // trusted app content: not sandboxed (the empty configuration sandboxes everything)
        ReferrerPolicy::EmptyString
    };
    page = WebCore::Page::create(WTF::move(configuration));

    // Start from WebKit's real defaults (WebCore's own are conservative; for example images do not load),
    // then apply Margen's overrides.
    applyWebKitDefaults(page->settings());
    page->settings().setScriptEnabled(false);
    // CPU rendering only for now (GPU compositing and accelerated drawing arrive with Phase 3).
    page->settings().setAcceleratedCompositingEnabled(false);
    page->settings().setAcceleratedDrawingEnabled(false);
    page->settings().setCanvasUsesAcceleratedDrawing(false);
    // Decode images synchronously so a render is complete when it returns.
    page->settings().setLargeImageAsyncDecodingEnabled(false);
    page->settings().setAnimatedImageAsyncDecodingEnabled(false);
    // Trusted profile (PROJECT.md 4.10): one origin, no cross-origin restrictions on bundled resources.
    page->settings().setAllowUniversalAccessFromFileURLs(true);
    page->settings().setAllowFileAccessFromFileURLs(true);

    page->setDeviceScaleFactor(dpr);
    page->setUseColorAppearance(media.colorScheme == MediaFeatures::ColorScheme::Dark, false);

    RefPtr localFrame = page->localMainFrame();
    if (!localFrame) {
        error = "no main frame";
        return false;
    }
    localFrame->setView(LocalFrameView::create(*localFrame, IntSize(width, height)));
    localFrame->init();
    localFrame->view()->setBaseBackgroundColor(Color::white);
    return true;
}

void Page::Impl::settleAndLayout()
{
    RefPtr localFrame = frame();
    if (!localFrame)
        return;
    RefPtr view = localFrame->view();
    RefPtr document = localFrame->document();

    // Loads are served from the run loop (MargenLoaderStrategy), so wait for them: first what the markup
    // references, then what style and layout discover (fonts, images used by CSS), until nothing is pending.
    auto settleLoads = [&] {
        auto deadline = MonotonicTime::now() + 5_s;
        while (document && document->cachedResourceLoader().requestCount() > 0 && MonotonicTime::now() < deadline)
            RunLoop::cycle();
    };
    settleLoads();
    for (int round = 0; round < 8; ++round) {
        if (document)
            document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
        if (!document || !document->cachedResourceLoader().requestCount())
            break;
        settleLoads();
    }
    // Image decoding and load events are run-loop tasks. Give them a chance to run, then lay out again.
    for (int i = 0; i < 200; ++i)
        RunLoop::cycle();
    if (document)
        document->updateLayoutIgnorePendingStylesheets();
    view->updateLayoutAndStyleIfNeededRecursive();
}

Page::Page() = default;

Page::~Page()
{
    if (m_impl) {
        m_impl->engine.pages.erase(m_impl->name);
        m_impl.reset();
    }
}

PageId Page::id() const { return m_impl->id; }
const std::string& Page::name() const { return m_impl->name; }

bool Page::loadHTML(const std::string& content, const std::string& baseURL, const std::string& mimeType)
{
    std::string error;
    if (!m_impl->createWebCorePage(error))
        return false;

    RefPtr frame = m_impl->frame();
    RefPtr loader = frame->loader().activeDocumentLoader();
    if (!loader)
        return false;
    auto& writer = loader->writer();
    writer.setMIMEType(String::fromUTF8(mimeType.c_str()));
    writer.begin(URL(String::fromUTF8(baseURL.c_str())));
    auto bytes = std::span(reinterpret_cast<const uint8_t*>(content.data()), content.size());
    if (mimeType == "text/html")
        writer.insertDataSynchronously(String::fromUTF8(bytes));
    else {
        // The XML parser does not support insertDataSynchronously; feed it bytes, as SVGImage does.
        writer.addData(SharedBuffer::create(bytes));
    }
    writer.end();

    m_impl->settleAndLayout();
    return true;
}

void Page::setViewport(int width, int height, float devicePixelRatio)
{
    m_impl->width = width;
    m_impl->height = height;
    m_impl->dpr = devicePixelRatio;
    if (!m_impl->page)
        return;
    m_impl->page->setDeviceScaleFactor(devicePixelRatio);
    if (RefPtr view = m_impl->frame()->view())
        view->resize(IntSize(width, height));
}

void Page::setMediaFeatures(const MediaFeatures& features)
{
    m_impl->media = features;
    if (m_impl->page)
        m_impl->page->setUseColorAppearance(features.colorScheme == MediaFeatures::ColorScheme::Dark, false);
}

void Page::layout()
{
    m_impl->settleAndLayout();
}

bool Page::paint(Bitmap& out)
{
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();
    RefPtr view = frame->view();

    int width = m_impl->width;
    int height = m_impl->height;
    auto buffer = ImageBuffer::create(FloatSize(width, height), RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, m_impl->dpr, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!buffer)
        return false;
    view->paint(buffer->context(), IntRect(0, 0, width, height));

    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixels = buffer->getPixelBuffer(format, IntRect(0, 0, width, height));
    if (!pixels)
        return false;
    auto size = pixels->size();
    auto pixelBytes = pixels->bytes();
    out.width = size.width();
    out.height = size.height();
    out.rgba.assign(pixelBytes.begin(), pixelBytes.begin() + static_cast<size_t>(size.width()) * size.height() * 4);
    return true;
}

namespace {

Snapshot::Model capturePage(Page::Impl& impl, unsigned sections)
{
    RefPtr frame = impl.frame();
    if (!frame || !frame->document())
        return { };
    impl.settleAndLayout();
    return Snapshot::capture(*frame, sections, static_cast<float>(impl.width), static_cast<float>(impl.height), impl.dpr);
}

} // namespace

std::string Page::dumpLayout()
{
    auto model = capturePage(*m_impl, Snapshot::SectionTree | Snapshot::SectionBoxes | Snapshot::SectionFragments);
    return Snapshot::toLayoutText(model);
}

bool Page::snapshot(const SnapshotOptions& options, std::vector<uint8_t>& out)
{
    auto model = capturePage(*m_impl, options.sections);
    if (!model.sections)
        return false;
    out = Snapshot::toFlatBuffer(model);
    return true;
}

std::string Page::snapshotJSON(const SnapshotOptions& options)
{
    auto model = capturePage(*m_impl, options.sections);
    return model.sections ? Snapshot::toJSON(model) : std::string();
}

std::string snapshotToJSON(const uint8_t* data, size_t size)
{
    Snapshot::Model model;
    if (!Snapshot::fromFlatBuffer(data, size, model))
        return { };
    return Snapshot::toJSON(model);
}

bool Page::mouseEvent(MouseAction action, double x, double y, MouseButton button, unsigned modifiers)
{
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();

    OptionSet<PlatformEvent::Modifier> platformModifiers;
    if (modifiers & ModShift)
        platformModifiers.add(PlatformEvent::Modifier::ShiftKey);
    if (modifiers & ModCtrl)
        platformModifiers.add(PlatformEvent::Modifier::ControlKey);
    if (modifiers & ModAlt)
        platformModifiers.add(PlatformEvent::Modifier::AltKey);
    if (modifiers & ModMeta)
        platformModifiers.add(PlatformEvent::Modifier::MetaKey);

    WebCore::MouseButton platformButton = WebCore::MouseButton::None;
    switch (button) {
    case MouseButton::Left:
        platformButton = WebCore::MouseButton::Left;
        break;
    case MouseButton::Middle:
        platformButton = WebCore::MouseButton::Middle;
        break;
    case MouseButton::Right:
        platformButton = WebCore::MouseButton::Right;
        break;
    case MouseButton::None:
        break;
    }

    PlatformEvent::Type type = action == MouseAction::Down ? PlatformEvent::Type::MousePressed
        : action == MouseAction::Up ? PlatformEvent::Type::MouseReleased
        : PlatformEvent::Type::MouseMoved;
    int clickCount = action == MouseAction::Move ? 0 : 1;
    PlatformMouseEvent event(DoublePoint(x, y), DoublePoint(x, y), platformButton, type, clickCount, platformModifiers,
        MonotonicTime::now(), 0, SyntheticClickType::NoTap, MouseEventInputSource::UserDriven);

    switch (action) {
    case MouseAction::Down:
        return frame->eventHandler().handleMousePressEvent(event).wasHandled();
    case MouseAction::Up:
        return frame->eventHandler().handleMouseReleaseEvent(event).wasHandled();
    case MouseAction::Move:
        return frame->eventHandler().mouseMoved(event).wasHandled();
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------
// Engine

Engine::Engine() = default;

std::unique_ptr<Engine> Engine::create()
{
    if (liveEngine)
        return nullptr;
    // GIO loads optional modules at first use: GVfs, TLS, proxy and network-monitor backends that open D-Bus
    // and network connections. Margen needs none of them (no network, no desktop integration), so default
    // them off; an embedder that sets these variables itself keeps its values.
    setenv("GIO_USE_VFS", "local", 0);
    setenv("GIO_MODULE_DIR", "/nonexistent/margen-no-gio-modules", 0);
    setenv("GSETTINGS_BACKEND", "memory", 0);
    setenv("GIO_USE_PROXY_RESOLVER", "dummy", 0);
    setenv("GIO_USE_NETWORK_MONITOR", "base", 0);
    setenv("GIO_USE_POWER_PROFILE_MONITOR", "dummy", 0);
    setenv("GIO_USE_MEMORY_MONITOR", "dummy", 0);
    // Startup order from WebCore's own API tests (Tools/TestWebKitAPI/Tests/WebCore/TestPageHarness.h).
    static std::once_flag once;
    std::call_once(once, [] {
        JSC::initialize();
        WTF::initializeMainThread();
        ensurePlatformStrategiesInstalled();
    });
    std::unique_ptr<Engine> engine(new Engine);
    engine->m_impl = std::make_unique<Impl>();
    liveEngine = engine->m_impl.get();
    return engine;
}

Engine::~Engine()
{
    if (m_impl.get() == liveEngine)
        liveEngine = nullptr;
}

void Engine::setResourceProvider(const ResourceProvider& provider)
{
    m_impl->provider = provider;
    Impl* impl = m_impl.get();
    Margen::setResourceProvider([impl](const ResourceRequestInfo& request, ResourceResponseData& out) {
        const ResourceProvider& current = impl->provider;
        if (!current.resolve)
            return false;
        ResourceResult result;
        if (!current.resolve(current.userData, request.url.c_str(), request.kind, &result))
            return false;
        out.data.assign(result.data, result.data + result.size);
        out.mimeType = result.mimeType ? result.mimeType : "application/octet-stream";
        out.status = result.status ? result.status : 200;
        return true;
    });
}

void Engine::setHostClient(const HostClient& client)
{
    m_impl->client = client;
}

std::unique_ptr<Page> Engine::createPage(const std::string& name, int width, int height, float devicePixelRatio)
{
    if (m_impl->pages.count(name))
        return nullptr;
    std::unique_ptr<Page> page(new Page);
    page->m_impl = std::make_unique<Page::Impl>(*m_impl, m_impl->nextPageId++, name, width, height, devicePixelRatio);
    m_impl->pages[name] = page.get();
    return page;
}

Page* Engine::findPage(const std::string& name) const
{
    auto it = m_impl->pages.find(name);
    return it == m_impl->pages.end() ? nullptr : it->second;
}

} // namespace Margen
