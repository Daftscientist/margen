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

// A web font of the Skia font backend (SkiaCustomFont in SkiaFontBackend.h): the Skia port's
// skia/FontCustomPlatformDataSkia.cpp, moved here from FontCustomPlatformData when the font classes went to fontcore.
// It holds the font file's typeface and the typefaces made from it for variation axis settings and colour palettes. Loading
// the file is SkiaFontCache::createCustomFont; the format list is SkiaFontBackend's.

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include "ColorInterpolation.h"
#include "FontCreationContext.h"
#include "FontCustomPlatformData.h"
#include "FontDescription.h"
#include "FontPaletteValues.h"
#include "FontVariationsSkia.h"
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkData.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
#include <wtf/CheckedArithmetic.h>
#include <wtf/Hasher.h>

namespace WebCore {

// The palettes of a font file: its CPAL table. The table is as the font file has it, so every read is checked against its size.
// https://learn.microsoft.com/en-us/typography/opentype/spec/cpal
class FontFilePalettes {
public:
    // The values of palette types in the font file.
    enum class Background : uint32_t { Light = 1, Dark = 2 };

    explicit FontFilePalettes(const SkTypeface& typeface)
        : m_table(typeface.copyTableData(SkSetFourByteTag('C', 'P', 'A', 'L')))
    {
    }

    // The number of colours in each palette.
    unsigned colorCount() const { return readUInt16(2).value_or(0); }

    // The first palette that is marked as made for the background; the first of all when none is.
    int paletteForBackground(Background background) const
    {
        // Version 0 of the table has no palette types.
        auto version = readUInt16(0);
        auto count = readUInt16(paletteCountOffset);
        if (!version || !*version || !count)
            return 0;
        auto typesOffset = readUInt32(colorRecordIndicesOffset + 2 * *count);
        if (!typesOffset || !*typesOffset)
            return 0;
        for (int palette = 0; palette < *count; ++palette) {
            auto type = readUInt32(static_cast<size_t>(*typesOffset) + 4 * palette);
            if (!type)
                return 0;
            if (*type & std::to_underlying(background))
                return palette;
        }
        return 0;
    }

    // The palette of an @font-palette-values rule's base-palette. As Skia does, this takes the first palette for a number that
    // the font file does not have.
    int paletteForIndex(std::optional<FontPaletteIndex> index) const
    {
        if (!index)
            return 0;
        switch (index->type) {
        case FontPaletteIndex::Type::Light:
            return paletteForBackground(Background::Light);
        case FontPaletteIndex::Type::Dark:
            return paletteForBackground(Background::Dark);
        case FontPaletteIndex::Type::Integer:
            return index->integer < readUInt16(paletteCountOffset).value_or(0) ? index->integer : 0;
        }
        RELEASE_ASSERT_NOT_REACHED();
    }

    Vector<Color> colors(int palette) const
    {
        auto firstRecord = readUInt16(colorRecordIndicesOffset + 2 * palette).value_or(0);
        auto recordsOffset = readUInt32(8).value_or(0);
        return Vector<Color>(colorCount(), [&](size_t i) -> Color {
            // A record has the bytes blue, green, red and alpha.
            size_t record = recordsOffset + 4 * (firstRecord + i);
            auto blueAndGreen = readUInt16(record);
            auto redAndAlpha = readUInt16(record + 2);
            if (!blueAndGreen || !redAndAlpha)
                return Color::black;
            return SRGBA<uint8_t> { static_cast<uint8_t>(*redAndAlpha >> 8), static_cast<uint8_t>(*blueAndGreen), static_cast<uint8_t>(*blueAndGreen >> 8), static_cast<uint8_t>(*redAndAlpha) };
        });
    }

private:
    static constexpr size_t paletteCountOffset = 4;
    static constexpr size_t colorRecordIndicesOffset = 12;

    std::optional<uint16_t> readUInt16(size_t offset) const
    {
        if (!m_table || offset > m_table->size() || m_table->size() - offset < 2)
            return std::nullopt;
        auto bytes = unsafeMakeSpan(m_table->bytes(), m_table->size());
        return bytes[offset] << 8 | bytes[offset + 1];
    }

    std::optional<uint32_t> readUInt32(size_t offset) const
    {
        auto high = readUInt16(offset);
        auto low = readUInt16(offset + 2);
        if (!high || !low)
            return std::nullopt;
        return static_cast<uint32_t>(*high) << 16 | *low;
    }

    sk_sp<SkData> m_table;
};

static Vector<Color> mixedPaletteColors(const FontPaletteMix&, const FontFilePalettes&, std::span<const FontPaletteValues::MixedPalette>);

// The colours of a palette that is part of a palette-mix().
static Vector<Color> paletteColors(const FontPalette& palette, const FontFilePalettes& fontFile, std::span<const FontPaletteValues::MixedPalette> rules)
{
    switch (palette.type) {
    case FontPalette::Type::Normal:
        break;
    case FontPalette::Type::Light:
        return fontFile.colors(fontFile.paletteForBackground(FontFilePalettes::Background::Light));
    case FontPalette::Type::Dark:
        return fontFile.colors(fontFile.paletteForBackground(FontFilePalettes::Background::Dark));
    case FontPalette::Type::Custom: {
        auto rule = std::ranges::find(rules, palette.identifier, &FontPaletteValues::MixedPalette::name);
        if (rule == rules.end())
            break; // As `normal`.
        auto colors = fontFile.colors(fontFile.paletteForIndex(rule->basePalette));
        for (auto& [index, color] : rule->overrideColors) {
            if (index < colors.size())
                colors[index] = color;
        }
        return colors;
    }
    case FontPalette::Type::Mix:
        return mixedPaletteColors(*palette.mix, fontFile, rules);
    }
    return fontFile.colors(0);
}

// https://drafts.csswg.org/css-fonts-4/#funcdef-palette-mix: each colour is mixed as color-mix() does it.
static Vector<Color> mixedPaletteColors(const FontPaletteMix& mix, const FontFilePalettes& fontFile, std::span<const FontPaletteValues::MixedPalette> rules)
{
    Vector<Color> result;
    double percentageSoFar = 0;
    for (auto& component : mix.components) {
        auto colors = paletteColors(component.palette, fontFile, rules);
        double sum = percentageSoFar + component.percentage;
        if (result.isEmpty())
            result = WTF::move(colors);
        else {
            double progress = sum ? component.percentage / sum : 0.5;
            for (size_t i = 0; i < result.size(); ++i)
                result[i] = interpolateColors(mix.interpolationMethod, result[i], 1 - progress, colors[i], progress);
        }
        percentageSoFar = sum;
    }
    // Percentages that add up to less than 100% make the result transparent by what is missing.
    if (percentageSoFar < 100) {
        for (auto& color : result)
            color = color.colorWithAlphaMultipliedBy(percentageSoFar / 100);
    }
    return result;
}

SkiaFontPalette skiaFontPalette(const SkTypeface& typeface, const FontDescription& description, const FontCreationContext& fontCreationContext)
{
    auto& palette = description.fontPalette();
    if (palette.type == FontPalette::Type::Normal)
        return { };

    FontFilePalettes fontFile { typeface };
    // The @font-palette-values rules for this family that `font-palette` names, if there are any.
    auto* values = fontCreationContext.fontPaletteValues();

    SkiaFontPalette result;
    auto overrideColor = [&](unsigned index, const Color& color) {
        // Skia skips an entry the palette does not have.
        if (!isInBounds<uint16_t>(index))
            return;
        auto [red, green, blue, alpha] = color.toColorTypeLossy<SRGBA<uint8_t>>().resolved();
        result.overrides.append({ static_cast<uint16_t>(index), SkColorSetARGB(alpha, red, green, blue) });
    };

    switch (palette.type) {
    case FontPalette::Type::Normal:
        break;
    case FontPalette::Type::Light:
        result.index = fontFile.paletteForBackground(FontFilePalettes::Background::Light);
        break;
    case FontPalette::Type::Dark:
        result.index = fontFile.paletteForBackground(FontFilePalettes::Background::Dark);
        break;
    case FontPalette::Type::Custom:
        if (!values)
            break;
        result.index = fontFile.paletteForIndex(values->basePalette());
        for (auto& [index, color] : values->overrideColors())
            overrideColor(index, color);
        break;
    case FontPalette::Type::Mix: {
        auto rules = values ? values->mixedPalettes().span() : std::span<const FontPaletteValues::MixedPalette> { };
        auto colors = mixedPaletteColors(*palette.mix, fontFile, rules);
        for (size_t i = 0; i < colors.size(); ++i)
            overrideColor(i, colors[i]);
        break;
    }
    }
    return result;
}

SkiaCustomFont::SkiaCustomFont(sk_sp<SkTypeface>&& typeface)
    : m_typeface(WTF::move(typeface))
{
}

FontPlatformData SkiaCustomFont::fontPlatformData(const FontDescription& description, const FontCreationContext& fontCreationContext, const FontCustomPlatformData& customPlatformData)
{
    Vector<SkFontArguments::VariationPosition::Coordinate> variationsToBeApplied;

    auto defaultValues = defaultFontVariationValues(*m_typeface);
    bool hasWeightVariationAxis = defaultValues.contains(FontVariationAxisTag::wght);
    bool hasSlopeVariationAxis = defaultValues.contains(FontVariationAxisTag::slnt) || defaultValues.contains(FontVariationAxisTag::ital);
    if (!defaultValues.isEmpty()) {
        auto applyVariation = [&](const FontTag& tag, float value) {
            auto iterator = defaultValues.find(tag);
            if (iterator == defaultValues.end())
                return;

            variationsToBeApplied.append({ SkSetFourByteTag(tag[0], tag[1], tag[2], tag[3]), iterator->value.clamp(value) });
        };

        float weight = description.weight();
        if (auto weightValue = fontCreationContext.fontFaceCapabilities().weight)
            weight = std::max(std::min(weight, static_cast<float>(weightValue->maximum)), static_cast<float>(weightValue->minimum));
        applyVariation(FontVariationAxisTag::wght, weight);

        float width = description.width();
        if (auto widthValue = fontCreationContext.fontFaceCapabilities().width)
            width = std::max(std::min(width, static_cast<float>(widthValue->maximum)), static_cast<float>(widthValue->minimum));
        applyVariation(FontVariationAxisTag::wdth, width);

        if (variationStyleAxis(description, fontCreationContext.fontFaceCapabilities()) == FontStyleAxis::ital)
            applyVariation(FontVariationAxisTag::ital, 1);
        else {
            // The default of the axis need not be 0, the value for text that is not italic.
            applyVariation(FontVariationAxisTag::ital, 0);
            float slope = description.fontStyleSlope().value_or(normalItalicValue());
            if (auto slopeValue = fontCreationContext.fontFaceCapabilities().slope)
                slope = std::max(std::min(slope, static_cast<float>(slopeValue->maximum)), static_cast<float>(slopeValue->minimum));
            // The 'slnt' axis is positive counter-clockwise; a CSS oblique angle is positive clockwise.
            applyVariation(FontVariationAxisTag::slnt, -slope);
        }

        // FIXME: optical sizing.

        // The descriptor of the @font-face rule comes before the property, so that the property overrides it.
        // https://drafts.csswg.org/css-fonts-4/#feature-variation-precedence
        if (auto* fontFaceVariations = fontCreationContext.fontFaceVariations()) {
            for (auto& variation : *fontFaceVariations)
                applyVariation(variation.tag(), variation.value());
        }

        const auto& variations = description.variationSettings();
        for (auto& variation : variations)
            applyVariation(variation.tag(), variation.value());
    }

    auto palette = skiaFontPalette(*m_typeface, description, fontCreationContext);
    auto typeface = variationsToBeApplied.isEmpty() && palette.isDefault() ? m_typeface : retrieveOrAddCachedTypeface(variationsToBeApplied, palette);

    auto size = description.adjustedSizeForFontFace(fontCreationContext.sizeAdjust());
    auto features = SkiaFontCache::computeFeatures(description, fontCreationContext);

    // FontCustomPlatformData applies font-size-adjust.
    // https://drafts.csswg.org/css-fonts-4/#font-synthesis-weight-prop: a face that is bold already is not emboldened, also
    // when the @font-face rule does not say that it is bold.
    bool syntheticBold = computeSyntheticBold(hasWeightVariationAxis, description, fontCreationContext) && !m_typeface->isBold();
    auto metadata = skiaFontMetadata(size, description, syntheticBold, computeSyntheticItalic(hasSlopeVariationAxis, description, fontCreationContext));
    metadata.metricsOverride = fontCreationContext.metricsOverride();
    return FontPlatformData(SkiaFontFace::create(WTF::move(typeface), metadata, WTF::move(features)), metadata, &customPlatformData);
}

sk_sp<SkTypeface> SkiaCustomFont::retrieveOrAddCachedTypeface(const Vector<SkFontArguments::VariationPosition::Coordinate>& variationsToBeApplied, const SkiaFontPalette& palette)
{
    WTF::Hasher variationHasher;
    for (auto& coordinate : variationsToBeApplied) {
        WTF::add(variationHasher, coordinate.axis);
        WTF::add(variationHasher, coordinate.value);
    }
    WTF::add(variationHasher, palette.index);
    for (auto& entry : palette.overrides) {
        WTF::add(variationHasher, entry.index);
        WTF::add(variationHasher, entry.color);
    }
    constexpr size_t variationTypefacesCacheMaximumSize = 8;
    if (m_variationTypefacesCache.size() >= variationTypefacesCacheMaximumSize)
        m_variationTypefacesCache.remove(m_variationTypefacesCache.random());
    auto addResult = m_variationTypefacesCache.ensure(variationHasher.hash(), [&]() -> sk_sp<SkTypeface> {
        SkFontArguments fontArgs;
        fontArgs.setVariationDesignPosition({ variationsToBeApplied.span().data(), static_cast<int>(variationsToBeApplied.size()) });
        fontArgs.setPalette(palette.arguments());
        if (auto variationTypeface = m_typeface->makeClone(fontArgs))
            return variationTypeface;
        return m_typeface;
    });
    if (addResult.iterator->value)
        return addResult.iterator->value;
    return m_typeface;
}

void SkiaCustomFont::clearVariationCache()
{
    m_variationTypefacesCache.clear();
}

void SkiaCustomFont::clearUnusedVariationCacheEntries()
{
    m_variationTypefacesCache.removeIf([](const auto& entry) {
        return entry.value->unique();
    });
}

} // namespace WebCore

#endif // USE(SKIA)
