// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"

#include "Internal.h"
#if MARGEN_INTERACTION
#include "MargenClipboard.h"
#include "MargenEditing.h"
#endif
#include "MargenClients.h"
#include "MargenLoaderStrategy.h"
#include "MargenPlatformStrategies.h"
#include "MargenResources.h"
#include "WebKitDefaults.h"
#include "snapshot/SnapshotCapture.h"
#include "snapshot/SnapshotModel.h"
#include <WebCore/CachedResourceLoader.h>
#include <WebCore/AXCoreObject.h>
#include <WebCore/AXObjectCache.h>
#include <WebCore/AXUtilities.h>
#include <WebCore/AccessibilityObject.h>
#include <WebCore/Color.h>
#include <WebCore/DestinationColorSpace.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentLoader.h>
#include <WebCore/DocumentResourceLoader.h>
#include <WebCore/DocumentView.h>
#include <WebCore/DocumentWriter.h>
#include <WebCore/Editor.h>
#include <WebCore/Element.h>
#include <WebCore/FocusController.h>
#include <WebCore/FocusOptions.h>
#include <WebCore/ForcedAccessibilityValue.h>
#include <WebCore/FrameSelection.h>
#include <WebCore/HTMLInputElement.h>
#include <WebCore/HTMLSelectElement.h>
#include <WebCore/PlatformKeyboardEvent.h>
#include <WebCore/PlatformWheelEvent.h>
#include <WebCore/ScrollingCoordinatorTypes.h>
#include <WebCore/StyleScope.h>
#include "StyleDocumentScope.h"
#include <WebCore/DocumentInlines.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/NodeInlines.h>
#include <WebCore/UserGestureIndicator.h>
#include <WebCore/VisitedLinkStore.h>
#include <WebCore/WebAnimation.h>
#include <WebCore/WebAnimationTime.h>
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
#include <WebCore/CachedImage.h>
#include <WebCore/Image.h>
#include <WebCore/RenderImage.h>
#include <WebCore/RenderDescendantIterator.h>
#include <WebCore/RenderView.h>
#include <WebCore/SandboxFlags.h>
#include <WebCore/Settings.h>
#include <WebCore/SkiaPaintBackend.h>
#include <WebCore/SharedBuffer.h>
#include <cstdlib>
#include <functional>
#include <map>
#include <mutex>
#include <pal/SessionID.h>
#include <wtf/MainThread.h>
#include <wtf/MonotonicTime.h>
#include <wtf/RunLoop.h>
#include <wtf/Threading.h>
#include <wtf/URL.h>
#include <wtf/text/CString.h>
#include <wtf/text/StringBuilder.h>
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
#if MARGEN_INTERACTION
    uint32_t openPicker(PickerSpec&&, PendingPicker&&) final;
    void closePicker(uint32_t pickerId) final { pickers.erase(pickerId); }
#endif
    void deferHostCall(std::function<void()>&& work) final { deferred.push_back(std::move(work)); }
    // Host callbacks that were queued while WebCore was in the middle of an operation run once it is back
    // in our code (see openPicker).
    void flushHostCallbacks();
    void applyMediaFeatures();
    RefPtr<Element> elementById(const std::string& elementId) const;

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
    bool forceStandards { true };
    bool overlayScrollbarsHidden { false };
#if MARGEN_INTERACTION
    std::map<uint32_t, PendingPicker> pickers;
    uint32_t nextPickerId { 1 };
#endif
    std::vector<std::function<void()>> deferred;
    RefPtr<WebCore::Page> page;
};

namespace {
// Runs the host callbacks queued by an engine call when that call ends.
struct HostCallbackScope {
    explicit HostCallbackScope(Page::Impl& impl)
        : impl(impl)
    {
    }
    ~HostCallbackScope() { impl.flushHostCallbacks(); }
    Page::Impl& impl;
};
} // namespace

#if MARGEN_INTERACTION
uint32_t Page::Impl::openPicker(PickerSpec&& spec, PendingPicker&& pending)
{
    uint32_t pickerId = nextPickerId++;
    pickers[pickerId] = std::move(pending);
    deferred.push_back([this, pickerId, spec = std::move(spec)] {
        if (!pickers.count(pickerId))
            return; // the element went away before the host heard of it
        const HostClient& client = engine.client;
        if (!client.onPicker) {
            auto entry = std::move(pickers[pickerId]);
            pickers.erase(pickerId);
            if (entry.cancel)
                entry.cancel();
            return;
        }
        std::vector<const char*> labels;
        for (auto& label : spec.labels)
            labels.push_back(label.c_str());
        PickerRequest request;
        request.page = id;
        request.id = pickerId;
        request.kind = spec.kind;
        request.x = spec.x;
        request.y = spec.y;
        request.width = spec.width;
        request.height = spec.height;
        request.multiple = spec.multiple;
        request.accept = spec.accept.c_str();
        request.color = spec.color.c_str();
        request.supportsAlpha = spec.supportsAlpha;
        request.inputType = spec.inputType.c_str();
        request.value = spec.value.c_str();
        request.minimum = spec.minimum;
        request.maximum = spec.maximum;
        request.step = spec.step;
        request.optionCount = static_cast<int>(labels.size());
        request.optionLabels = labels.empty() ? nullptr : labels.data();
        request.optionFlags = spec.flags.empty() ? nullptr : spec.flags.data();
        request.selectedIndex = spec.selectedIndex;
        client.onPicker(client.userData, &request);
    });
    return pickerId;
}
#endif // MARGEN_INTERACTION

void Page::Impl::flushHostCallbacks()
{
    while (!deferred.empty()) {
        auto work = std::move(deferred);
        deferred.clear();
        for (auto& item : work)
            item();
    }
}

void Page::Impl::applyMediaFeatures()
{
    if (!page)
        return;
    page->setUseColorAppearance(media.colorScheme == MediaFeatures::ColorScheme::Dark, false);
    page->settings().setForcedPrefersReducedMotionAccessibilityValue(media.reducedMotion ? ForcedAccessibilityValue::On : ForcedAccessibilityValue::Off);
    RefPtr localFrame = frame();
    if (!localFrame || !localFrame->view())
        return;
    localFrame->view()->setMediaType(media.mediaType == MediaFeatures::MediaType::Print ? "print"_s : "screen"_s);
    if (RefPtr document = localFrame->document())
        document->styleScope().didChangeStyleSheetEnvironment();
}

RefPtr<Element> Page::Impl::elementById(const std::string& elementId) const
{
    RefPtr localFrame = frame();
    if (!localFrame || !localFrame->document())
        return nullptr;
    return localFrame->document()->getElementById(AtomString::fromUTF8(elementId.c_str()));
}

bool Page::Impl::createWebCorePage(std::string& error)
{
    page = nullptr;

    auto configuration = pageConfigurationWithEmptyClients(std::nullopt, PAL::SessionID::defaultSessionID());
    configuration.chromeClient = makeUniqueRef<MargenChromeClient>(*this);
    configuration.visitedLinkStore = adoptRef(*new MargenVisitedLinkStore(*this));
    configuration.mainFrameCreationParameters = PageConfiguration::LocalMainFrameCreationParameters {
        CompletionHandler<UniqueRef<LocalFrameLoaderClient>(LocalFrame&, FrameLoader&)> { [this](auto&, auto& frameLoader) {
            return makeUniqueRefWithoutRefCountedCheck<MargenFrameLoaderClient>(frameLoader, *this);
        } },
        SandboxFlags { }, // trusted app content: not sandboxed (the empty configuration sandboxes everything)
        ReferrerPolicy::EmptyString
    };
    page = WebCore::Page::create(WTF::move(configuration));
    // Overlay-scrollbar policy is per page and must hold from the first scrollbar the new document creates.
    if (overlayScrollbarsHidden)
        page->lockAllOverlayScrollbarsToHidden(true);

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
    // Scrolling is deterministic: a wheel step or scrollTo lands at once (no smooth-scroll animation).
    page->settings().setScrollAnimatorEnabled(false);
    // Trusted profile (PROJECT.md 4.10): one origin, no cross-origin restrictions on bundled resources.
    page->settings().setAllowUniversalAccessFromFileURLs(true);
    page->settings().setAllowFileAccessFromFileURLs(true);

    page->setDeviceScaleFactor(dpr);
    RefPtr localFrame = page->localMainFrame();
    if (!localFrame) {
        error = "no main frame";
        return false;
    }
    localFrame->setView(LocalFrameView::create(*localFrame, IntSize(width, height)));
    localFrame->init();
    localFrame->view()->setBaseBackgroundColor(Color::white);
    applyMediaFeatures();
    // A page starts active and focused, so :focus, carets and selections show without host action.
    page->focusController().setActive(true);
    page->focusController().setFocused(true);
    page->focusController().setFocusedFrame(localFrame.get());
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
        while (document && (document->cachedResourceLoader().requestCount() > 0 || hasPendingSubresourceLoads()) && MonotonicTime::now() < deadline)
            RunLoop::cycle();
    };
    settleLoads();
    bool rebuildAfterLoads = false;
    for (int round = 0; round < 8; ++round) {
        if (document)
            document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
        if (!document || (!document->cachedResourceLoader().requestCount() && !hasPendingSubresourceLoads()))
            break;
        rebuildAfterLoads = true;
        settleLoads();
    }
    // Image decoding and load events are run-loop tasks. Give them a chance to run, then lay out again.
    for (int i = 0; i < 200; ++i)
        RunLoop::cycle();
    // Decoding and load events can start further loads (an SVG image document fetching its own resources).
    settleLoads();
    if (document)
        document->updateLayoutIgnorePendingStylesheets();
    view->updateLayoutAndStyleIfNeededRecursive();
    // A page with @font-face rules may have been laid out before its fonts arrived (the load starts at the first
    // text that needs the font, which can be before this function runs).
    if (document && document->hasWebFontFaces())
        rebuildAfterLoads = true;
    // Layout done while a resource (a web font, an image used by CSS) was still loading ran with the fallback and
    // was then patched up incrementally when the resource arrived. That patching is not equivalent to a layout
    // with the resource at hand: multicol and float state keeps positions from the first pass, inline text keeps
    // fallback metrics. Whether a page hit that path depended on what the process had rendered before, because
    // the memory cache serves a font that an earlier document loaded (it honours max-age) synchronously, which
    // is the one-pass case. Rebuild the render tree from the loaded resources so both give the same result.
    for (int pass = 0; pass < 3 && document && rebuildAfterLoads; ++pass) {
        if (RefPtr root = document->documentElement())
            root->invalidateStyleAndRenderersForSubtree();
        document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
        rebuildAfterLoads = document->cachedResourceLoader().requestCount() > 0 || hasPendingSubresourceLoads();
        if (rebuildAfterLoads) {
            settleLoads();
            for (int i = 0; i < 200; ++i)
                RunLoop::cycle();
        }
    }
    // Decode the first frame of every loaded <img> now. RenderImage::foregroundIsKnownToBeOpaqueInRect() (which makes
    // an <img> skip its own background) asks the image for its alpha, and a frame that has not been decoded yet
    // reports "has alpha". Decoding happens lazily at the first draw, so the first page that uses an image in a
    // process painted the background and every later page (memory cache hit, frame already decoded) did not:
    // the same markup rendered differently depending on what the process had rendered before (KI-3, white-space-trim-inline-block).
    if (CheckedPtr renderView = document ? document->renderView() : nullptr) {
        for (auto& renderImage : descendantsOfType<RenderImage>(*renderView)) {
            if (CachedImage* cachedImage = renderImage.cachedImage(); cachedImage && cachedImage->isLoaded()) {
                if (RefPtr image = cachedImage->imageForRenderer(&renderImage))
                    image->nativeImage();
            }
        }
    }
    // WebCore applies selection changes to the render tree (the highlight) as part of its rendering update,
    // which Margen does not run; do it here so a paint after a selection change shows the highlight (KI-6).
    if (localFrame->document() && localFrame->document()->renderView())
        localFrame->selection().updateAppearanceAfterUpdatingRendering();
    // WebCore is not on the stack here: deliver queued host callbacks (navigation and picker requests).
    flushHostCallbacks();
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
    if (m_impl->forceStandards) {
        // Quirks mode is not supported (docs/PROJECT.md 4.1): lock standards mode before the parser sees a
        // DOCTYPE, so that parsing and style both run in it.
        if (RefPtr document = frame->document()) {
            document->setCompatibilityMode(DocumentCompatibilityMode::NoQuirksMode);
            document->lockCompatibilityMode();
        }
    }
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
    m_impl->applyMediaFeatures();
}

void Page::setOverlayScrollbarsHidden(bool hidden)
{
    m_impl->overlayScrollbarsHidden = hidden;
    if (m_impl->page)
        m_impl->page->lockAllOverlayScrollbarsToHidden(hidden);
}

void Page::setForceStandardsMode(bool force)
{
    m_impl->forceStandards = force;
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
    // Scrollable areas created since the last paint start with visible overlay scrollbars: lock them too.
    if (m_impl->overlayScrollbarsHidden && m_impl->page)
        m_impl->page->lockAllOverlayScrollbarsToHidden(true);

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

namespace {
void dumpAccessibility(AXCoreObject& object, int depth, StringBuilder& out)
{
    for (int i = 0; i < depth; ++i)
        out.append("  "_s);
    out.append(roleToString(object.role()));
    String name = object.title();
    if (name.isEmpty())
        name = object.stringValue();
    if (name.isEmpty())
        name = object.description();
    if (!name.isEmpty())
        out.append(" \""_s, name, '"');
    out.append('\n');
    for (auto& child : object.unignoredChildren())
        dumpAccessibility(child.get(), depth + 1, out);
}

std::string toStdString(const String& string)
{
    CString utf8 = string.utf8();
    return std::string(utf8.data(), utf8.length());
}
} // namespace

std::string Page::accessibilityTree()
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->document())
        return { };
    m_impl->settleAndLayout();
    AXObjectCache::enableAccessibility();
    CheckedPtr cache = frame->document()->axObjectCache();
    if (!cache)
        return { };
    auto* root = cache->rootObjectForFrame(*frame);
    if (!root)
        return { };
    StringBuilder out;
    dumpAccessibility(*root, 0, out);
    return toStdString(out.toString());
}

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

#if MARGEN_INTERACTION
bool Page::mouseEvent(MouseAction action, double x, double y, MouseButton button, unsigned modifiers, int clickCount)
{
    HostCallbackScope scope(*m_impl);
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
    if (action == MouseAction::Move)
        clickCount = 0;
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

namespace {

OptionSet<PlatformEvent::Modifier> toPlatformModifiers(unsigned modifiers)
{
    OptionSet<PlatformEvent::Modifier> result;
    if (modifiers & ModShift)
        result.add(PlatformEvent::Modifier::ShiftKey);
    if (modifiers & ModCtrl)
        result.add(PlatformEvent::Modifier::ControlKey);
    if (modifiers & ModAlt)
        result.add(PlatformEvent::Modifier::AltKey);
    if (modifiers & ModMeta)
        result.add(PlatformEvent::Modifier::MetaKey);
    return result;
}

struct KeyInfo {
    int virtualKeyCode { 0 };
    String keyIdentifier;
    String code;
    String defaultText;
};

// Maps a DOM key value to what WebCore's keyboard events carry (Windows virtual key codes, legacy key
// identifiers, DOM codes). Keys that are not listed still type their text; they just have no key code.
KeyInfo keyInfoFor(const std::string& key)
{
    struct Entry {
        const char* key;
        int vk;
        const char* identifier;
        const char* code;
        const char* text;
    };
    static const Entry named[] = {
        { "Enter", 13, "Enter", "Enter", "\r" },
        { "Backspace", 8, "U+0008", "Backspace", "\b" },
        { "Tab", 9, "U+0009", "Tab", "\t" },
        { "Escape", 27, "U+001B", "Escape", "\x1B" },
        { "Delete", 46, "U+007F", "Delete", "\x7F" },
        { "ArrowLeft", 37, "Left", "ArrowLeft", "" },
        { "ArrowUp", 38, "Up", "ArrowUp", "" },
        { "ArrowRight", 39, "Right", "ArrowRight", "" },
        { "ArrowDown", 40, "Down", "ArrowDown", "" },
        { "Home", 36, "Home", "Home", "" },
        { "End", 35, "End", "End", "" },
        { "PageUp", 33, "PageUp", "PageUp", "" },
        { "PageDown", 34, "PageDown", "PageDown", "" },
        { " ", 32, "U+0020", "Space", " " },
    };
    for (auto& entry : named) {
        if (key == entry.key)
            return { entry.vk, String::fromLatin1(entry.identifier), String::fromLatin1(entry.code), String::fromLatin1(entry.text) };
    }
    if (key.size() == 1) {
        char c = key[0];
        char buffer[16];
        if (c >= 'a' && c <= 'z') {
            char upper = static_cast<char>(c - 'a' + 'A');
            snprintf(buffer, sizeof buffer, "U+%04X", upper);
            return { upper, String::fromLatin1(buffer), String::fromLatin1((std::string("Key") + upper).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
        if (c >= 'A' && c <= 'Z') {
            snprintf(buffer, sizeof buffer, "U+%04X", c);
            return { c, String::fromLatin1(buffer), String::fromLatin1((std::string("Key") + c).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
        if (c >= '0' && c <= '9') {
            snprintf(buffer, sizeof buffer, "U+%04X", c);
            return { c, String::fromLatin1(buffer), String::fromLatin1((std::string("Digit") + c).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
    }
    return { };
}

} // namespace

bool Page::wheelEvent(double x, double y, double deltaX, double deltaY, unsigned modifiers)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();
    auto platformModifiers = toPlatformModifiers(modifiers);
    // WebCore's wheel deltas point the way the content moves; the DOM's point the way the user scrolls.
    constexpr float pixelsPerTick = 40;
    PlatformWheelEvent event(IntPoint(static_cast<int>(x), static_cast<int>(y)), IntPoint(static_cast<int>(x), static_cast<int>(y)),
        static_cast<float>(-deltaX), static_cast<float>(-deltaY), static_cast<float>(-deltaX) / pixelsPerTick, static_cast<float>(-deltaY) / pixelsPerTick,
        PlatformWheelEventGranularity::ScrollByPixelWheelEvent,
        platformModifiers.contains(PlatformEvent::Modifier::ShiftKey), platformModifiers.contains(PlatformEvent::Modifier::ControlKey),
        platformModifiers.contains(PlatformEvent::Modifier::AltKey), platformModifiers.contains(PlatformEvent::Modifier::MetaKey));
    auto result = frame->eventHandler().handleWheelEvent(event, { WheelEventProcessingSteps::SynchronousScrolling, WheelEventProcessingSteps::BlockingDOMEventDispatch });
    m_impl->settleAndLayout();
    return result.first.wasHandled();
}

bool Page::keyEvent(KeyAction action, const std::string& key, const std::string& text, unsigned modifiers)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();
    KeyInfo info = keyInfoFor(key);
    String typed = text.empty() ? info.defaultText : String::fromUTF8(text.c_str());
    if (key == "Enter" && !text.empty())
        typed = "\r"_s; // WebCore expects a carriage return for Enter
    // A key that is itself a single character types that character (punctuation, symbols).
    if (typed.isEmpty() && !info.virtualKeyCode && text.empty()) {
        String keyAsText = String::fromUTF8(key.c_str());
        if (keyAsText.length() == 1 && keyAsText[0] >= 0x20)
            typed = keyAsText;
    }
    auto platformModifiers = toPlatformModifiers(modifiers);
    // Shortcuts (Ctrl or Meta held) produce no text.
    if (platformModifiers.contains(PlatformEvent::Modifier::ControlKey) || platformModifiers.contains(PlatformEvent::Modifier::MetaKey))
        typed = emptyString();
    String keyName = String::fromUTF8(key.c_str());
    PlatformKeyboardEvent event(action == KeyAction::Down ? PlatformEvent::Type::KeyDown : PlatformEvent::Type::KeyUp,
        action == KeyAction::Down ? typed : emptyString(), action == KeyAction::Down ? typed : emptyString(), keyName, info.code, info.keyIdentifier,
        info.virtualKeyCode, false, false, false, platformModifiers, MonotonicTime::now());
    bool handled = frame->eventHandler().keyEvent(event);
    m_impl->settleAndLayout();
    return handled;
}

bool Page::insertText(const std::string& text)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    bool handled = frame->editor().insertText(String::fromUTF8(text.c_str()), nullptr);
    m_impl->settleAndLayout();
    return handled;
}

bool Page::setComposition(const std::string& text, unsigned cursor)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    String composition = String::fromUTF8(text.c_str());
    Vector<CompositionUnderline> underlines;
    underlines.append(CompositionUnderline(0, composition.length(), CompositionUnderlineColor::TextColor, Color::black, false));
    frame->editor().setComposition(composition, underlines, { }, { }, cursor, cursor);
    m_impl->settleAndLayout();
    return true;
}

bool Page::commitComposition(const std::string& text)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    frame->editor().confirmComposition(String::fromUTF8(text.c_str()));
    m_impl->settleAndLayout();
    return true;
}

bool Page::cancelComposition()
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    // WebCore's own cancelComposition only abandons the composition state and leaves the text in place (the
    // platform is expected to have removed it). The host's cancel means "discard what I was composing", so
    // replace the uncommitted text with nothing.
    if (!frame->editor().hasComposition())
        return false;
    frame->editor().confirmComposition(emptyString());
    m_impl->settleAndLayout();
    return true;
}

void Page::setFocused(bool focused)
{
    HostCallbackScope scope(*m_impl);
    if (!m_impl->page)
        return;
    m_impl->page->focusController().setActive(focused);
    m_impl->page->focusController().setFocused(focused);
    // WebCore matches :focus lazily against the page's focus state and does not restyle when only that
    // state changes, so restyle the focused element and its ancestors ourselves.
    if (RefPtr frame = m_impl->frame(); frame && frame->document()) {
        for (RefPtr element = frame->document()->focusedElement(); element; element = element->parentElementInComposedTree())
            element->invalidateStyle();
    }
    m_impl->settleAndLayout();
}

bool Page::focusElement(const std::string& elementId)
{
    HostCallbackScope scope(*m_impl);
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    element->focus();
    m_impl->settleAndLayout();
    return true;
}

std::string Page::focusedElementId()
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->document())
        return { };
    RefPtr focused = frame->document()->focusedElement();
    if (!focused)
        return { };
    CString utf8 = focused->getIdAttribute().string().utf8();
    return std::string(utf8.data(), utf8.length());
}

std::string Page::selectedText()
{
    RefPtr frame = m_impl->frame();
    if (!frame)
        return { };
    CString utf8 = frame->editor().selectedText().utf8();
    return std::string(utf8.data(), utf8.length());
}

namespace {
bool runEditorCommand(Page::Impl& impl, const char* name)
{
    HostCallbackScope scope(impl);
    RefPtr frame = impl.frame();
    if (!frame)
        return false;
    bool done = frame->editor().command(String::fromLatin1(name)).execute();
    impl.settleAndLayout();
    return done;
}
} // namespace

bool Page::selectAll() { return runEditorCommand(*m_impl, "SelectAll"); }
bool Page::copy() { return runEditorCommand(*m_impl, "Copy"); }
bool Page::cut() { return runEditorCommand(*m_impl, "Cut"); }
bool Page::paste() { return runEditorCommand(*m_impl, "Paste"); }
#endif // MARGEN_INTERACTION

void Page::scrollTo(double x, double y)
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->view())
        return;
    m_impl->settleAndLayout();
    frame->view()->setScrollPosition(IntPoint(static_cast<int>(x), static_cast<int>(y)));
    m_impl->settleAndLayout();
}

void Page::scrollPosition(double& x, double& y)
{
    x = y = 0;
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->view())
        return;
    auto position = frame->view()->scrollPosition();
    x = position.x();
    y = position.y();
}

bool Page::scrollElementTo(const std::string& elementId, double x, double y)
{
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    m_impl->settleAndLayout();
    element->setScrollLeft(static_cast<int>(x));
    element->setScrollTop(static_cast<int>(y));
    m_impl->settleAndLayout();
    return true;
}

bool Page::elementScrollPosition(const std::string& elementId, double& x, double& y)
{
    x = y = 0;
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    m_impl->settleAndLayout();
    x = element->scrollLeft();
    y = element->scrollTop();
    return true;
}

bool Page::scrollToFragment(const std::string& fragment)
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->view() || !frame->document())
        return false;
    m_impl->settleAndLayout();
    URL url = frame->document()->url();
    url.setFragmentIdentifier(String::fromUTF8(fragment.c_str()));
    bool found = frame->view()->scrollToFragment(url);
    m_impl->settleAndLayout();
    return found;
}

#if MARGEN_INTERACTION
bool Page::completePicker(uint32_t id, const PickerResult& result)
{
    HostCallbackScope scope(*m_impl);
    auto it = m_impl->pickers.find(id);
    if (it == m_impl->pickers.end())
        return false;
    auto pending = std::move(it->second);
    m_impl->pickers.erase(it);
    if (pending.complete)
        pending.complete(result);
    m_impl->settleAndLayout();
    return true;
}

bool Page::cancelPicker(uint32_t id)
{
    HostCallbackScope scope(*m_impl);
    auto it = m_impl->pickers.find(id);
    if (it == m_impl->pickers.end())
        return false;
    auto pending = std::move(it->second);
    m_impl->pickers.erase(it);
    if (pending.cancel)
        pending.cancel();
    m_impl->settleAndLayout();
    return true;
}

bool Page::showPicker(const std::string& elementId)
{
    HostCallbackScope scope(*m_impl);
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    m_impl->settleAndLayout();
    // The host's trigger counts as the user's activation.
    UserGestureIndicator gesture(IsProcessingUserGesture::Yes, &element->document());
    if (RefPtr input = dynamicDowncast<HTMLInputElement>(*element))
        return !input->showPicker().hasException();
    if (RefPtr select = dynamicDowncast<HTMLSelectElement>(*element))
        return !select->showPicker().hasException();
    return false;
}
#endif // MARGEN_INTERACTION

void Page::visitedLinksChanged()
{
    if (m_impl->page)
        m_impl->page->invalidateStylesForAllLinks();
    m_impl->settleAndLayout();
}

int Page::seekAnimations(double milliseconds)
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->document())
        return 0;
    m_impl->settleAndLayout();
    int moved = 0;
    for (auto& animation : frame->document()->getAnimations()) {
        if (animation->pause().hasException())
            continue;
        if (animation->setCurrentTime(WebAnimationTime(Seconds::fromMilliseconds(milliseconds))).hasException())
            continue;
        ++moved;
    }
    m_impl->settleAndLayout();
    return moved;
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
        WTF::initialize();
        WTF::initializeMainThread();
        ensurePlatformStrategiesInstalled();
        // Before the first ImageBuffer, Path or Gradient; the static initializer in SkiaPaintBackend.cpp installs the same backend.
        WebCore::installSkiaPaintBackend();
#if MARGEN_INTERACTION
        setEmptyEditorKeyboardEventHandler(&Margen::handleKeyboardEvent);
#endif
    });
    std::unique_ptr<Engine> engine(new Engine);
    engine->m_impl = std::make_unique<Impl>();
    liveEngine = engine->m_impl.get();
#if MARGEN_INTERACTION
    // The clipboard is the host's: copy and cut go to HostClient::onClipboardWrite, paste reads
    // HostClient::clipboardReadText.
    Impl* impl = liveEngine;
    ClipboardBridge bridge;
    bridge.write = [impl](const std::string& text, const std::string& html) {
        if (impl->client.onClipboardWrite)
            impl->client.onClipboardWrite(impl->client.userData, text.c_str(), html.c_str());
    };
    bridge.readText = [impl](std::string& text) {
        if (!impl->client.clipboardReadText)
            return false;
        const char* value = impl->client.clipboardReadText(impl->client.userData);
        if (!value)
            return false;
        text = value;
        return true;
    };
    setClipboardBridge(std::move(bridge));
#endif
    return engine;
}

Engine::~Engine()
{
    if (m_impl.get() == liveEngine) {
#if MARGEN_INTERACTION
        setClipboardBridge({ });
#endif
        liveEngine = nullptr;
    }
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
