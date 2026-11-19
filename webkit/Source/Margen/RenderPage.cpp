// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderPage.h"

#include "MargenPlatformStrategies.h"
#include <JavaScriptCore/InitializeThreading.h>
#include <WebCore/Color.h>
#include <WebCore/DestinationColorSpace.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentLoader.h>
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
#include <WebCore/Settings.h>
#include <WebCore/SharedBuffer.h>
#include <cstring>
#include <mutex>
#include <pal/SessionID.h>
#include <wtf/MainThread.h>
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
    page->settings().setScriptEnabled(false);
    page->settings().setAcceleratedCompositingEnabled(false);

    RefPtr frame = page->localMainFrame();
    if (!frame) {
        error = "no main frame";
        return false;
    }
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

    if (RefPtr document = frame->document())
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
