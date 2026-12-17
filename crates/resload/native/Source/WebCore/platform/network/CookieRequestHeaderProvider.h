/*
 * Copyright (C) 2018 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/FrameIdentifier.h>
#include <WebCore/PageIdentifier.h>
#include <optional>
#include <utility>
#include <wtf/Forward.h>
#include <wtf/URL.h>

#if HAVE(LOCALHOST_TIED_TO_LOOPBACK)
#include <WebCore/SecurityOrigin.h>
#endif

namespace WebCore {

// Cookie value types shared by platform/network and loader/CookieJar (moved out of CookieJar.h, Z2).
enum class IncludeSecureCookies : bool { No, Yes };
enum class IncludeHttpOnlyCookies : bool { No, Yes };
enum class SecureCookiesAccessed : bool { No, Yes };

struct SameSiteInfo;

// Platform-level source of the Cookie request header value. loader/CookieJar implements it, so that
// platform/network (CacheValidation) can ask for cookies without depending on the page runtime.
// Cached resources hold their provider (the document's cookie jar) for as long as they live, so it is reference
// counted; the implementation supplies the count.
class CookieRequestHeaderProvider {
public:
    virtual ~CookieRequestHeaderProvider() = default;

    virtual void ref() const = 0;
    virtual void deref() const = 0;

    static IncludeSecureCookies shouldIncludeSecureCookies(const URL& url)
    {
#if HAVE(LOCALHOST_TIED_TO_LOOPBACK)
        return shouldTreatAsPotentiallyTrustworthy(url) ? IncludeSecureCookies::Yes : IncludeSecureCookies::No;
#else
        return url.protocolIs("https"_s) ? IncludeSecureCookies::Yes : IncludeSecureCookies::No;
#endif
    }

    virtual std::pair<String, SecureCookiesAccessed> cookieRequestHeaderFieldValue(const URL& firstParty, const SameSiteInfo&, const URL&, std::optional<FrameIdentifier>, std::optional<PageIdentifier>, IncludeSecureCookies) const = 0;
};

} // namespace WebCore
