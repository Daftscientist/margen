// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// Style sheets that a document loads through the memory cache, seen as the import fetches StyleSheetContents parses
// (CSSImportFetch). Declared in CachedResourceSlot.h until 2026-12-17, with the slots of images, fonts and SVG
// documents, which stay there.

#pragma once

#include <WebCore/CSSResourceSlot.h>
#include <wtf/Forward.h>

namespace WebCore {

class CachedCSSStyleSheet;
class CSSImportFetch;
class CSSImportFetchClient;
class ResourceRequester;
struct CSSImportRequest;

// The import-fetch view of a style sheet resource that its owner loaded itself (HTMLLinkElement): the sheet is parsed
// and reported through the same StyleSheetContents entry points as an @import. It is never started or stopped.
Ref<CSSImportFetch> makeStyleSheetImportFetch(const CachedCSSStyleSheet&);
// Requests an @import style sheet through the given requester. The caller checks that the document has a host first.
RefPtr<CSSImportFetch> requestCSSImport(ResourceRequester&, URL&&, const CSSImportRequest&, CSSImportFetchClient&, CSSImportFetch* previousFetch = nullptr);

} // namespace WebCore
