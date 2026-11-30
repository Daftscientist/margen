// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "LocalFrameServices.h"
#include "TextResourceDecoder.h"
#include "DocumentWriter.h"
#include "ResourceLoadObserver.h"
#include "Performance.h"
#include "PagePasteboardContext.h"
#include "PageRuntimeServicesProvider.h"
#include "DocumentEditingController.h"
#include "AXObjectCache.h"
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
#include <mutex>
#include <wtf/NeverDestroyed.h>
namespace WebCore {
void PageRuntimeServicesProvider::registerOnce()
{
    static std::once_flag once;
    std::call_once(once, [] {
        static NeverDestroyed<PageRuntimeServicesProvider> provider;
        DocumentServicesProvider::registerProvider(provider.get());
    });
}
std::unique_ptr<DocumentEditing> PageRuntimeServicesProvider::createEditing(Document& document)
{
    return makeUnique<DocumentEditingController>(document);
}
std::unique_ptr<AXNotificationSink> PageRuntimeServicesProvider::createAXSink(Document& document)
{
    if (!AXObjectCache::accessibilityEnabled() || !document.frame())
        return nullptr;
    return makeUnique<AXObjectCache>(*document.frame(), &document);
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

DocumentHost* PageRuntimeServicesProvider::hostForFrame(LocalFrame* frame) const
{
    return frame ? &frame->services() : nullptr;
}
WindowServices& PageRuntimeServicesProvider::servicesForWindow(LocalDOMWindow& window) const
{
    return window;
}

}
