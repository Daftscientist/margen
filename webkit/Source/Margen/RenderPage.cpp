// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderPage.h"

#include "MargenPlatformStrategies.h"
#include "WebKitDefaults.h"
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
#include <WebCore/FloatSize.h>
#include <WebCore/FrameLoader.h>
#include <WebCore/GraphicsContext.h>
#include <WebCore/ImageBuffer.h>
#include <WebCore/IntRect.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/LocalFrameView.h>
#include <WebCore/Page.h>
#include <WebCore/PageConfiguration.h>
#include <WebCore/PixelBuffer.h>
#include <WebCore/PixelBufferFormat.h>
#include <WebCore/SandboxFlags.h>
#include <WebCore/Settings.h>
#include <WebCore/SharedBuffer.h>
#include <cstring>
#include <mutex>
#include <pal/SessionID.h>
#include <wtf/MainThread.h>
#include <wtf/MonotonicTime.h>
#include <wtf/RunLoop.h>
#include <wtf/URL.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

void initializeEngine()
{
    static std::once_flag once;
    std::call_once(once, [] {
        // Startup order from WebCore's own API tests (Tools/TestWebKitAPI/Tests/WebCore/TestPageHarness.h).
        JSC::initialize();
        WTF::initializeMainThread();
        ensurePlatformStrategiesInstalled();
    });
}

bool renderDocument(const std::string& utf8Content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error)
{
    initializeEngine();

    // Page, frame and document are released when this function returns.
    Ref page = Page::create(pageConfigurationWithEmptyClients(std::nullopt, PAL::SessionID::defaultSessionID()));
    // Start from WebKit's real defaults (WebCore's own are conservative; for example images do not load),
    // then apply Margen's overrides.
    applyWebKitDefaults(page->settings());
    page->settings().setScriptEnabled(false);
    // CPU rendering only for now (GPU compositing and accelerated drawing arrive with Phase 3).
    page->settings().setAcceleratedCompositingEnabled(false);
    page->settings().setAcceleratedDrawingEnabled(false);
    page->settings().setCanvasUsesAcceleratedDrawing(false);
    // Decode images synchronously so a render is complete when it returns (no repaint after a worker finishes).
    page->settings().setLargeImageAsyncDecodingEnabled(false);
    page->settings().setAnimatedImageAsyncDecodingEnabled(false);
    // Trusted profile (PROJECT.md 4.10): one origin, no cross-origin restrictions on bundled resources.
    page->settings().setAllowUniversalAccessFromFileURLs(true);
    page->settings().setAllowFileAccessFromFileURLs(true);

    RefPtr frame = page->localMainFrame();
    if (!frame) {
        error = "no main frame";
        return false;
    }
    // pageConfigurationWithEmptyClients() creates the frame fully sandboxed (an opaque origin that may not
    // load local resources). Margen documents are trusted app content: clear the flags.
    frame->updateSandboxFlags(SandboxFlags { }, Frame::NotifyUIProcess::No);
    frame->setView(LocalFrameView::create(*frame, IntSize(width, height)));
    frame->init();

    RefPtr view = frame->view();
    view->setBaseBackgroundColor(Color::white);

    RefPtr loader = frame->loader().activeDocumentLoader();
    if (!loader) {
        error = "no document loader";
        return false;
    }
    auto& writer = loader->writer();
    writer.setMIMEType(String::fromUTF8(mimeType.c_str()));
    writer.begin(URL(String::fromUTF8(url.c_str())));
    auto bytes = std::span(reinterpret_cast<const uint8_t*>(utf8Content.data()), utf8Content.size());
    if (mimeType == "text/html")
        writer.insertDataSynchronously(String::fromUTF8(bytes));
    else {
        // The XML parser does not support insertDataSynchronously; feed it bytes, as SVGImage does.
        writer.addData(SharedBuffer::create(bytes));
    }
    writer.end();

    // Loads are served from the run loop (MargenLoaderStrategy), so wait for them: first what the markup
    // references, then what style and layout discover (fonts, images used by CSS), until nothing is pending.
    RefPtr document = frame->document();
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

    auto buffer = ImageBuffer::create(FloatSize(width, height), RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!buffer) {
        error = "cannot create image buffer";
        return false;
    }
    view->paint(buffer->context(), IntRect(0, 0, width, height));

    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixels = buffer->getPixelBuffer(format, IntRect(0, 0, width, height));
    if (!pixels) {
        error = "cannot read pixels";
        return false;
    }
    auto pixelBytes = pixels->bytes();
    out.width = width;
    out.height = height;
    out.rgba.assign(pixelBytes.begin(), pixelBytes.begin() + static_cast<size_t>(width) * height * 4);
    return true;
}

} // namespace Margen
