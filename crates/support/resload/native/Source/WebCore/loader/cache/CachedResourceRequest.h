/*
 * Copyright (C) 2012 Google, Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY GOOGLE INC. ``AS IS'' AND ANY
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

#pragma once

#include <WebCore/CachedResource.h>
#include <WebCore/ResourceLoadPriority.h>
#include <WebCore/ResourceLoaderOptions.h>
#include <WebCore/ResourceRequest.h>
#include <wtf/RefPtr.h>
#include <wtf/text/AtomString.h>

namespace WebCore {

struct ContentRuleListResults;
class Page;
enum class CachePolicy : uint8_t;
enum class ReferrerPolicy : uint8_t;

bool isRequestCrossOrigin(RequestOrigin*, const URL& requestURL, const ResourceLoaderOptions&);

class CachedResourceRequest {
public:
    CachedResourceRequest(ResourceRequest&&, const ResourceLoaderOptions&, std::optional<ResourceLoadPriority> = std::nullopt, String&& charset = String());

    ResourceRequest&& releaseResourceRequest() { return WTF::move(m_resourceRequest); }
    const ResourceRequest& resourceRequest() const LIFETIME_BOUND { return m_resourceRequest; }
    ResourceRequest& resourceRequest() LIFETIME_BOUND { return m_resourceRequest; }

    const String& charset() const LIFETIME_BOUND { return m_charset; }
    void setCharset(const String& charset) { m_charset = charset; }

    const ResourceLoaderOptions& options() const LIFETIME_BOUND { return m_options; }
    void setOptions(const ResourceLoaderOptions& options) { m_options = options; }

    const std::optional<ResourceLoadPriority>& priority() const LIFETIME_BOUND { return m_priority; }
    void setPriority(std::optional<ResourceLoadPriority>&& priority) { m_priority = WTF::move(priority); }

    RequestPriority fetchPriority() const { return m_options.fetchPriority; }

    // The initiator is the local name of the element that started the load (for example "img" or "link").
    void setInitiator(const AtomString& initiatorType);
    void setInitiatorType(const AtomString&);
    const AtomString& initiatorType() const;

    bool allowsCaching() const { return m_options.cachingPolicy == CachingPolicy::AllowCaching || m_options.cachingPolicy == CachingPolicy::AllowCachingMainResourcePrefetch; }
    void setCachingPolicy(CachingPolicy policy) { m_options.cachingPolicy = policy;  }

    // Whether this request should impact request counting and delay window.onload.
    bool ignoreForRequestCount() const { return m_ignoreForRequestCount; }
    void setIgnoreForRequestCount(bool ignoreForRequestCount) { m_ignoreForRequestCount = ignoreForRequestCount; }

    void NODELETE setDestinationIfNotSet(FetchOptions::Destination);

    // For a CORS request: the request is made from the given origin (the requesting document's), and the credentials
    // and headers are set for an access-controlled fetch.
    void updateForAccessControl(RequestOrigin&);

    void NODELETE updateReferrerPolicy(ReferrerPolicy);
    void setAcceptHeaderIfNone(CachedResource::Type);
    void updateAccordingCacheMode();
    void updateAcceptEncodingHeader();
    void NODELETE updateCacheModeIfNeeded(CachePolicy);

    void NODELETE disableCachingIfNeeded();

    void removeFragmentIdentifierIfNeeded();
#if ENABLE(CONTENT_EXTENSIONS)
    void applyResults(ContentRuleListResults&&, Page*);
#endif
    bool isLinkPreload() const { return m_isLinkPreload; }
    void setIsLinkPreload() { m_isLinkPreload = true; }
    bool isLinkModulePreload() const { return m_isLinkModulePreload; }
    void setIsLinkModulePreload() { m_isLinkModulePreload = true; }

    void setOrigin(Ref<RequestOrigin>&& origin) { m_origin = WTF::move(origin); }
    RefPtr<RequestOrigin> releaseOrigin() { return WTF::move(m_origin); }
    const RequestOrigin* origin() const { return m_origin.get(); }
    RequestOrigin* origin() { return m_origin.get(); }

    bool hasFragmentIdentifier() const { return !m_fragmentIdentifier.isEmpty(); }
    String&& releaseFragmentIdentifier() { return WTF::move(m_fragmentIdentifier); }
    void clearFragmentIdentifier() { m_fragmentIdentifier = { }; }

    static String splitFragmentIdentifierFromRequestURL(ResourceRequest&);
    static String acceptHeaderValueFromType(CachedResource::Type, bool usingSecureProtocol);

    // Whether the image decoders decode video files as images; if so, image requests accept video/*. The decoders
    // are above this crate, so the engine installs the check. Without one the answer is no, which is what the
    // decoders of this port (GTK) answer anyway.
    using VideoImageSupportCheck = bool (*)();
    WEBCORE_EXPORT static void setVideoImageSupportCheck(VideoImageSupportCheck);

    void NODELETE setClientIdentifierIfNeeded(ScriptExecutionContextIdentifier);

private:
    ResourceRequest m_resourceRequest;
    String m_charset;
    ResourceLoaderOptions m_options;
    std::optional<ResourceLoadPriority> m_priority;
    AtomString m_initiatorType;
    RefPtr<RequestOrigin> m_origin;
    String m_fragmentIdentifier;
    bool m_isLinkPreload { false };
    bool m_isLinkModulePreload { false };
    bool m_ignoreForRequestCount { false };
};

} // namespace WebCore
