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

#include "config.h"
#include "CachedResourceSlot.h"

#include "CachedCSSStyleSheet.h"
#include "CachedFont.h"
#include "CachedImage.h"
#include "CachedResourceRequest.h"
#include "CachedResourceRequestInitiatorTypes.h"
#include "CachedSVGDocumentReference.h"
#include "CachedStyleSheetClient.h"
#include "Document.h"
#include "ResourceRequester.h"
#include "StyleSheetContentsClient.h"
#include <wtf/CheckedPtr.h>
#include <wtf/CheckedRef.h>

namespace WebCore {

template class CachedResourceSlot<CachedImage>;
template class CachedResourceSlot<CachedFont>;
template class CachedResourceSlot<CachedCSSStyleSheet>;

CachedImage* cachedImage(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::Image);
    return static_cast<const CachedResourceSlot<CachedImage>&>(slot).resource();
}

CachedFont* cachedFont(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::Font);
    return static_cast<const CachedResourceSlot<CachedFont>&>(slot).resource();
}

CachedSVGDocumentReference* cachedSVGDocumentReference(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::SVGDocument);
    return &const_cast<CachedSVGDocumentReference&>(static_cast<const CachedSVGDocumentReference&>(slot));
}

class CachedStyleSheetImportFetch final : public CSSImportFetch, public RefCounted<CachedStyleSheetImportFetch> {
public:
    static Ref<CachedStyleSheetImportFetch> create(const CachedCSSStyleSheet& sheet)
    {
        return adoptRef(*new CachedStyleSheetImportFetch(sheet));
    }
    ResourceKind kind() const final { return ResourceKind::ImportFetch; }
    void ref() const final { RefCounted<CachedStyleSheetImportFetch>::ref(); }
    void deref() const final { RefCounted<CachedStyleSheetImportFetch>::deref(); }
    URL url() const final { return m_sheet->url(); }
    bool isLoading() const final { return m_sheet->isLoading(); }
    bool loadFailedOrCanceled() const final { return m_sheet->loadFailedOrCanceled(); }
    bool needsRevalidation(CachePolicy policy) const final
    {
        return m_sheet->makeRevalidationDecision(policy) != CachedResource::RevalidationDecision::No;
    }
    bool isCORSSameOrigin() const final { return m_sheet->isCORSSameOrigin(); }
    bool mimeTypeAllowedByNosniff() const final { return m_sheet->mimeTypeAllowedByNosniff(); }
    bool errorOccurred() const final { return m_sheet->errorOccurred(); }
    String sheetText(bool strictMIMETypeCheck, bool* hasValidMIMEType, bool* hasHTTPStatusOK) const final
    {
        return m_sheet->sheetText(strictMIMETypeCheck ? CachedCSSStyleSheet::MIMETypeCheckHint::Strict : CachedCSSStyleSheet::MIMETypeCheckHint::Lax, hasValidMIMEType, hasHTTPStatusOK);
    }
    bool traverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>& handler) const final { return handler(*this); }
    void start() final { RELEASE_ASSERT_NOT_REACHED(); }
    void stop() final { RELEASE_ASSERT_NOT_REACHED(); }
private:
    explicit CachedStyleSheetImportFetch(const CachedCSSStyleSheet& sheet)
        : m_sheet(const_cast<CachedCSSStyleSheet*>(&sheet))
    {
    }
    CachedResourceHandle<CachedCSSStyleSheet> m_sheet;
};

Ref<CSSImportFetch> makeStyleSheetImportFetch(const CachedCSSStyleSheet& sheet)
{
    return CachedStyleSheetImportFetch::create(sheet);
}

class CachedCSSImportFetch final : public CSSImportFetch, public RefCounted<CachedCSSImportFetch> {
public:
    static Ref<CachedCSSImportFetch> create(const CachedResourceHandle<CachedCSSStyleSheet>& resource, CSSImportFetchClient& client)
    {
        return adoptRef(*new CachedCSSImportFetch(resource, client));
    }
    ~CachedCSSImportFetch() { unregisterClient(); }
    ResourceKind kind() const final { return ResourceKind::ImportFetch; }
    void ref() const final { RefCounted<CachedCSSImportFetch>::ref(); }
    void deref() const final { RefCounted<CachedCSSImportFetch>::deref(); }
    URL url() const final { return m_resource->url(); }
    bool isLoading() const final { return m_resource->isLoading(); }
    bool loadFailedOrCanceled() const final { return m_resource->loadFailedOrCanceled(); }
    bool needsRevalidation(CachePolicy policy) const final
    {
        return m_resource->makeRevalidationDecision(policy) != CachedResource::RevalidationDecision::No;
    }
    bool isCORSSameOrigin() const final { return m_resource->isCORSSameOrigin(); }
    bool mimeTypeAllowedByNosniff() const final { return m_resource->mimeTypeAllowedByNosniff(); }
    bool errorOccurred() const final { return m_resource->errorOccurred(); }
    String sheetText(bool strictMIMETypeCheck, bool* hasValidMIMEType, bool* hasHTTPStatusOK) const final
    {
        return m_resource->sheetText(strictMIMETypeCheck ? CachedCSSStyleSheet::MIMETypeCheckHint::Strict : CachedCSSStyleSheet::MIMETypeCheckHint::Lax, hasValidMIMEType, hasHTTPStatusOK);
    }
    bool traverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>& handler) const final
    {
        return handler(*this);
    }
    void start() final
    {
        ASSERT(!m_registered);
        ASSERT(m_client);
        m_registered = true;
        protect(m_resource)->addClient(protect(m_adapter));
    }
    void stop() final
    {
        if (m_registered) {
            Ref protectedAdapter { m_adapter };
            unregisterClient();
            m_client = nullptr;
            return;
        }
        m_client = nullptr;
    }
private:
    void unregisterClient()
    {
        if (m_registered) {
            m_registered = false;
            protect(m_resource)->removeClient(m_adapter);
        }
    }
    class Client final : public CachedStyleSheetClient {
    public:
        Client(CachedCSSImportFetch& owner, CSSImportFetchClient& client) : m_owner(owner), m_client(client) { }
        // CachedCSSStyleSheet protects its adapter while notifying. Keep the rule alive
        // for exactly that protection, as StyleRuleImport::CachedStyleSheetClient does.
        void ref() const final { m_owner.ref(); m_client->ref(); }
        void deref() const final { m_client->deref(); m_owner.deref(); }
        void setCSSStyleSheet(const String& href, const URL& baseURL, ASCIILiteral charset, const CachedCSSStyleSheet*) final
        {
            if (m_owner.m_client)
                m_owner.m_client->importedSheetAvailable(href, baseURL, charset, m_owner);
        }
    private:
        CachedCSSImportFetch& m_owner;
        CheckedRef<CSSImportFetchClient> m_client;
    };
    CachedCSSImportFetch(const CachedResourceHandle<CachedCSSStyleSheet>& resource, CSSImportFetchClient& client)
        : m_resource(resource)
        , m_client(&client)
        , m_adapter(*this, client)
    {
    }
    CachedResourceHandle<CachedCSSStyleSheet> m_resource;
    CheckedPtr<CSSImportFetchClient> m_client;
    Client m_adapter;
    bool m_registered { false };
};

RefPtr<CSSImportFetch> requestCSSImport(Document& document, URL&& absURL, const CSSImportRequest& importRequest, CSSImportFetchClient& client, CSSImportFetch* previousFetch)
{
    RefPtr host = document.host();
    if (!host)
        return nullptr;
    CachedResourceHandle<CachedCSSStyleSheet> cachedSheet;
    // FIXME: Skip Content Security Policy check when stylesheet is in a user agent shadow tree.
    // See <https://bugs.webkit.org/show_bug.cgi?id=146663>.
    CachedResourceRequest request(WTF::move(absURL), ResourceRequester::defaultOptions(), std::nullopt, String(importRequest.charset));
    request.setInitiatorType(cachedResourceRequestInitiatorTypes().css);
    if (previousFetch)
        previousFetch->stop();
    if (importRequest.isUserStyleSheet) {
        ResourceLoaderOptions options {
            SendCallbackPolicy::DoNotSendCallbacks,
            ContentSniffingPolicy::SniffContent,
            DataBufferingPolicy::BufferData,
            StoredCredentialsPolicy::Use,
            ClientCredentialPolicy::MayAskClientForCredentials,
            FetchOptions::Credentials::Include,
            SecurityCheckPolicy::SkipSecurityCheck,
            FetchOptions::Mode::NoCors,
            CertificateInfoPolicy::DoNotIncludeCertificateInfo,
            ContentSecurityPolicyImposition::SkipPolicyCheck,
            DefersLoadingPolicy::AllowDefersLoading,
            CachingPolicy::AllowCaching
        };
        options.loadedFromOpaqueSource = importRequest.loadedFromOpaqueSource;

        request.setOptions(WTF::move(options));

        cachedSheet = protect(document.resourceRequester())->requestUserCSSStyleSheet(WTF::move(request));
    } else {
        auto options = request.options();
        options.loadedFromOpaqueSource = importRequest.loadedFromOpaqueSource;
        request.setOptions(WTF::move(options));
        if (auto result = protect(document.resourceRequester())->requestCSSStyleSheet(WTF::move(request)))
            cachedSheet = WTF::move(result.value());
        else
            cachedSheet = nullptr;
    }

    if (!cachedSheet)
        return nullptr;
    return CachedCSSImportFetch::create(cachedSheet, client);
}

} // namespace WebCore
