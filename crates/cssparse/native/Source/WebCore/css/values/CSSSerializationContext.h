/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <memory>
#include <wtf/HashMap.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class CSSStyleSheet;

namespace CSS {

// Opaque owner of the per-style-sheet replacement URLs. The map is keyed by CSSStyleSheet (dom/cssom), so its definition, the
// constructor that fills it and the lookup live in dom/cssom/CSSSerializationContext+CSSOM.cpp; the model only destroys it.
class StyleSheetReplacementURLs {
public:
    virtual ~StyleSheetReplacementURLs() = default;
};

struct SerializationContext {
    SerializationContext();
    SerializationContext(HashMap<WTF::String, WTF::String>&&, HashMap<Ref<CSSStyleSheet>, WTF::String>&&, bool);
    ~SerializationContext();
    SerializationContext(SerializationContext&&) = default;
    SerializationContext& operator=(SerializationContext&&) = default;

    WTF::String replacementURLStringForStyleSheet(const CSSStyleSheet&) const;

    HashMap<WTF::String, WTF::String> replacementURLStrings;
    std::unique_ptr<StyleSheetReplacementURLs> replacementURLsForStyleSheets;
    bool shouldUseResolvedURLInCSSText = false;
};

WEBCORE_EXPORT const SerializationContext& NODELETE defaultSerializationContext();

} // namespace CSS
} // namespace WebCore
