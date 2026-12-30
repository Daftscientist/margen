// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"

#include "EngineImpl.h"
#include "Internal.h"
#if MARGEN_INTERACTION
#include "MargenClipboard.h"
#include "MargenEditing.h"
#endif
#include "MargenClients.h"
#include "MargenComposition.h"
#include "MargenLoaderStrategy.h"
#include "MargenPlatformStrategies.h"
#include "MargenResources.h"
#include "WebKitDefaults.h"
#include "snapshot/SnapshotCapture.h"
#include "snapshot/SnapshotModel.h"
#include <WebCore/CachedResourceLoader.h>
#include <WebCore/AXCoreObject.h>
#include <WebCore/AXObjectCache.h>
#include <WebCore/AXObjectCacheDocument.h>
#include <WebCore/AXTreeDump.h>
#include <WebCore/AnimationTimeline.h>
#include <WebCore/AnimationTimelinesController.h>
#include <WebCore/AccessibilityObject.h>
#include <WebCore/Color.h>
#include <WebCore/ContentVisibilityDocumentState.h>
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
#include <WebCore/ScrollingCoordinatorTypes.h>
#include <WebCore/StyleScope.h>
#include "StyleDocumentScope.h"
#include <WebCore/DocumentInlines.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/NodeInlines.h>
#include <WebCore/NodeTraversal.h>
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
#include <WebCore/RenderTreeAsText.h>
#include <WebCore/CachedImage.h>
#include <WebCore/Image.h>
#include <WebCore/NativeImage.h>
#include <WebCore/RenderImage.h>
#include <WebCore/RenderDescendantIterator.h>
#include <WebCore/RenderView.h>
#include <WebCore/SandboxFlags.h>
#include <WebCore/Settings.h>
#include <WebCore/SharedBuffer.h>
#include <WebCore/TextResourceDecoder.h>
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

// CSS properties WebKit ships behind a Settings flag that defaults to off. Margen turns a flag on when the
// parser and the computed style are done for what the property accepts, even if layout or painting of it
// is not (docs/DECISIONS.md, "CSS feature flags"). What each one still lacks is listed in docs/STUBS.md.
// Set here, after the WebKit defaults, so every host page and every test page gets the same profile.
void enableCompleteCSSFeatures(Settings& settings)
{
    // block-step-size, -insert, -align, -round and the block-step shorthand.
    settings.setCSSRhythmicSizingEnabled(true);
    settings.setCSSOverflowClipMarginEnabled(true);
    // line-clamp, max-lines, block-ellipsis and continue, with the grammar of the current CSS Overflow 4 draft.
    settings.setCSSLineClampEnabled(true);
    // font-synthesis-style: oblique-only, and word-break: auto-phrase (ICU finds no phrase boundaries, so it breaks between words as normal does).
    settings.setCSSFontSynthesisStyleObliqueOnlyEnabled(true);
    settings.setCSSWordBreakAutoPhraseEnabled(true);
    settings.setCSSTextSpacingTrimEnabled(true);
    settings.setCSSTextGroupAlignEnabled(true);
    // WebKit's default for this one is a runtime expression, so applyWebKitDefaults leaves it alone.
    settings.setCSSScrollbarColorEnabled(true);
    settings.setCSSTextJustifyEnabled(true);
    // display: ruby, ruby-base, ruby-text (and the two-keyword forms) in author style sheets.
    settings.setCSSRubyDisplayTypesInAuthorStylesEnabled(true);
    // Filters, paint servers, markers and clip paths in another SVG file or a data: address.
    settings.setSVGExternalResourcesEnabled(true);
    // corner-shape and its longhands (CSS Borders 4).
    settings.setCSSCornerShapeEnabled(true);
    // A child of a preserve-3d element with backface-visibility: hidden has its own plane (CSS Transforms 2).
    settings.setCSS3DTransformBackfaceVisibilityInteroperabilityEnabled(true);
    // ascent-override, descent-override and line-gap-override in @font-face rules (CSS Fonts 4).
    settings.setCSSFontFaceMetricOverrideDescriptorsEnabled(true);
}
} // namespace

// ---------------------------------------------------------------------------------------------------
// Page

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
        Style::documentScope(*document).didChangeStyleSheetEnvironment();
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
    enableCompleteCSSFeatures(page->settings());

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
    auto settleNewLoads = [&] {
        settleLoads();
        for (int i = 0; i < 200; ++i)
            RunLoop::cycle();
    };
    auto rebuildWhileLoading = [&] {
        for (int pass = 0; pass < 3 && document && rebuildAfterLoads; ++pass) {
            // The renderer of a content-visibility: auto element takes along that its contents were shown, but only after the
            // new style was computed with them shown. Forget it first, or the style and the new renderer disagree and the
            // contents get no layout when they are shown again.
            for (RefPtr<Node> node = document.get(); node; node = NodeTraversal::next(*node)) {
                if (RefPtr element = dynamicDowncast<Element>(*node); element && element->isRelevantToUser())
                    element->setContentRelevancy({ });
            }
            if (RefPtr root = document->documentElement())
                root->invalidateStyleAndRenderersForSubtree();
            document->updateLayoutIgnorePendingStylesheets();
            view->updateLayoutAndStyleIfNeededRecursive();
            rebuildAfterLoads = document->cachedResourceLoader().requestCount() > 0 || hasPendingSubresourceLoads();
            if (rebuildAfterLoads)
                settleNewLoads();
        }
    };
    rebuildWhileLoading();
    // content-visibility: auto shows the contents of an element only near the viewport. WebCore looks for these elements in
    // its rendering update, which Margen does not run. What is shown can hold more such elements, and can load resources.
    for (int pass = 0; pass < 8 && document && document->contentVisibilityDocumentState().hasObservationTargets(); ++pass) {
        if (document->contentVisibilityDocumentState().determineInitialVisibleContentVisibility() != HadInitialVisibleContentVisibilityDetermination::Yes) {
            // Nothing new. Scrolling can have moved the elements that are known already.
            document->updateIntersectionObservers();
            if (document->updateRelevancyOfContentVisibilityElements(Document::UpdateLayoutIfContentVisibilityChanged::No) != DidUpdateAnyContentRelevancy::Yes)
                break;
        }
        document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
        rebuildAfterLoads = document->cachedResourceLoader().requestCount() > 0 || hasPendingSubresourceLoads();
        if (rebuildAfterLoads)
            settleNewLoads();
        rebuildWhileLoading(); // This hides the elements again, and the next pass finds them with their resources loaded.
    }
    // Scroll and view timelines take their time from the boxes and scroll positions of a layout. Until the first one they have none, and
    // a change moves them. WebCore asks them again after the layout of its rendering update, which Margen does not run, and shows
    // the animations that moved with one more layout (https://drafts.csswg.org/scroll-animations-1/#event-loop).
    if (CheckedPtr timelines = document ? document->timelinesController() : nullptr; timelines && timelines->hasProgressBasedTimeline()) {
        timelines->updateAllScrollTimelines();
        // An animation starts when its timeline has a time. Those on the clock are left alone: the page's time does not run.
        for (Ref animation : document->getAnimations()) {
            if (RefPtr timeline = animation->timeline(); timeline && timeline->isProgressBased())
                animation->tick();
        }
        document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
    }
    // Decode the first frame of every loaded <img> now. RenderImage::foregroundIsKnownToBeOpaqueInRect() (which makes
    // an <img> skip its own background) asks the image for its alpha, and a frame that has not been decoded yet
    // reports "has alpha". Decoding happens lazily at the first draw, so the first page that uses an image in a
    // process painted the background and every later page (memory cache hit, frame already decoded) did not:
    // the same markup rendered differently depending on what the process had rendered before (KI-3, white-space-trim-inline-block).
    if (CheckedPtr renderView = document ? renderViewOf(*document) : nullptr) {
        for (auto& renderImage : descendantsOfType<RenderImage>(*renderView)) {
            if (CachedImage* cachedImage = renderImage.cachedImage(); cachedImage && cachedImage->isLoaded()) {
                if (RefPtr image = cachedImage->imageForRenderer(&renderImage))
                    image->nativeImage();
            }
        }
    }
    // The rendering update also focuses the first element with the autofocus attribute, once per page.
    if (document && document->isTopDocument()) {
        document->flushAutofocusCandidates();
        document->updateLayoutIgnorePendingStylesheets();
        view->updateLayoutAndStyleIfNeededRecursive();
    }
    // WebCore applies selection changes to the render tree (the highlight) as part of its rendering update,
    // which Margen does not run; do it here so a paint after a selection change shows the highlight (KI-6).
    if (localFrame->document() && renderViewOf(*(localFrame->document())))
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

RefPtr<DocumentLoader> Page::Impl::beginDocument(const std::string& baseURL, const std::string& mimeType)
{
    std::string error;
    if (!createWebCorePage(error))
        return nullptr;

    RefPtr mainFrame = frame();
    RefPtr loader = mainFrame->loader().activeDocumentLoader();
    if (!loader)
        return nullptr;
    auto& writer = loader->writer();
    writer.setMIMEType(String::fromUTF8(mimeType.c_str()));
    writer.begin(URL(String::fromUTF8(baseURL.c_str())));
    if (forceStandards) {
        // Quirks mode is not supported (docs/PROJECT.md 4.1): lock standards mode before the parser sees a
        // DOCTYPE, so that parsing and style both run in it.
        if (RefPtr document = mainFrame->document()) {
            document->setCompatibilityMode(DocumentCompatibilityMode::NoQuirksMode);
            document->lockCompatibilityMode();
        }
    }
    return loader;
}

bool Page::loadHTML(const std::string& content, const std::string& baseURL, const std::string& mimeType)
{
    // The XML parser does not support insertDataSynchronously, and finds the encoding itself.
    if (mimeType != "text/html")
        return loadBytes(content, baseURL, mimeType);

    RefPtr loader = m_impl->beginDocument(baseURL, mimeType);
    if (!loader)
        return false;
    auto& writer = loader->writer();
    auto bytes = std::span(reinterpret_cast<const uint8_t*>(content.data()), content.size());
    // A byte order mark tells the encoding and is not part of the document. As text it would come before
    // the DOCTYPE and open the body.
    constexpr std::array<uint8_t, 3> byteOrderMark { 0xEF, 0xBB, 0xBF };
    if (bytes.size() >= byteOrderMark.size() && std::ranges::equal(bytes.first(byteOrderMark.size()), byteOrderMark))
        bytes = bytes.subspan(byteOrderMark.size());
    writer.insertDataSynchronously(String::fromUTF8(bytes));
    writer.end();

    m_impl->settleAndLayout();
    return true;
}

bool Page::loadBytes(const std::string& content, const std::string& baseURL, const std::string& mimeType)
{
    RefPtr loader = m_impl->beginDocument(baseURL, mimeType);
    if (!loader)
        return false;
    auto& writer = loader->writer();
    auto bytes = std::span(reinterpret_cast<const uint8_t*>(content.data()), content.size());
    if (mimeType == "text/html") {
        // The document's own decoder reads the byte order mark and the <meta> tags. The text then goes to the parser in one
        // piece, as in loadHTML: appended bytes would be parsed in slices on a timer.
        auto& decoder = writer.decoder();
        auto text = decoder.decodeAndFlush(bytes);
        if (decoder.encoding().usesVisualOrdering())
            protect(m_impl->frame()->document())->setVisuallyOrdered(); // As DocumentWriter::reportDataReceived does.
        writer.insertDataSynchronously(text);
    } else {
        // Feed the XML parser bytes, as SVGImage does.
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
    CheckedPtr cache = ensureAXObjectCache(*frame->document());
    if (!cache)
        return { };
    auto* root = cache->rootObjectForDocument(*frame->document());
    if (!root)
        return { };
    return toStdString(accessibilityTreeDump(*root));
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
        composeEngine();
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
