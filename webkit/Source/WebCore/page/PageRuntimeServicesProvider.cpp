// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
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
}
