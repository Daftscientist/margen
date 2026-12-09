// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/StoredCredentialsPolicy.h>
#include <wtf/Expected.h>
#include <wtf/Forward.h>
#include <wtf/ThreadSafeRefCounted.h>

namespace WebCore {

class ResourceResponse;
class SecurityOrigin;

// G2 L (decision O2): the origin a resource was requested from, as the resource family sees it. SecurityOrigin implements
// it, so resload never reaches SecurityOrigin, OriginAccessPatterns or UserContentURLPattern: the implementation applies the
// access patterns that decide cross-origin requests.
class RequestOrigin : public ThreadSafeRefCounted<RequestOrigin> {
public:
    virtual ~RequestOrigin() = default;

    // SecurityOrigin::canRequest(url, OriginAccessPatternsForWebProcess::singleton()).
    virtual bool canRequestURL(const URL&) const = 0;
    // WebCore::passesAccessControlCheck(response, policy, origin, &CrossOriginAccessControlCheckDisabler::singleton()).
    virtual Expected<void, String> passesAccessControlCheckForResponse(const ResourceResponse&, StoredCredentialsPolicy) const = 0;
    virtual String serialization() const = 0;

    // The implementing origin, for the runtime callers that need its security operations. Runtime-side accessor: resload
    // must not call it (the gate measures resload, and SecurityOrigin is only forward-declared here). It returns the upper
    // type because SecurityOrigin is the only implementer; the lower layers see nothing but the three operations above (PR #58 L3).
    virtual const SecurityOrigin& securityOrigin() const = 0;
    SecurityOrigin& securityOrigin() { return const_cast<SecurityOrigin&>(std::as_const(*this).securityOrigin()); }
};

} // namespace WebCore
