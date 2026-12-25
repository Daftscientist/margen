/*
 * Copyright (C) 2024 Igalia S.L.
 * Copyright (c) 2026 Margen contributors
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

// FontPlatformData's platform functions on the font backend (FontBackend.h). Upstream they are the Skia port's
// (skia/FontPlatformDataSkia.cpp), on an SkFont and a HarfBuzz font; here the platform font is the backend's face, and
// these functions ask it. The Skia face itself is textshape's (SkiaFontFace).

#include "config.h"
#include "FontPlatformData.h"

#if USE(SKIA)

#include "FontBackend.h"
#include "FontCustomPlatformData.h"
#include "SharedBuffer.h"
#include <wtf/Hasher.h>

namespace WebCore {

FontPlatformData::FontPlatformData(Ref<const FontBackendFace>&& face, const FontMetadata& metadata, const FontCustomPlatformData* customPlatformData)
    : FontPlatformData(metadata, customPlatformData)
{
    m_isColorBitmapFont = face->isColorBitmapFont();
    m_face = WTF::move(face);
}

FontPlatformData::~FontPlatformData()
{
    if (m_customPlatformData) {
        // Release this font's face first, so that the web font's cache of variations can drop it if nothing else uses
        // it.
        m_face = nullptr;
        m_customPlatformData->clearUnusedVariationTypefacesCacheEntries();
    }
}

FontPlatformData FontPlatformData::cloneWithWidthVariant(const FontPlatformData& source, FontWidthVariant widthVariant)
{
    FontPlatformData copy(source);
    copy.m_metadata.widthVariant = widthVariant;
    return copy;
}

bool FontPlatformData::isFixedPitch() const
{
    return m_face && m_face->isFixedPitch();
}

unsigned FontPlatformData::hash() const
{
    return computeHash(m_face ? m_face->hash() : 0, m_isHashTableDeletedValue, m_metadata.widthVariant, m_metadata.textRenderingMode, m_metadata.orientation, m_metadata.isSyntheticBold, m_metadata.isSyntheticOblique, m_metadata.syntheticObliqueAngle, m_metadata.metricsOverride);
}

bool FontPlatformData::platformIsEqual(const FontPlatformData& other) const
{
    if (!m_face || !other.m_face)
        return m_face == other.m_face;
    return m_face->isEqual(*other.m_face);
}

#if !LOG_DISABLED
String FontPlatformData::description() const
{
    return String();
}
#endif

String FontPlatformData::familyName() const
{
    return m_face ? m_face->familyName() : String();
}

RefPtr<SharedBuffer> FontPlatformData::openTypeTable(uint32_t table) const
{
    return m_face ? m_face->openTypeTable(table) : nullptr;
}

void FontPlatformData::updateSize(float size)
{
    m_metadata.pointSize = size;
    if (m_face)
        m_face = m_face->copyWithSize(size);
}

Vector<FontPlatformData::FontVariationAxis> FontPlatformData::variationAxes(ShouldLocalizeAxisNames shouldLocalizeAxisNames) const
{
    return m_face ? m_face->variationAxes(shouldLocalizeAxisNames) : Vector<FontVariationAxis> { };
}

} // namespace WebCore

#endif // USE(SKIA)
