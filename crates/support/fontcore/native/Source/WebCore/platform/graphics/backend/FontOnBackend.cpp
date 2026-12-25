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

// Font's platform functions on the font backend (FontBackend.h), in place of the Skia port's skia/FontSkia.cpp: the
// metrics, advances, bounds and character coverage of a font come from its face. A font without a face (no backend
// installed) has metrics of zero, no glyphs and no width. Building Skia text blobs stays with the Skia backend
// (textshape's FontSkia.cpp).

#include "config.h"
#include "Font.h"

#if USE(SKIA)

#include "FontBackend.h"
#include "FontTaggedSettings.h"
#include <algorithm>

namespace WebCore {

FloatRect Font::platformBoundsForGlyph(Glyph glyph) const
{
    auto* face = m_platformData.face();
    if (!m_platformData.size() || !face)
        return { };
    return face->boundsForGlyph(glyph);
}

Vector<FloatRect, Font::inlineGlyphRunCapacity> Font::platformBoundsForGlyphs(const Vector<Glyph, inlineGlyphRunCapacity>& glyphs) const
{
    auto* face = m_platformData.face();
    if (!m_platformData.size() || !face)
        return { };
    Vector<FloatRect, inlineGlyphRunCapacity> bounds(glyphs.size());
    face->boundsForGlyphs(glyphs.span(), bounds.mutableSpan());
    return bounds;
}

float Font::platformWidthForGlyph(Glyph glyph) const
{
    auto* face = m_platformData.face();
    if (!m_platformData.size() || !face)
        return 0;
    return face->advanceForGlyph(glyph);
}

void Font::platformInit()
{
    auto* face = m_platformData.face();
    if (!m_platformData.size() || !face)
        return;

    auto metrics = face->metrics();
    auto& metricsOverride = m_platformData.metadata().metricsOverride;
    if (metricsOverride.ascent)
        metrics.ascent = *metricsOverride.ascent * m_platformData.size();
    if (metricsOverride.descent)
        metrics.descent = *metricsOverride.descent * m_platformData.size();
    if (metricsOverride.lineGap)
        metrics.lineGap = *metricsOverride.lineGap * m_platformData.size();
    m_fontMetrics.setAscent(metrics.ascent);
    m_fontMetrics.setDescent(metrics.descent);
    m_fontMetrics.setLineGap(metrics.lineGap);
    // The sum of the metrics that a page sets is rounded once: 12.5% twice and 25% make half the font size, not a pixel more.
    if (metricsOverride.isEmpty())
        m_fontMetrics.setLineSpacing(lroundf(metrics.ascent) + lroundf(metrics.descent) + lroundf(metrics.lineGap));
    else
        m_fontMetrics.setLineSpacing(lroundf(metrics.ascent + metrics.descent + metrics.lineGap));
    m_fontMetrics.setCapHeight(metrics.capHeight);
    if (metrics.underlinePosition)
        m_fontMetrics.setUnderlinePosition(*metrics.underlinePosition);
    if (metrics.underlineThickness)
        m_fontMetrics.setUnderlineThickness(*metrics.underlineThickness);
    if (metrics.xHeight)
        m_fontMetrics.setXHeight(*metrics.xHeight);

    m_maxCharWidth = metrics.maxCharWidth;
    if (metrics.avgCharWidth)
        m_avgCharWidth = *metrics.avgCharWidth;

    m_fontMetrics.setUnitsPerEm(metrics.unitsPerEm);

    // The Skia port tells colour glyphs apart per font, not per glyph: a colour bitmap font is all emoji.
    if (m_platformData.isColorBitmapFont())
        m_emojiType = AllEmojiGlyphs { };
    else
        m_emojiType = NoEmojiGlyphs { };

    if (!metrics.allowsAntialiasing)
        m_allowsAntialiasing = false;
}

void Font::platformCharWidthInit()
{
    m_avgCharWidth = 0.f;
    m_maxCharWidth = 0.f;
    initCharWidths();
}

RefPtr<Font> Font::platformCreateScaledFont(const FontDescription&, float scaleFactor) const
{
    return Font::create(FontPlatformData::cloneWithSize(m_platformData, scaleFactor * m_platformData.size()), origin(), IsInterstitial::No);
}

RefPtr<Font> Font::platformCreateHalfWidthFont() const
{
    return Font::create(FontPlatformData::cloneWithWidthVariant(m_platformData, FontWidthVariant::HalfWidth), origin(), IsInterstitial::No);
}

void Font::determinePitch()
{
    m_treatAsFixedPitch = m_platformData.isFixedPitch();
}

bool Font::supportsSubstitution(SupportsFeature& support, std::initializer_list<FontTag> features) const
{
    if (support == SupportsFeature::Unknown) {
        auto* face = m_platformData.face();
        bool supportsAll = face && std::ranges::all_of(features, [&](auto& feature) {
            return face->hasSubstitutionFeature(feature);
        });
        support = supportsAll ? SupportsFeature::Yes : SupportsFeature::No;
    }
    return support == SupportsFeature::Yes;
}

bool Font::supportsSmallCaps() const
{
    return supportsSubstitution(m_supportsSmallCaps, { fontFeatureTag("smcp") });
}

bool Font::supportsAllSmallCaps() const
{
    return supportsSubstitution(m_supportsAllSmallCaps, { fontFeatureTag("smcp"), fontFeatureTag("c2sc") });
}

bool Font::supportsPetiteCaps() const
{
    return supportsSubstitution(m_supportsPetiteCaps, { fontFeatureTag("pcap") });
}

bool Font::supportsAllPetiteCaps() const
{
    return supportsSubstitution(m_supportsAllPetiteCaps, { fontFeatureTag("pcap"), fontFeatureTag("c2pc") });
}

bool Font::variantCapsSupportedForSynthesis(FontVariantCaps fontVariantCaps) const
{
    // The upstream Skia port answers that no font has capitals of its own, so it scales capital letters even for a font
    // with real small capitals. This asks the font, as WebKit does with Core Text (FontCoreText.cpp).
    switch (fontVariantCaps) {
    case FontVariantCaps::Small:
        return supportsSmallCaps();
    case FontVariantCaps::Petite:
        return supportsPetiteCaps();
    case FontVariantCaps::AllSmall:
        return supportsAllSmallCaps();
    case FontVariantCaps::AllPetite:
        return supportsAllPetiteCaps();
    default:
        // Synthesis only supports the variant-caps values listed above.
        return true;
    }
}

bool Font::platformSupportsCodePoint(char32_t character, std::optional<char32_t> variation) const
{
    auto* face = m_platformData.face();
    return face && face->glyphForCodePoint(character, variation);
}

} // namespace WebCore

#endif // USE(SKIA)
