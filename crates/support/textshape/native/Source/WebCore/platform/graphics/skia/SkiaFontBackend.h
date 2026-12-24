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

#pragma once

// The font backend on Skia and HarfBuzz, over fontconfig or, in the Cargo build (MARGEN_FONT_SET), over the font set
// (SkiaFontSet.h: the bundled fonts, or the fonts a program lists): fontcore's FontBackend interfaces (FontBackend.h), implemented
// with the Skia port's code. Upstream that code is compiled into the font classes themselves (FontSkia.cpp,
// FontPlatformDataSkia.cpp, FontCacheSkia.cpp, GlyphPageSkia.cpp, ComplexTextControllerSkia.cpp,
// FontCustomPlatformDataSkia.cpp); here it is these three classes, which the host installs with
// installSkiaFontBackend().
//
// SkiaFontFace is what a FontPlatformData holds: an SkFont at the font's size, with its HarfBuzz font and the OpenType
// features to shape with. SkiaFontCache is a font cache's part of the backend: the font manager (fontconfig's, or the
// font set's), the HarfBuzz fonts and, with fontconfig, the cache of system fallback fonts, one per thread's font
// cache. SkiaCustomFont is a web font.

#if USE(SKIA)

#include "FontBackend.h"
#include "SkiaHarfBuzzFont.h"
#include "SkiaHarfBuzzFontCache.h"
#include <hb.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkFont.h>
#include <skia/core/SkFontMgr.h>
#include <skia/core/SkTypeface.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
#include <wtf/HashMap.h>

#if defined(MARGEN_FONT_SET)
#include "SkiaFontSet.h"
#elif !OS(ANDROID) && !PLATFORM(WIN)
#include "SkiaSystemFallbackFontCache.h"
#endif

namespace WebCore {

class FontCreationContext;
class FontDescription;

// Installs the Skia font backend (FontBackend.h), once per process; later calls do nothing.
WEBCORE_EXPORT void installSkiaFontBackend();
// Whether the installed font backend is this one.
WEBCORE_EXPORT bool isSkiaFontBackendInstalled();

// The key every object of this backend answers to backendKey() with.
FontBackendKey skiaFontBackendKey();

// The horizontal advances of glyphs at the size of the font, not rounded: SkFont::getWidths(), without the rounding of
// the font's scale when the font has subpixel positions. Shaping and font metrics both measure with this, so they agree.
void skiaGlyphAdvances(const SkFont&, std::span<const SkGlyphID>, std::span<SkScalar> advances);

// What a font at this size carries besides its face. A synthetic oblique gets the angle the description asks for.
FontMetadata skiaFontMetadata(float size, const FontDescription&, bool syntheticBold, bool syntheticOblique);

// The face the default font and the generic family `serif` use. The bundled fonts include it; with fontconfig it is
// chosen when it is installed, else fontconfig's `serif`.
constexpr ASCIILiteral defaultSerifFamily = "Noto Serif"_s;

// Where a face's ascent, descent and line gap come from.
enum class VerticalMetrics : bool {
    // The font file, as upstream.
    Font,
    // Those of Times, for the default font and `serif`. Web pages and the CSS tests are made with a default font of
    // these metrics (at 16px an ascent of 14px in a line of 18px); Noto Serif's own ascent of 17px in a line of 22px
    // moves images and inline blocks in a default-font line down by a pixel or more.
    Times,
};

class SkiaFontFace final : public FontBackendFace {
public:
    static Ref<SkiaFontFace> create(sk_sp<SkTypeface>&&, const FontMetadata&, Vector<hb_feature_t>&& features, VerticalMetrics = VerticalMetrics::Font);

    // The face of a font of this backend. Fonts without a face (the empty fonts of a font cache without a backend)
    // have none: faceIfSkia answers null for them, and for faces of another backend.
    static const SkiaFontFace* faceIfSkia(const FontPlatformData&);
    static const SkiaFontFace& face(const FontPlatformData&);

    const SkFont& skFont() const LIFETIME_BOUND { return m_font; }
    // How far upright glyphs of vertical text are sheared for a synthetic oblique: the distance a point moves down per
    // unit to the right. The SkFont can only shear along the baseline, so buildTextBlob() applies this. Zero for
    // horizontal text, whose shear is in the SkFont.
    float verticalObliqueSkew() const { return m_verticalObliqueSkew; }
    SkiaHarfBuzzFont& harfBuzzFont() const { return m_hbFont.get(); }
    // The HarfBuzz font at this face's size.
    hb_font_t* hbFont() const;
    const Vector<hb_feature_t>& features() const LIFETIME_BOUND { return m_features; }

    static bool typefaceHasAnySupportedColorTable(const SkTypeface&);

    // FontBackendFace
    FontBackendKey backendKey() const final;
    Ref<FontBackendFace> copyWithSize(float) const final;
    Ref<FontBackendFace> copyWithOrientation(FontOrientation) const final;
    unsigned hash() const final;
    bool isEqual(const FontBackendFace&) const final;
    String familyName() const final;
    bool isFixedPitch() const final;
    bool isColorBitmapFont() const final;
    bool hasSubstitutionFeature(const FontTag&) const final;
    RefPtr<SharedBuffer> openTypeTable(uint32_t tag) const final;
    Vector<FontPlatformData::FontVariationAxis> variationAxes(ShouldLocalizeAxisNames) const final;
    FontBackendMetrics metrics() const final;
    std::optional<Glyph> glyphForCodePoint(char32_t, std::optional<char32_t> variation) const final;
    float advanceForGlyph(Glyph) const final;
    FloatRect boundsForGlyph(Glyph) const final;
    void boundsForGlyphs(std::span<const Glyph>, std::span<FloatRect>) const final;
    FontBackendShapedRun shape(const FontBackendShapingRequest&) const final;

private:
    SkiaFontFace(sk_sp<SkTypeface>&&, const FontMetadata&, Vector<hb_feature_t>&&, VerticalMetrics);

    FontMetadata m_metadata;
    SkFont m_font;
    const Ref<SkiaHarfBuzzFont> m_hbFont;
    Vector<hb_feature_t> m_features;
    const VerticalMetrics m_verticalMetrics;
    float m_verticalObliqueSkew { 0 };
};

class SkiaFontCache final : public FontCacheBackend {
public:
    SkiaFontCache();
    ~SkiaFontCache();

    // The Skia part of the current thread's font cache.
    static SkiaFontCache& forCurrentThread();

    // The font manager: fontconfig's, or the font manager over the active font set.
    SkFontMgr& fontManager() const;
    SkiaHarfBuzzFontCache& harfBuzzFontCache() LIFETIME_BOUND { return m_harfBuzzFontCache; }

    // The OpenType features a font description and an @font-face rule ask for, in CSS's order of precedence.
    static Vector<hb_feature_t> computeFeatures(const FontDescription&, const FontCreationContext&);

    // FontCacheBackend
    FontBackendKey backendKey() const final;
    std::optional<FontPlatformData> createFontPlatformData(const FontDescription&, const AtomString& family, const FontCreationContext&, OptionSet<FontLookupOptions>) final;
    std::optional<FontPlatformData> systemFallbackForCharacterCluster(const FontDescription&, bool preferColoredFont, StringView) final;
    std::optional<FontPlatformData> lastResortFallbackFont(const FontDescription&) final;
    Vector<String> systemFontFamilies() final;
    RefPtr<FontBackendCustomFont> createCustomFont(SharedBuffer&, const String& itemInCollection) final;
    void purgeInactiveFontData() final;
#if defined(MARGEN_FONT_SET)
    RefPtr<FontBackendFontSet> activeFontSet() final;
    void selectFontSet(Ref<FontBackendFontSet>&&) final;
#endif

private:
#if defined(MARGEN_FONT_SET)
    SkiaFontManager& manager() const;
    mutable sk_sp<SkiaFontManager> m_fontManager;
#else
    mutable sk_sp<SkFontMgr> m_fontManager;
#endif
    SkiaHarfBuzzFontCache m_harfBuzzFontCache;
#if !defined(MARGEN_FONT_SET) && !OS(ANDROID) && !PLATFORM(WIN)
    SkiaSystemFallbackFontCache m_skiaSystemFallbackFontCache;
#endif
};

// The colours a colour font paints with, as Skia takes them: a palette of the font file and the entries replaced in it.
struct SkiaFontPalette {
    int index { 0 };
    Vector<SkFontArguments::Palette::Override> overrides;

    // The palette every typeface starts with.
    bool isDefault() const { return !index && overrides.isEmpty(); }
    SkFontArguments::Palette arguments() const LIFETIME_BOUND { return { index, overrides.span().data(), static_cast<int>(overrides.size()) }; }
};

// The palette `font-palette` and the page's @font-palette-values rule choose in this font file.
SkiaFontPalette skiaFontPalette(const SkTypeface&, const FontDescription&, const FontCreationContext&);

class SkiaCustomFont final : public FontBackendCustomFont {
public:
    static Ref<SkiaCustomFont> create(sk_sp<SkTypeface>&& typeface) { return adoptRef(*new SkiaCustomFont(WTF::move(typeface))); }

    // FontBackendCustomFont
    FontPlatformData fontPlatformData(const FontDescription&, const FontCreationContext&, const FontCustomPlatformData&) final;
    void clearVariationCache() final;
    void clearUnusedVariationCacheEntries() final;

private:
    explicit SkiaCustomFont(sk_sp<SkTypeface>&&);

    sk_sp<SkTypeface> retrieveOrAddCachedTypeface(const Vector<SkFontArguments::VariationPosition::Coordinate>&, const SkiaFontPalette&);

    sk_sp<SkTypeface> m_typeface;
    HashMap<unsigned, sk_sp<SkTypeface>> m_variationTypefacesCache;
};

} // namespace WebCore

#endif // USE(SKIA)
