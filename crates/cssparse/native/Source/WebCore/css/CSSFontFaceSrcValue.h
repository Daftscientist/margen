/*
 * Copyright (C) 2007-2022 Apple Inc. All rights reserved.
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

#pragma once

#include "CSSResourceSlot.h"
#include "CSSURL.h"
#include "CSSValue.h"
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/Vector.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

// The element that a local() source value was synthesized for: an SVG <font-face> that describes its
// parent <font> element. SVGFontFaceElement is the only implementer; the font runtime (CSSFontFace)
// downcasts to it. The model only holds a weak reference, so no DOM type is reached from the value.
class CSSFontFaceElementReference : public AbstractRefCountedAndCanMakeWeakPtr<CSSFontFaceElementReference> {
};

class CSSFontFaceSrcLocalValue final : public CSSValue {
public:
    static Ref<CSSFontFaceSrcLocalValue> create(AtomString fontFaceName);
    ~CSSFontFaceSrcLocalValue();

    bool isEmpty() const { return m_fontFaceName.isEmpty(); }
    const AtomString& fontFaceName() const LIFETIME_BOUND { return m_fontFaceName; }

    CSSFontFaceElementReference* NODELETE fontFaceElement() const;
    void setFontFaceElement(CSSFontFaceElementReference&);

    String customCSSText(const CSS::SerializationContext&) const;
    bool NODELETE equals(const CSSFontFaceSrcLocalValue&) const;

private:
    explicit CSSFontFaceSrcLocalValue(AtomString&&);

    AtomString m_fontFaceName;
    WeakPtr<CSSFontFaceElementReference> m_element;
};

enum class FontTechnology : uint8_t {
    ColorColrv0,
    ColorColrv1,
    ColorCbdt,
    ColorSbix,
    ColorSvg,
    FeaturesAat,
    FeaturesGraphite,
    FeaturesOpentype,
    Incremental,
    Palettes,
    Variations,
    // Reserved for invalid conversion result.
    Invalid
};

inline ASCIILiteral cssTextFromFontTech(FontTechnology tech)
{
    switch (tech) {
    case FontTechnology::ColorColrv0:
        return "color-colrv0"_s;
    case FontTechnology::ColorColrv1:
        return "color-colrv1"_s;
    case FontTechnology::ColorCbdt:
        return "color-cbdt"_s;
    case FontTechnology::ColorSbix:
        return "color-sbix"_s;
    case FontTechnology::ColorSvg:
        return "color-svg"_s;
    case FontTechnology::FeaturesAat:
        return "features-aat"_s;
    case FontTechnology::FeaturesGraphite:
        return "features-graphite"_s;
    case FontTechnology::FeaturesOpentype:
        return "features-opentype"_s;
    case FontTechnology::Incremental:
        return "incremental"_s;
    case FontTechnology::Palettes:
        return "palettes"_s;
    case FontTechnology::Variations:
        return "variations"_s;
    default:
        return ""_s;
    }
}

class CSSFontFaceSrcResourceValue final : public CSSValue {
public:
    static Ref<CSSFontFaceSrcResourceValue> create(CSS::URL, String format, Vector<FontTechnology>&&);

    bool isEmpty() const { return m_location.specified.isEmpty(); }

    const CSS::URL& location() const LIFETIME_BOUND { return m_location; }
    const String& format() const LIFETIME_BOUND { return m_format; }
    const Vector<FontTechnology>& technologies() const LIFETIME_BOUND { return m_technologies; }

    // The loaded font, set by the font runtime (CSSFontFace) once a request produced a cached font.
    // Null until then; a failed or non-cached request leaves it null, so the next request retries.
    CSSResourceSlot* resourceSlot() const { return m_resourceSlot.get(); }
    void setResourceSlot(Ref<CSSResourceSlot>&& slot) { m_resourceSlot = WTF::move(slot); }

    String customCSSText(const CSS::SerializationContext&) const;
    bool customTraverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>&) const;
    bool customMayDependOnBaseURL() const;
    bool equals(const CSSFontFaceSrcResourceValue&) const;

private:
    explicit CSSFontFaceSrcResourceValue(CSS::URL&&, String&& format, Vector<FontTechnology>&&);

    CSS::URL m_location;
    String m_format;
    Vector<FontTechnology> m_technologies;
    RefPtr<CSSResourceSlot> m_resourceSlot;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_CSS_VALUE(CSSFontFaceSrcLocalValue, isFontFaceSrcLocalValue())
SPECIALIZE_TYPE_TRAITS_CSS_VALUE(CSSFontFaceSrcResourceValue, isFontFaceSrcResourceValue())
