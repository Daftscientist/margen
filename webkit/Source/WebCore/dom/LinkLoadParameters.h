// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// The arguments HTMLLinkElement hands to the link loader (moved from LinkLoader.h, G3 Z2 M1). A value struct of dom and html types
// and two platform enums; the loader itself (loader/LinkLoader.h) is above dom.

#include <WebCore/LinkRelAttribute.h>
#include <WebCore/ReferrerPolicy.h>
#include <WebCore/RequestPriority.h>
#include <wtf/URL.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

struct LinkLoadParameters {
    LinkRelAttribute relAttribute;
    URL href;
    String as;
    String media;
    String mimeType;
    String crossOrigin;
    String imageSrcSet;
    String imageSizes;
    String nonce;
    ReferrerPolicy referrerPolicy { ReferrerPolicy::EmptyString };
    RequestPriority fetchPriority { RequestPriority::Auto };
};

} // namespace WebCore
