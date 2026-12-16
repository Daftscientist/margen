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

#pragma once

#include <WebCore/ContentSecurityPolicy.h>

// The page-runtime half of building a CachedResourceRequest: the steps that read the requesting document's Content
// Security Policy and the frame loader's referrer and user agent. They used to be CachedResourceRequest members; they
// live here so that CachedResourceRequest (the resource cache's request value) does not depend on Document, FrameLoader
// or ContentSecurityPolicy. CachedResourceLoader calls them while it prepares a request.

namespace WebCore {

class CachedResourceRequest;
class Document;
class FrameLoader;
class ResourceRequest;

// Rewrites an insecure (http) URL to https when the document's Content Security Policy asks for it
// (upgrade-insecure-requests), or always when alwaysUpgradeRequest is Yes (mixed content that is upgradable).
void upgradeInsecureResourceRequestIfNeeded(ResourceRequest&, Document&, ContentSecurityPolicy::AlwaysUpgradeRequest = ContentSecurityPolicy::AlwaysUpgradeRequest::No);
void upgradeInsecureRequestIfNeeded(CachedResourceRequest&, Document&, ContentSecurityPolicy::AlwaysUpgradeRequest = ContentSecurityPolicy::AlwaysUpgradeRequest::No);

// Sets the Referer header from the request's referrer policy and the frame's outgoing referrer, then the Origin
// header when the request has none (steps 9 to 11 of https://fetch.spec.whatwg.org/#http-network-or-cache-fetch).
void updateReferrerAndOriginHeaders(CachedResourceRequest&, FrameLoader&);
// Sets the User-Agent header the frame loader would send, if the request has none.
void updateUserAgentHeader(CachedResourceRequest&, FrameLoader&);

} // namespace WebCore
