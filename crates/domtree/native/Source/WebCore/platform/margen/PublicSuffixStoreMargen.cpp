/*
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Samuel Weinig <sam.weinig@gmail.com>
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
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

/*
 * Margen: derived from WebKitGTK 2.54.3 platform/soup/../soup/PublicSuffixStoreSoup.cpp. Modified for Margen on
 * 2026-11-20: all libsoup and GIO TLS code removed (Margen has no network layer; the host provides
 * resources). The licence above applies to this file.
 */

#include "config.h"
#include "PublicSuffixStore.h"

namespace WebCore {

// Margen carries no public suffix list (libsoup supplied one). Without it every host is treated as a
// registrable domain of its last two labels, which is the permissive rule the libsoup version already used
// for names it does not know (for example web-platform.test). Only same-site decisions are affected.
bool PublicSuffixStore::platformIsPublicSuffix(StringView) const
{
    return false;
}

String PublicSuffixStore::platformTopPrivatelyControlledDomain(StringView domain) const
{
    // The cookie format allows leading dots.
    unsigned start = 0;
    while (start < domain.length() && domain[start] == '.')
        ++start;
    auto host = domain.substring(start);
    if (host.isEmpty())
        return { };

    auto position = host.length();
    bool foundDot = false;
    while (position-- > 0) {
        if (host[position] == '.') {
            if (foundDot)
                return host.substring(position + 1).toString();
            foundDot = true;
        }
    }
    return foundDot ? host.toString() : String();
}

} // namespace WebCore
