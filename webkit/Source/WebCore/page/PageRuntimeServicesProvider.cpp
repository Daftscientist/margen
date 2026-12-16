/*
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2008, 2009, 2010, 2011 Google Inc. All rights reserved.
 * Copyright (C) 2011 Igalia S.L.
 * Copyright (C) 2011 Motorola Mobility. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "EngineDOMLayers.h"
#include "Page.h"
#include "PageConfiguration.h"
#include "EmptyClients.h"
#include "DocumentPage.h"
#include "DocumentView.h"
#include "LocalFrameView.h"
#include "Settings.h"
#include "HTMLBodyElement.h"
#include "DocumentFragment.h"
#include "markup.h"

#include "MarkupVisualAppearance.h"
#include "LocalFrameServices.h"
#include "TextResourceDecoder.h"
#include "DocumentWriter.h"
#include "ResourceLoadObserver.h"
#include "Performance.h"
#include "PagePasteboardContext.h"
#include "PageRuntimeServicesProvider.h"
#include "SVGImage.h"
#include "DocumentEditingController.h"
#include "AXNotificationSink.h"
#include "AccessibilityLayer.h"
#include "AccessibilityRuntimeHostImpl.h"
#include "Document.h"
#include "DocumentHost.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "FrameDestructionObserverInlines.h"
#include "FrameLoader.h"
#include "DocumentLoader.h"
#include "CachedResourceLoader.h"
#include "MemoryCache.h"
#include "LocalDOMWindow.h"
#include "Page.h"
#include <mutex>
#include <wtf/NeverDestroyed.h>
namespace WebCore {
namespace {
// Register the lazy bootstrap even when no Page has been constructed yet.
[[maybe_unused]] const bool markupProviderInitializerRegistered = [] {
    DocumentServicesProvider::registerMarkupProviderInitializer(&PageRuntimeServicesProvider::registerOnce);
    return true;
}();
}
void PageRuntimeServicesProvider::registerOnce()
{
    static std::once_flag once;
    std::call_once(once, [] {
        // G3 Z (O6): documents created before any Page see the real DOM layers (the call is once-only).
        registerEngineDOMLayers();
        static NeverDestroyed<PageRuntimeServicesProvider> provider;
        Image::setSVGImageCreator([](ImageObserver* observer) -> RefPtr<Image> {
            return SVGImage::create(observer);
        });
        // G2 L: the resource family creates the per-client container cache of an SVG image through this factory.
        SVGImageCacheHandle::setFactory([](Image& image) -> std::unique_ptr<SVGImageCacheHandle> {
            return SVGImage::createImageCache(image);
        });
        DocumentServicesProvider::registerProvider(provider.get());
    });
}
std::unique_ptr<DocumentEditing> PageRuntimeServicesProvider::createEditing(Document& document)
{
    return makeUnique<DocumentEditingController>(document);
}
// The one runtime host every accessibility sink of the page runtime uses. It is process-lifetime (never destroyed), so the
// pointer each sink keeps to it can never dangle (see AccessibilityRuntimeHost in dom/AccessibilityLayer.h).
static AccessibilityRuntimeHost& runtimeHost()
{
    static NeverDestroyed<AccessibilityRuntimeHostImpl> host;
    return host.get();
}

std::unique_ptr<AXNotificationSink> PageRuntimeServicesProvider::createAXSink(Document& document)
{
    if (!AXNotificationSink::accessibilityEnabled() || !document.frame())
        return nullptr;
    // The accessibility layer (axtree) builds the sink; the page runtime never names its implementation.
    // No layer registered means accessibility was not composed into this program, so there is no sink.
    auto* layer = accessibilityLayer();
    return layer ? layer->createSink(document, runtimeHost()) : nullptr;
}
Ref<ResourceRequester> PageRuntimeServicesProvider::createResourceRequester(Document& document, DocumentHost* host)
{
    if (host) {
        if (auto* loader = host->localFrame()->loader().activeDocumentLoader())
            return loader->cachedResourceLoader();
    }
    return CachedResourceLoader::create(nullptr);
}
void PageRuntimeServicesProvider::removeRequestFromSessionCaches(ScriptExecutionContext& context, const ResourceRequest& request)
{
    MemoryCache::removeRequestFromSessionCaches(context, request);
}

RefPtr<WindowServices> PageRuntimeServicesProvider::createWindow(Document& document)
{
    return LocalDOMWindow::create(document);
}
Ref<Page> createPageForSanitizingWebContent(Document* destinationDocument, std::optional<PageConfiguration>&& overrideConfiguration)
{
    bool useDarkAppearance = false;
    bool useElevatedUserInterfaceLevel = false;
    std::optional<FontGenericFamilies> fontGenericFamilies;
    DownloadableBinaryFontTrustedTypes fontTrustedTypes = DownloadableBinaryFontTrustedTypes::Any;

    if (destinationDocument) {
        if (RefPtr destinationPage = destinationDocument->page()) {
            bool documentNeedsDarkAppearance = [&] {
                if (RefPtr destinationFrameView = destinationDocument->view())
                    return destinationFrameView->useDarkAppearance();

                return false;
            }();

            useDarkAppearance = documentNeedsDarkAppearance && destinationPage->useDarkAppearance();
            useElevatedUserInterfaceLevel = destinationPage->useElevatedUserInterfaceLevel();
            fontGenericFamilies = destinationPage->settings().fontGenericFamilies();
            fontTrustedTypes = destinationPage->settings().downloadableBinaryFontTrustedTypes();
        }
    }

    Ref page = Page::create(*WTF::move(overrideConfiguration).or_else([] {
        return std::make_optional(pageConfigurationWithEmptyClients(std::nullopt, PAL::SessionID::defaultSessionID()));
    }));
    page->setUseColorAppearance(useDarkAppearance, useElevatedUserInterfaceLevel);
#if ENABLE(VIDEO)
    page->settings().setMediaEnabled(false);
#endif
    page->settings().setScriptEnabled(false);
    page->settings().setHTMLParserScriptingFlagPolicy(HTMLParserScriptingFlagPolicy::Enabled);
    page->settings().setAcceleratedCompositingEnabled(false);
    page->settings().setLinkPreloadEnabled(false);
    page->settings().setDownloadableBinaryFontTrustedTypes(fontTrustedTypes);

    if (fontGenericFamilies)
        page->settings().fontGenericFamilies() = *fontGenericFamilies;

    RefPtr frame = page->localMainFrame();
    if (!frame)
        return page;

    frame->setView(LocalFrameView::create(*frame, IntSize { 800, 600 }));
    frame->init();

    FrameLoader& loader = frame->loader();
    static constexpr ASCIILiteral markup = "<!DOCTYPE html><html><head><meta name='color-scheme' content='light dark'/></head><body></body></html>"_s;
    RefPtr activeDocumentLoader = loader.activeDocumentLoader();
    ASSERT(activeDocumentLoader);
    auto& writer = activeDocumentLoader->writer();
    writer.setMIMEType("text/html"_s);
    writer.begin();
    writer.insertDataSynchronously(markup);
    writer.end();
    RELEASE_ASSERT(frame->document()->body());

    return page;
}

Ref<Page> createPageForSanitizingWebContent(Document* destinationDocument)
{
    return createPageForSanitizingWebContent(destinationDocument, { });
}

String PageRuntimeServicesProvider::sanitizeMarkup(const String& rawHTML, Document* destinationDocument, MSOListQuirks msoListQuirks, NOESCAPE const Function<void(DocumentFragment&)>& fragmentSanitizer, NOESCAPE const Function<void(Element&)>& postLayoutSanitizer)
{
    Ref page = createPageForSanitizingWebContent(destinationDocument);
    RefPtr stagingDocument = page->localTopDocument();
    if (!stagingDocument)
        return String();

    auto fragment = createFragmentFromMarkup(*stagingDocument, rawHTML, emptyString(), { });

    if (fragmentSanitizer)
        fragmentSanitizer(fragment);

    return sanitizedMarkupForFragmentInDocument(WTF::move(fragment), *stagingDocument, msoListQuirks, rawHTML, postLayoutSanitizer);
}

std::unique_ptr<PasteboardContext> PageRuntimeServicesProvider::createPasteboardContext(std::optional<PageIdentifier> identifier)
{
    return PagePasteboardContext::create(WTF::move(identifier));
}

void PageRuntimeServicesProvider::allowHighPrecisionTime()
{
    Performance::allowHighPrecisionTime();
}
void PageRuntimeServicesProvider::logUserInteraction(Document& document)
{
    ResourceLoadObserver::singleton().logUserInteractionWithReducedTimeResolution(document);
}
String PageRuntimeServicesProvider::decodeDocumentBytes(DocumentWriter& writer, std::span<const uint8_t> data)
{
    String decoded = protect(writer.decoder())->decode(data);
    if (!decoded.isEmpty())
        writer.reportDataReceived();
    return decoded;
}
String PageRuntimeServicesProvider::flushDocumentBytes(DocumentWriter& writer)
{
    String decoded = protect(writer.decoder())->flush();
    if (!decoded.isEmpty())
        writer.reportDataReceived();
    return decoded;
}


void PageRuntimeServicesProvider::updateStyleForAllPagesAfterGlobalChangeInEnvironment()
{
    Page::updateStyleForAllPagesAfterGlobalChangeInEnvironment();
}
}
