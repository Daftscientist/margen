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

// FontCache's platform functions on the font backend (FontBackend.h), in place of the Skia port's
// skia/FontCacheSkia.cpp. What does not depend on the font files (which code points never fall back, applying
// font-size-adjust, the default family of the last resort) stays here; finding fonts is the backend's FontCacheBackend.
// Without a backend no font is found, and the last resort is an empty face.

#include "config.h"
#include "FontCache.h"

#if USE(SKIA)

#include "Font.h"
#include "FontBackend.h"
#include "FontCascade.h"
#include "FontCustomPlatformData.h"
#include "FontDescription.h"
#include <wtf/text/CharacterProperties.h>
#include <wtf/unicode/CharacterNames.h>

#if PLATFORM(GTK) || (PLATFORM(WPE) && ENABLE(WPE_PLATFORM))
#include "SystemSettings.h"
#endif

namespace WebCore {

void FontCache::platformInit()
{
#if PLATFORM(GTK) || (PLATFORM(WPE) && ENABLE(WPE_PLATFORM))
    // Margen: the system font database lives below the font cache; it answers the CSS system font keywords from the
    // desktop settings the host gives (SystemSettings).
    installSystemFontsFromSettings();
#endif
}

FontCacheBackend* FontCache::backend()
{
    if (!m_backend) {
        if (auto* installed = fontBackend())
            m_backend = installed->createFontCache();
    }
    return m_backend.get();
}

RefPtr<Font> FontCache::systemFallbackForCharacterCluster(const FontDescription& description, const Font&, IsForPlatformFont, PreferColoredFont preferColoredFont, StringView stringView)
{
    auto codePoints = stringView.codePoints();
    auto codePointsIterator = codePoints.begin();
    char32_t baseCharacter = *codePointsIterator;
    ++codePointsIterator;
    if (isDefaultIgnorableCodePoint(baseCharacter) || isPrivateUseAreaCharacter(baseCharacter))
        return nullptr;

    auto* backend = this->backend();
    if (!backend)
        return nullptr;

    bool isEmoji = (codePointsIterator != codePoints.end() && *codePointsIterator == emojiVariationSelector) || preferColoredFont == PreferColoredFont::Yes;
    auto alternateFontData = backend->systemFallbackForCharacterCluster(description, isEmoji, stringView);
    if (!alternateFontData)
        return nullptr;

    // @font-face size-adjust does not affect fallback font sizes, but font-size-adjust does. The backend made the font
    // at the computed size; font-size-adjust applies now.
    alternateFontData->updateSizeWithFontSizeAdjust(description.fontSizeAdjust(), description.computedSize());
    return fontForPlatformData(*alternateFontData);
}

Vector<String> FontCache::systemFontFamilies()
{
    if (auto* backend = this->backend())
        return backend->systemFontFamilies();
    return { };
}

bool FontCache::isSystemFontForbiddenForEditing(const String&)
{
    return false;
}

Ref<Font> FontCache::lastResortFallbackFont(const FontDescription& fontDescription)
{
#if PLATFORM(WIN)
    const auto defaultFontName = "Times New Roman"_s;
#else
    const auto defaultFontName = "serif"_s;
#endif
    if (RefPtr<Font> font = fontForFamily(fontDescription, defaultFontName))
        return font.releaseNonNull();

    if (auto* backend = this->backend()) {
        if (auto platformData = backend->lastResortFallbackFont(fontDescription))
            return fontForPlatformData(*platformData);
    }

    // The last resort is never null: an empty face, with no glyphs, of the requested size.
    FontPlatformData platformData(fontDescription.computedSize(), false, false, fontDescription.orientation(), fontDescription.widthVariant(), fontDescription.textRenderingMode());
    // An empty face of size zero equals the empty slot of the font cache's table, which may not be a key. It holds nothing
    // worth sharing, so it is made each time.
    if (platformData == FontPlatformData())
        return Font::create(platformData, Font::Origin::Local);
    return fontForPlatformData(platformData);
}

Vector<FontSelectionCapabilities> FontCache::getFontSelectionCapabilitiesInFamily(const AtomString&, AllowUserInstalledFonts)
{
    return { };
}

std::unique_ptr<FontPlatformData> FontCache::createFontPlatformData(const FontDescription& fontDescription, const AtomString& family, const FontCreationContext& fontCreationContext, OptionSet<FontLookupOptions> options)
{
    auto* backend = this->backend();
    if (!backend)
        return nullptr;

    auto platformData = backend->createFontPlatformData(fontDescription, family, fontCreationContext, options);
    if (!platformData)
        return nullptr;

    platformData->updateSizeWithFontSizeAdjust(fontDescription.fontSizeAdjust(), fontDescription.computedSize());
    return makeUnique<FontPlatformData>(*platformData);
}

ASCIILiteral FontCache::platformAlternateFamilyName(const String&)
{
    return { };
}

void FontCache::platformReleaseNoncriticalMemory()
{
    for (auto& entry : m_fontCascadeCache.m_entries.values()) {
        entry->fonts->forEachRealizedFont([](const Font& font) {
            if (const auto* customPlatformData = font.platformData().customPlatformData())
                customPlatformData->clearVariationTypefacesCache();
        });
    }
}

void FontCache::platformInvalidate()
{
}

void FontCache::platformPurgeInactiveFontData()
{
    if (m_backend)
        m_backend->purgeInactiveFontData();
}

} // namespace WebCore

#endif // USE(SKIA)
