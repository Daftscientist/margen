// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// The font backend: the part of the font code that reads font files. Upstream each port compiles its own platform
// files into the font classes (FontSkia.cpp, FontCacheSkia.cpp, GlyphPageSkia.cpp and so on), so every crate that
// includes Font.h sees Skia's and HarfBuzz's types. Here the font classes (Font, FontCascade, FontPlatformData,
// FontCache, ComplexTextController and the rest of this crate) are the same for every backend, and what a port would
// compile in is asked of a backend through the interfaces below, which the host installs once at startup
// (installFontBackend). textshape is the backend on Skia, HarfBuzz and fontconfig.
//
// Without a backend there are no fonts: every font is an empty face of the requested size, with no glyphs, metrics of
// zero and no width, so style resolution and layout still run (text simply takes no room).

#include <WebCore/FloatPoint.h>
#include <WebCore/FloatRect.h>
#include <WebCore/FloatSize.h>
#include <WebCore/FontPlatformData.h>
#include <WebCore/FontTaggedSettings.h>
#include <WebCore/Glyph.h>
#include <WebCore/WritingMode.h>
#include <memory>
#include <optional>
#include <span>
#include <unicode/uscript.h>
#include <wtf/OptionSet.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class FontCreationContext;
class FontDescription;
class SharedBuffer;
struct FontCustomPlatformData;
enum class FontLookupOptions : uint8_t;

// Identifies the backend that made an object, so that code of the same library can find its own objects again (the
// Skia paint backend draws faces of the Skia font backend). Each backend uses the address of a static object of its
// own.
using FontBackendKey = const void*;

// What a backend measured of a face at its size, for Font. Values are in CSS pixels, rounded as the backend rounds
// them for layout.
struct FontBackendMetrics {
    float ascent { 0 };
    float descent { 0 };
    float lineGap { 0 };
    float capHeight { 0 };
    std::optional<float> xHeight;
    std::optional<float> underlinePosition;
    std::optional<float> underlineThickness;
    float maxCharWidth { 0 };
    // Absent when the face does not say; Font then measures '0'.
    std::optional<float> avgCharWidth;
    unsigned unitsPerEm { 0 };
    // False for faces that must be drawn without antialiasing (the Ahem test font).
    bool allowsAntialiasing { true };
};

// One run of text to shape with one face: characters[start, end) of the run's characters, all in one script.
struct FontBackendShapingRequest {
    std::span<const char16_t> characters;
    unsigned start { 0 };
    unsigned end { 0 };
    UScriptCode script { USCRIPT_COMMON };
    // The direction to shape in, or none for the script's own direction.
    std::optional<TextDirection> direction;
    // The computed locale (a BCP 47 language tag, from the lang attribute).
    AtomString locale;
    // False when CSS turned kerning off (font-kerning: none), which the shaper must then disable.
    bool enableKerning { true };
};

// The shaped glyphs of one run, in visual order. stringIndices[i] is the index in the request's characters of the
// first character of glyph i's cluster.
struct FontBackendShapedRun {
    Vector<Glyph> glyphs;
    Vector<FloatSize> advances;
    Vector<FloatPoint> offsets;
    Vector<unsigned> stringIndices;
    bool isLTR { true };
};

// A face the backend loaded, at the size and with the synthetic bold and oblique of one FontPlatformData, which holds
// it instead of a platform font object. Faces are immutable and shared between copies of a FontPlatformData.
class FontBackendFace : public ThreadSafeRefCounted<FontBackendFace> {
public:
    virtual ~FontBackendFace() = default;

    virtual FontBackendKey backendKey() const = 0;

    // The same face at another size.
    virtual Ref<FontBackendFace> copyWithSize(float) const = 0;
    // The same face for text of another orientation, which a synthetic oblique is slanted for.
    virtual Ref<FontBackendFace> copyWithOrientation(FontOrientation) const = 0;

    // FontPlatformData's identity: faces of the same font file, variations and features are equal.
    virtual unsigned hash() const = 0;
    virtual bool isEqual(const FontBackendFace&) const = 0;

    virtual String familyName() const = 0;
    virtual bool isFixedPitch() const = 0;
    // Whether the glyphs are colour bitmaps or colour layers (emoji fonts).
    virtual bool isColorBitmapFont() const = 0;
    // Whether the font file has glyphs for this OpenType feature (a feature with this tag in its GSUB table).
    virtual bool hasSubstitutionFeature(const FontTag&) const = 0;
    // The OpenType table with this tag, or null.
    virtual RefPtr<SharedBuffer> openTypeTable(uint32_t tag) const = 0;
    virtual Vector<FontPlatformData::FontVariationAxis> variationAxes(ShouldLocalizeAxisNames) const = 0;

    virtual FontBackendMetrics metrics() const = 0;
    // The glyph for a code point (with a variation selector, if any), or none when the face has no glyph for it.
    virtual std::optional<Glyph> glyphForCodePoint(char32_t, std::optional<char32_t> variation = std::nullopt) const = 0;
    virtual float advanceForGlyph(Glyph) const = 0;
    virtual FloatRect boundsForGlyph(Glyph) const = 0;
    // boundsForGlyph for each glyph; bounds has the same length as glyphs.
    virtual void boundsForGlyphs(std::span<const Glyph> glyphs, std::span<FloatRect> bounds) const
    {
        for (size_t i = 0; i < glyphs.size(); ++i)
            bounds[i] = boundsForGlyph(glyphs[i]);
    }

    // Shapes one run (the complex text path, ComplexTextController).
    virtual FontBackendShapedRun shape(const FontBackendShapingRequest&) const = 0;
};

// A web font as the backend loaded it from a font file (@font-face), held by FontCustomPlatformData.
class FontBackendCustomFont : public RefCounted<FontBackendCustomFont> {
public:
    virtual ~FontBackendCustomFont() = default;

    // The face for a font description: the variation axes set from the description's weight, width, slope and
    // variation settings, synthetic bold and oblique as the @font-face rule allows, the description's features. The
    // caller applies font-size-adjust.
    virtual FontPlatformData fontPlatformData(const FontDescription&, const FontCreationContext&, const FontCustomPlatformData&) = 0;

    // Memory: drops every cached variation of the face, or only those no font uses any more.
    virtual void clearVariationCache() { }
    virtual void clearUnusedVariationCacheEntries() { }
};

// The fonts a backend finds fonts in, as one value a host can select for a while: textshape's font set (the bundled
// fonts, or the fonts a program lists). The backend makes them and gives them meaning; the font classes only hold,
// compare and hand them back (FontCache::selectFontSet), so that a cascade keeps finding fonts in the set it was made
// under. A backend without sets never makes one.
class FontBackendFontSet : public ThreadSafeRefCounted<FontBackendFontSet> {
public:
    virtual ~FontBackendFontSet() = default;
};

// The part of a FontCache that finds fonts. Each thread has its font cache, and each font cache asks the backend for
// one of these the first time it needs a font.
class FontCacheBackend {
public:
    virtual ~FontCacheBackend() = default;

    virtual FontBackendKey backendKey() const = 0;

    // A font of an installed family (or of a generic family, such as -webkit-serif), or none. The caller applies
    // font-size-adjust.
    virtual std::optional<FontPlatformData> createFontPlatformData(const FontDescription&, const AtomString& family, const FontCreationContext&, OptionSet<FontLookupOptions>) = 0;
    // A system font that has glyphs for the character cluster, preferring a colour (emoji) font when asked, or none.
    // The caller applies font-size-adjust.
    virtual std::optional<FontPlatformData> systemFallbackForCharacterCluster(const FontDescription&, bool preferColoredFont, StringView) = 0;
    // The last font to use when even the default family is not found, or none (an empty face is used then).
    virtual std::optional<FontPlatformData> lastResortFallbackFont(const FontDescription&) = 0;
    virtual Vector<String> systemFontFamilies() = 0;

    // A web font from the bytes of a font file (already converted from WOFF), or null when it does not load.
    // itemInCollection names the face to use from a font collection.
    virtual RefPtr<FontBackendCustomFont> createCustomFont(SharedBuffer&, const String& itemInCollection) = 0;

    // Drops the backend's caches of fonts no longer in use.
    virtual void purgeInactiveFontData() { }

    // The font set families and fallback fonts are found in now, or null for a backend without font sets.
    virtual RefPtr<FontBackendFontSet> activeFontSet() { return nullptr; }
    // Makes a font set the active one. Called only by FontCache::selectFontSet, which first forgets what the font
    // cache found in the previous one.
    virtual void selectFontSet(Ref<FontBackendFontSet>&&) { }
};

// The installed backend.
class FontBackend {
public:
    virtual ~FontBackend() = default;

    virtual std::unique_ptr<FontCacheBackend> createFontCache() = 0;
    // Whether web fonts in this @font-face format (truetype, woff2, ...) can be loaded.
    virtual bool supportsFontFormat(const String&) = 0;
};

// Installs the backend for the life of the process, before the first font is made (fonts made before have no face).
// Installing a second backend is an error; a backend's own install function (such as
// installSkiaFontBackend) can be called more than once.
WEBCORE_EXPORT void installFontBackend(std::unique_ptr<FontBackend>&&);
// The installed backend, or null.
WEBCORE_EXPORT FontBackend* fontBackend();

} // namespace WebCore
