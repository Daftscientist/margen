// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/FrameLoaderTypes.h>
#include <wtf/OptionSet.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

enum class AdvancedPrivacyProtections : uint16_t;
enum class ResourceResponseBaseTainting : uint8_t;

// Loader facts that Document members read while committing, parsing or answering security
// queries (G1 Z3). DocumentHost::committedLoadFacts() fills one value; each field keeps the
// loader its original Document member consulted, because the members run at different points:
// initSecurityContext() runs in the constructor, before the document is the frame's current one.
struct DocumentLoadFacts {
    // frame->loader().documentLoader(): the frame's committed loader, no current-document check
    // (initSecurityContext, processMetaHttpEquiv).
    bool hasDocumentLoader { false };
    ResourceResponseBaseTainting tainting { };
    int httpStatusCode { 0 }; // 0 without a committed loader

    // frame->loader().activeDocumentLoader(): the provisional loader while one exists
    // (HTTP/0.9 and Content-Disposition sandboxing, the X-Frame-Options console message).
    bool activeResponseIsHTTP09 { false };
    bool activeResponseIsAttachment { false };
    uint64_t activeMainResourceLoaderIdentifier { 0 }; // 0 without a main resource loader

    // Document::loader(): only while the document is the frame's current document, the same
    // guard as DocumentHost::currentDocumentResponse(const Document&)
    // (shouldOpenExternalURLsPolicyToPropagate, contentType, suggestedMIMEType, advancedPrivacyProtections).
    bool hasCurrentDocumentLoader { false };
    ShouldOpenExternalURLsPolicy shouldOpenExternalURLsPolicy { ShouldOpenExternalURLsPolicy::ShouldNotAllow };
    String currentContentType;
    String currentResponseMIMEType;
    OptionSet<AdvancedPrivacyProtections> advancedPrivacyProtections;
};

} // namespace WebCore
