/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * (C) 2002-2003 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2002-2025 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include <WebCore/CSSResourceSlot.h>
#include <WebCore/LoadedFromOpaqueSource.h>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/RefPtr.h>
#include <wtf/URL.h>
#include <wtf/text/ASCIILiteral.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

struct CSSImportRequest {
    String charset;
    bool isUserStyleSheet { false };
    LoadedFromOpaqueSource loadedFromOpaqueSource { LoadedFromOpaqueSource::No };
};

enum class StyleSheetRejection : uint8_t { StrictMIMEType, Nosniff, CrossOriginMIMEType };

class CSSImportFetch : public CSSResourceSlot {
public:
    virtual URL url() const = 0;
    virtual bool isCORSSameOrigin() const = 0;
    virtual bool mimeTypeAllowedByNosniff() const = 0;
    virtual bool errorOccurred() const = 0;
    virtual String sheetText(bool strictMIMETypeCheck, bool* hasValidMIMEType = nullptr, bool* hasHTTPStatusOK = nullptr) const = 0;
    // Register only after the caller sets m_loading and notifies the dynamic-sheet owner.
    // stop() unregisters before a replacement request, even if other slot references survive.
    virtual void start() = 0;
    virtual void stop() = 0;
};

class CSSImportFetchClient : public AbstractCanMakeCheckedPtr, public AbstractRefCounted {
public:
    virtual ~CSSImportFetchClient() = default;
    virtual void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral charset, const CSSImportFetch&) = 0;
};

class StyleSheetContentsClient : public AbstractCanMakeCheckedPtr {
public:
    virtual ~StyleSheetContentsClient() = default;
    // Discriminator for checked downcasts; CSSStyleSheet overrides it (one override serves StyleSheet too).
    virtual bool isCSSStyleSheet() const { return false; }
    virtual bool hasOwner() const = 0;
    // Owner and document host must exist. Callers return silently when false,
    // before URL resolution and the cycle check, at the old document/host guard.
    virtual bool canRequestImports() const = 0;
    virtual URL completeURLForImport(const String&) const = 0;
    virtual bool isSameOriginRequest(const URL&) const = 0;
    virtual void reportStyleSheetNotParsed(StyleSheetRejection, const URL&) = 0;
    virtual bool ownerSheetLoaded() = 0;
    virtual void notifyLoadedSheetAndAllCriticalSubresources(bool errorOccurred) = 0;
    virtual void startLoadingDynamicSheet() = 0;
    // Call only after canRequestImports() succeeds; null means the request failed.
    // Remove the previous client after constructing the request, at the original call position.
    virtual RefPtr<CSSImportFetch> requestImport(URL&&, const CSSImportRequest&, CSSImportFetchClient&, CSSImportFetch* previousFetch = nullptr) = 0;
};

} // namespace WebCore
