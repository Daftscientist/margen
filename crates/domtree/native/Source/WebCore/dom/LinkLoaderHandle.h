// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G3 Z2 (M1): how dom and html reach the link loader (preload, prefetch, preconnect, dns-prefetch) without naming it. The loader
// (loader/LinkLoader.cpp: the cached resource loader, the frame loader, the style resolver) is a page-runtime class and lives above dom,
// so html/HTMLLinkElement and html/parser/HTMLDocumentParser call it through this interface, the way DocumentHost inverts the page services.
// The engine registers its implementation from registerEngineDOMLayers() (registerLinkLoading(), defined in loader/LinkLoader.cpp);
// without it (the isolated crates) DOMLayerRegistry::linkLoading() answers with a loader that never loads anything.

#include <WebCore/LinkLoadParameters.h>
#include <memory>
#include <wtf/Forward.h>

namespace WebCore {

class Document;
class LinkLoaderClient;

enum class LinkMediaAttributeCheck : uint8_t { MediaAttributeEmpty, MediaAttributeNotEmpty, SkipMediaAttributeCheck };

// One per link element (what HTMLLinkElement::m_linkLoader was): it owns the element's preload client and cached resource.
class LinkLoaderHandle {
public:
    virtual ~LinkLoaderHandle() = default;
    virtual void loadLink(const LinkLoadParameters&, Document&) = 0;
    virtual void cancelLoad() = 0;
};

class LinkLoadingService {
public:
    virtual ~LinkLoadingService() = default;
    virtual std::unique_ptr<LinkLoaderHandle> createLinkLoader(LinkLoaderClient&) = 0;
    // The Link response header of the document's main resource (HTMLDocumentParser, once the viewport is known).
    virtual void loadLinksFromHeader(const String& headerValue, const URL& baseURL, Document&, LinkMediaAttributeCheck) = 0;
};

} // namespace WebCore
