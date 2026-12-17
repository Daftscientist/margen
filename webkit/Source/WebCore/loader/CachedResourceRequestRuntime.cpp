/*
 * Copyright (C) 2012 Google, Inc. All rights reserved.
 * Copyright (C) 2015-2025 Apple Inc. All rights reserved.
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

#include "config.h"
#include "CachedResourceRequestRuntime.h"

#include "CachedResourceRequest.h"
#include "CachedResourceRequestInitiatorTypes.h"
#include "ContentSecurityPolicy.h"
#include "CrossOriginAccessControl.h"
#include "Document.h"
#include "FrameLoader.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "OriginAccessPatterns.h"
#include "ResourceRequest.h"
#include "SecurityOrigin.h"
#include "SecurityPolicy.h"

namespace WebCore {

// The bodies below are CachedResourceRequest's former member functions, unchanged except that the request's fields are
// reached through its accessors.

void upgradeInsecureResourceRequestIfNeeded(ResourceRequest& request, Document& document, ContentSecurityPolicy::AlwaysUpgradeRequest alwaysUpgradeRequest)
{
    URL url = request.url();

    ASSERT(document.contentSecurityPolicy());
    protect(document.contentSecurityPolicy())->upgradeInsecureRequestIfNeeded(url, ContentSecurityPolicy::InsecureRequestType::Load, alwaysUpgradeRequest);

    if (url == request.url())
        return;

    request.setURL(WTF::move(url));
}

void upgradeInsecureRequestIfNeeded(CachedResourceRequest& request, Document& document, ContentSecurityPolicy::AlwaysUpgradeRequest alwaysUpgradeRequest)
{
    upgradeInsecureResourceRequestIfNeeded(request.resourceRequest(), document, alwaysUpgradeRequest);
}

void updateReferrerAndOriginHeaders(CachedResourceRequest& request, FrameLoader& frameLoader)
{
    auto& resourceRequest = request.resourceRequest();
    auto& options = request.options();

    // Implementing step 9 to 11 of https://fetch.spec.whatwg.org/#http-network-or-cache-fetch as of 16 March 2018
    URL outgoingReferrerURL;
    if (resourceRequest.hasHTTPReferrer())
        outgoingReferrerURL = URL { resourceRequest.httpReferrer() };
    else
        outgoingReferrerURL = frameLoader.outgoingReferrerURL();
    updateRequestReferrer(resourceRequest, options.referrerPolicy, outgoingReferrerURL, OriginAccessPatternsForWebProcess::singleton());

    if (!resourceRequest.httpOrigin().isEmpty())
        return;

    // This used to read the stored initiator type directly. initiatorType() returns that same value, or "other" when
    // none was set, and the elements that call setInitiator() (img, input, object, video, link, SVG image, use,
    // font-face-uri, feImage) never have the local name "fetch", so the comparison gives the same result.
    RefPtr document = frameLoader.frame().document();
    auto actualOrigin = (document && options.destination == FetchOptionsDestination::EmptyString && request.initiatorType() == cachedResourceRequestInitiatorTypes().fetch) ? Ref { document->securityOrigin() } : SecurityOrigin::create(outgoingReferrerURL);
    String outgoingOrigin;
    if (options.mode == FetchOptions::Mode::Cors)
        outgoingOrigin = actualOrigin->toString();
    else
        outgoingOrigin = SecurityPolicy::generateOriginHeader(options.referrerPolicy, resourceRequest.url(), actualOrigin, OriginAccessPatternsForWebProcess::singleton());

    FrameLoader::addHTTPOriginIfNeeded(resourceRequest, outgoingOrigin);
}

void updateUserAgentHeader(CachedResourceRequest& request, FrameLoader& frameLoader)
{
    frameLoader.applyUserAgentIfNeeded(request.resourceRequest());
}

} // namespace WebCore
