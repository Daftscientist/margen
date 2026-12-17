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
#include <WebCore/CachedResourceHandle.h>
#include <wtf/RefCounted.h>
#include <type_traits>

namespace WebCore {
class CachedImage;
class CachedCSSStyleSheet;
class CachedFont;
class CachedSVGDocumentReference;
class CSSImportFetch;
class CSSImportFetchClient;
class ResourceRequester;
struct CSSImportRequest;

template<typename T> class CachedResourceSlot final : public CSSResourceSlot, public RefCounted<CachedResourceSlot<T>> {
public:
    static Ref<CachedResourceSlot> create(const CachedResourceHandle<T>& resource)
    {
        return adoptRef(*new CachedResourceSlot(resource));
    }
    void ref() const final { RefCounted<CachedResourceSlot<T>>::ref(); }
    void deref() const final { RefCounted<CachedResourceSlot<T>>::deref(); }
    bool traverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>& handler) const final
    {
        return m_resource && handler(*this);
    }
    URL url() const final { return m_resource ? m_resource->url() : URL(); }
    bool isLoading() const final { return m_resource && m_resource->isLoading(); }
    bool loadFailedOrCanceled() const final { return m_resource && m_resource->loadFailedOrCanceled(); }
    bool needsRevalidation(CachePolicy policy) const final
    {
        return m_resource && m_resource->makeRevalidationDecision(policy) != CachedResource::RevalidationDecision::No;
    }
    ResourceKind kind() const final
    {
        if constexpr (std::is_same_v<T, CachedImage>)
            return ResourceKind::Image;
        else if constexpr (std::is_same_v<T, CachedFont>)
            return ResourceKind::Font;
        else {
            static_assert(std::is_same_v<T, CachedCSSStyleSheet>);
            return ResourceKind::StyleSheet;
        }
    }
    T* resource() const { return m_resource.get(); }
private:
    explicit CachedResourceSlot(const CachedResourceHandle<T>& resource) : m_resource(resource) { }
    CachedResourceHandle<T> m_resource;
};

// A slot of the wrong kind is a release assertion failure.
CachedImage* cachedImage(const CSSResourceSlot&);
CachedFont* cachedFont(const CSSResourceSlot&);
CachedSVGDocumentReference* cachedSVGDocumentReference(const CSSResourceSlot&);
// The import-fetch view of a style sheet resource that its owner loaded itself (HTMLLinkElement): the sheet is parsed
// and reported through the same StyleSheetContents entry points as an @import. It is never started or stopped.
Ref<CSSImportFetch> makeStyleSheetImportFetch(const CachedCSSStyleSheet&);
// Requests an @import style sheet through the given requester. The caller checks that the document has a host first.
RefPtr<CSSImportFetch> requestCSSImport(ResourceRequester&, URL&&, const CSSImportRequest&, CSSImportFetchClient&, CSSImportFetch* previousFetch = nullptr);

} // namespace WebCore
