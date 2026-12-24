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

// The Skia font backend's face (SkiaFontBackend.h): an SkFont at one size with its HarfBuzz font and features. The code
// is the Skia port's: skia/FontPlatformDataSkia.cpp (the face itself), skia/FontSkia.cpp (metrics, advances and bounds)
// and skia/GlyphPageSkia.cpp (glyph lookup), moved here when the font classes went to fontcore.

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include "FontRenderOptionsSkia.h"
#include "FontVariationsSkia.h"
#include "OpenTypeTypes.h"
#include "SharedBuffer.h"
#include <algorithm>
#include <cmath>
#include <hb-ot.h>
#include <wtf/Hasher.h>
#include <wtf/MathExtras.h>
#include <wtf/NeverDestroyed.h>

WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkFontMetrics.h>
#include <skia/core/SkStream.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

FontBackendKey skiaFontBackendKey()
{
    static const char key = 0;
    return &key;
}

void skiaGlyphAdvances(const SkFont& font, std::span<const SkGlyphID> glyphs, std::span<SkScalar> advances)
{
    // FreeType rounds the size of one font unit. For a font of 1000 units per em, a glyph 0.6em wide came out as
    // 9.00006px at 15px, which layout rounds up to the next 1/64px, so the text was wider than 1ch. At the units per em
    // divided by a power of two there is no rounding, and advances without hinting scale from there to any size. Skia takes
    // those with slight hinting too, which is the default.
    // Skia itself measures text above 256px at 64px and scales the result up (SkStrikeSpec::MakeCanonicalized), also
    // with stronger hinting, so that text is measured here too.
    // Without subpixel positions the caller rounds an advance to whole pixels. Those stay as Skia gives them: an exact
    // half would round to another pixel than in WebKit, whose test results are made in this mode.
    constexpr SkScalar largestExactlyMeasuredSize = 256;
    auto size = font.getSize();
    SkScalar measuredSize = font.getTypeface() ? font.getTypeface()->getUnitsPerEm() : 0;
    bool advancesAreHinted = font.getEdging() == SkFont::Edging::kAlias || font.getHinting() > SkFontHinting::kSlight;
    bool scales = font.isSubpixel() && (!advancesAreHinted || size > largestExactlyMeasuredSize);
    if (!scales || measuredSize <= 0) {
        font.getWidths({ glyphs.data(), glyphs.size() }, { advances.data(), advances.size() });
        return;
    }
    while (measuredSize > largestExactlyMeasuredSize)
        measuredSize /= 2;
    SkFont measuredFont = font;
    measuredFont.setSize(measuredSize);
    measuredFont.getWidths({ glyphs.data(), glyphs.size() }, { advances.data(), advances.size() });
    for (auto& advance : advances)
        advance = advance * size / measuredSize;
}

SkiaFontFace::SkiaFontFace(sk_sp<SkTypeface>&& typeface, const FontMetadata& metadata, Vector<hb_feature_t>&& features, VerticalMetrics verticalMetrics)
    : m_metadata(metadata)
    , m_font(typeface, metadata.pointSize)
    , m_hbFont(SkiaHarfBuzzFont::getOrCreate(*typeface))
    , m_features(WTF::move(features))
    , m_verticalMetrics(verticalMetrics)
{
    // FontPlatformData::platformDataInit() of the Skia port.
    m_font.setEmbolden(m_metadata.isSyntheticBold);
    if (m_metadata.isSyntheticOblique) {
        // A tangent grows without bound towards 90 degrees, which CSS allows.
        constexpr float steepestAngle = 80;
        float skew = std::tan(deg2rad(std::clamp(m_metadata.syntheticObliqueAngle, -steepestAngle, steepestAngle)));
        // Text is slanted across its line: vertical text down to the right, as FontCascadeCoreText.cpp does.
        if (m_metadata.orientation == FontOrientation::Vertical)
            m_verticalObliqueSkew = skew;
        else
            m_font.setSkewX(-skew);
    }

    auto& options = FontRenderOptions::singleton();
    bool useSubpixelPositioning = options.useSubpixelPositioning();

    m_font.setEdging(skiaFontEdging(options.antialias()));
    if (m_font.getEdging() == SkFont::Edging::kAlias) {
        // Force full hinting when antialiasing is disabled like Cairo does.
        m_font.setHinting(SkFontHinting::kFull);
    } else if (useSubpixelPositioning) {
        // Disable hinting when subpixel positioning is enabled.
        m_font.setHinting(SkFontHinting::kNone);
    } else
        m_font.setHinting(skiaFontHinting(options.hinting()));

    // Force subpixel positioning when not running tests and full hinting was not requested.
    bool forceSubpixel = !options.isHintingDisabledForTesting() && m_font.getHinting() != SkFontHinting::kFull;
    m_font.setSubpixel(forceSubpixel || useSubpixelPositioning);

    m_font.setLinearMetrics(m_font.getHinting() == SkFontHinting::kNone && m_font.isSubpixel());
}

Ref<SkiaFontFace> SkiaFontFace::create(sk_sp<SkTypeface>&& typeface, const FontMetadata& metadata, Vector<hb_feature_t>&& features, VerticalMetrics verticalMetrics)
{
    RELEASE_ASSERT(typeface);
    return adoptRef(*new SkiaFontFace(WTF::move(typeface), metadata, WTF::move(features), verticalMetrics));
}

const SkiaFontFace* SkiaFontFace::faceIfSkia(const FontPlatformData& platformData)
{
    auto* face = platformData.face();
    if (!face || face->backendKey() != skiaFontBackendKey())
        return nullptr;
    return static_cast<const SkiaFontFace*>(face);
}

const SkiaFontFace& SkiaFontFace::face(const FontPlatformData& platformData)
{
    auto* face = faceIfSkia(platformData);
    RELEASE_ASSERT(face);
    return *face;
}

FontBackendKey SkiaFontFace::backendKey() const
{
    return skiaFontBackendKey();
}

bool SkiaFontFace::typefaceHasAnySupportedColorTable(const SkTypeface& typeface)
{
    const int tablesCount = typeface.countTables();
    if (!tablesCount)
        return false;

    Vector<SkFontTableTag> tables(tablesCount);
    const int tableTagsCount = typeface.readTableTags(tables.mutableSpan());
    if (!tableTagsCount)
        return false;

    static constexpr SkFontTableTag cpalTag = SkSetFourByteTag('C', 'P', 'A', 'L');
    static constexpr SkFontTableTag colrTag = SkSetFourByteTag('C', 'O', 'L', 'R');
    static constexpr SkFontTableTag sbixTag = SkSetFourByteTag('s', 'b', 'i', 'x');
    static constexpr SkFontTableTag cbdtTag = SkSetFourByteTag('C', 'B', 'D', 'T');
    static constexpr SkFontTableTag cblcTag = SkSetFourByteTag('C', 'B', 'L', 'C');

    bool cpalFound = false;
    bool colrFound = false;
    bool cbdtFound = false;
    bool cblcFound = false;
    for (int i = 0; i < tableTagsCount; ++i) {
        switch (tables[i]) {
        case sbixTag:
            return true;
        case cpalTag:
            if (colrFound)
                return true;
            cpalFound = true;
            break;
        case colrTag:
            if (cpalFound)
                return true;
            colrFound = true;
            break;
        case cbdtTag:
            if (cblcFound)
                return true;
            cbdtFound = true;
            break;
        case cblcTag:
            if (cbdtFound)
                return true;
            cblcFound = true;
            break;
        }
    }

    return false;
}

bool SkiaFontFace::hasSubstitutionFeature(const FontTag& feature) const
{
    auto* hbFace = hb_font_get_face(hbFont());
    auto tag = HB_TAG(feature[0], feature[1], feature[2], feature[3]);
    std::array<hb_tag_t, 32> tags;
    unsigned offset = 0;
    unsigned count;
    do {
        count = tags.size();
        hb_ot_layout_table_get_feature_tags(hbFace, HB_OT_TAG_GSUB, offset, &count, tags.data());
        auto found = std::span { tags }.first(count);
        if (std::ranges::find(found, tag) != found.end())
            return true;
        offset += count;
    } while (count == tags.size());
    return false;
}

hb_font_t* SkiaFontFace::hbFont() const
{
    return m_hbFont->scaledFont(m_font, isColorBitmapFont());
}

Ref<FontBackendFace> SkiaFontFace::copyWithSize(float size) const
{
    auto metadata = m_metadata;
    metadata.pointSize = size;
    return SkiaFontFace::create(m_font.refTypeface(), metadata, Vector<hb_feature_t> { m_features }, m_verticalMetrics);
}

Ref<FontBackendFace> SkiaFontFace::copyWithOrientation(FontOrientation orientation) const
{
    auto metadata = m_metadata;
    metadata.orientation = orientation;
    return SkiaFontFace::create(m_font.refTypeface(), metadata, Vector<hb_feature_t> { m_features }, m_verticalMetrics);
}

unsigned SkiaFontFace::hash() const
{
    // FIXME: do we need to consider m_features for the hash?
    return m_font.getTypeface()->uniqueID();
}

bool SkiaFontFace::isEqual(const FontBackendFace& other) const
{
    if (other.backendKey() != skiaFontBackendKey())
        return false;
    auto& otherFace = static_cast<const SkiaFontFace&>(other);
    return SkTypeface::Equal(m_font.getTypeface(), otherFace.m_font.getTypeface()) && m_features == otherFace.m_features
        && m_verticalMetrics == otherFace.m_verticalMetrics;
}

String SkiaFontFace::familyName() const
{
    SkString familyName;
    m_font.getTypeface()->getFamilyName(&familyName);
    return String::fromUTF8(familyName.data());
}

bool SkiaFontFace::isFixedPitch() const
{
    return m_font.getTypeface()->isFixedPitch();
}

bool SkiaFontFace::isColorBitmapFont() const
{
    return m_hbFont->isColorBitmapFont();
}

static_assert(std::is_same<SkFontTableTag, OpenType::Tag>::value);

RefPtr<SharedBuffer> SkiaFontFace::openTypeTable(uint32_t table) const
{
    auto* typeface = m_font.getTypeface();
    OpenType::Tag tag = OT_MAKE_TAG(table >> 24, (table & 0xff0000) >> 16, (table & 0xff00) >> 8, (table & 0xff));
    size_t tableSize = typeface->getTableSize(tag);
    if (!tableSize)
        return nullptr;

    Vector<uint8_t> data(tableSize);
    if (typeface->getTableData(tag, 0, tableSize, data.mutableSpan().data()) != tableSize)
        return nullptr;

    return SharedBuffer::create(WTF::move(data));
}

Vector<FontPlatformData::FontVariationAxis> SkiaFontFace::variationAxes(ShouldLocalizeAxisNames) const
{
    return WTF::map(defaultFontVariationValues(*m_font.getTypeface()), [](auto&& entry) {
        auto& [tag, values] = entry;
        return FontPlatformData::FontVariationAxis { values.axisName, String(tag), values.defaultValue, values.minimumValue, values.maximumValue };
    });
}

// A Skia rectangle as a FloatRect. The engine's conversion, floatRect() in SkiaConversions.h, is defined with the Skia
// painting code (FloatRectSkia.cpp), above the font crates, so glyph bounds are converted here.
static FloatRect floatRectFromSkia(const SkRect& rect)
{
    return FloatRect(FloatPoint(rect.left(), rect.top()), FloatSize(rect.width(), rect.height()));
}

FontBackendMetrics SkiaFontFace::metrics() const
{
    SkFontMetrics metrics;
    m_font.getMetrics(&metrics);

    FontBackendMetrics result;
    result.ascent = SkScalarRoundToScalar(-metrics.fAscent);
    result.descent = SkScalarRoundToScalar(metrics.fDescent);
    result.lineGap = SkScalarToFloat(metrics.fLeading);
    if (m_verticalMetrics == VerticalMetrics::Times) {
        // Times has an ascent of 1825, a descent of 443 and a line gap of 87 units in an em of 2048. The line gap is
        // counted in the descent, so that a line of `line-height: normal` is as tall as the content area of its text,
        // as with the font's own metrics (Noto Serif has no line gap). The CSS tests compare the two: with a
        // separate line gap, an inline background is a pixel row shorter than the block of the same line.
        static constexpr float timesAscent = 1825.f / 2048;
        static constexpr float timesDescentAndLineGap = (443.f + 87.f) / 2048;
        result.ascent = SkScalarRoundToScalar(m_font.getSize() * timesAscent);
        result.descent = SkScalarRoundToScalar(m_font.getSize() * timesDescentAndLineGap);
        result.lineGap = 0;
    }
    result.capHeight = metrics.fCapHeight;

    float underlinePosition;
    if (metrics.hasUnderlinePosition(&underlinePosition))
        result.underlinePosition = underlinePosition;
    float underlineThickness;
    if (metrics.hasUnderlineThickness(&underlineThickness))
        result.underlineThickness = underlineThickness;

    if (metrics.fXHeight)
        result.xHeight = metrics.fXHeight;

    result.maxCharWidth = SkScalarRoundToInt(metrics.fXMax - metrics.fXMin);
    if (metrics.fAvgCharWidth)
        result.avgCharWidth = SkScalarToFloat(metrics.fAvgCharWidth);

    result.unitsPerEm = m_font.getTypeface()->getUnitsPerEm();

    // Ahem, the test font, is drawn without antialiasing.
    result.allowsAntialiasing = !equalIgnoringASCIICase(familyName(), "Ahem"_s);
    return result;
}

std::optional<Glyph> SkiaFontFace::glyphForCodePoint(char32_t character, std::optional<char32_t> variation) const
{
    auto glyph = m_hbFont->glyph(character, variation);
    if (!glyph)
        return std::nullopt;
    return static_cast<Glyph>(*glyph);
}

float SkiaFontFace::advanceForGlyph(Glyph glyph) const
{
    SkScalar width = 0;
    skiaGlyphAdvances(m_font, singleElementSpan(glyph), singleElementSpan(width));

    if (!m_font.isSubpixel())
        width = SkScalarRoundToInt(width);

    return SkScalarToFloat(width);
}

// The bounds of a glyph sheared down to the right about the middle of its advance (buildTextBlob() draws it so).
static void shearBoundsVertically(SkRect& bounds, float skew, SkScalar advance)
{
    auto left = skew * (bounds.left() - advance / 2);
    auto right = skew * (bounds.right() - advance / 2);
    bounds.fTop += std::min(left, right);
    bounds.fBottom += std::max(left, right);
}

FloatRect SkiaFontFace::boundsForGlyph(Glyph glyph) const
{
    SkRect bounds = m_font.getBounds(glyph, nullptr);
    if (m_verticalObliqueSkew)
        shearBoundsVertically(bounds, m_verticalObliqueSkew, advanceForGlyph(glyph));
    if (!m_font.isSubpixel()) {
        SkIRect rect;
        bounds.roundOut(&rect);
        bounds.set(rect);
    }
    return floatRectFromSkia(bounds);
}

void SkiaFontFace::boundsForGlyphs(std::span<const Glyph> glyphs, std::span<FloatRect> result) const
{
    static_assert(sizeof(Glyph) == sizeof(SkGlyphID));

    Vector<SkRect, 256> bounds(glyphs.size());
    m_font.getBounds(glyphs, bounds.mutableSpan(), nullptr);
    for (size_t i = 0; i < glyphs.size(); ++i) {
        SkRect rect = bounds[i];
        if (m_verticalObliqueSkew)
            shearBoundsVertically(rect, m_verticalObliqueSkew, advanceForGlyph(glyphs[i]));
        if (!m_font.isSubpixel()) {
            SkIRect rounded;
            rect.roundOut(&rounded);
            rect.set(rounded);
        }
        result[i] = floatRectFromSkia(rect);
    }
}

} // namespace WebCore

#endif // USE(SKIA)
