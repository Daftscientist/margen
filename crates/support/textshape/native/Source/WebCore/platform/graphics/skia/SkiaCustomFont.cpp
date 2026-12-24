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
// It holds the font file's typeface and the typefaces made from it for variation axis settings and colour palettes. Loading the file is
// SkiaFontCache::createCustomFont; the format list is SkiaFontBackend's.

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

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

// The first palette that the font file marks as made for a light, or for a dark, background; none when no palette is.
// https://learn.microsoft.com/en-us/typography/opentype/spec/cpal#palette-types-array
static std::optional<int> firstPaletteOfType(const SkTypeface& typeface, uint32_t typeFlag)
{
    auto table = typeface.copyTableData(SkSetFourByteTag('C', 'P', 'A', 'L'));
    if (!table)
        return std::nullopt;

    // The table is as the font file has it, so every read is checked against its size.
    auto bytes = unsafeMakeSpan(table->bytes(), table->size());
    auto readUInt16 = [&](size_t offset) -> std::optional<uint16_t> {
        if (offset > bytes.size() || bytes.size() - offset < 2)
            return std::nullopt;
        return bytes[offset] << 8 | bytes[offset + 1];
    };
    auto readUInt32 = [&](size_t offset) -> std::optional<uint32_t> {
        auto high = readUInt16(offset);
        auto low = readUInt16(offset + 2);
        if (!high || !low)
            return std::nullopt;
        return static_cast<uint32_t>(*high) << 16 | *low;
    };

    constexpr size_t paletteCountOffset = 4;
    constexpr size_t colorRecordIndicesOffset = 12;
    // Version 0 of the table has no palette types.
    auto version = readUInt16(0);
    auto paletteCount = readUInt16(paletteCountOffset);
    if (!version || !*version || !paletteCount)
        return std::nullopt;
    auto typesOffset = readUInt32(colorRecordIndicesOffset + 2 * *paletteCount);
    if (!typesOffset || !*typesOffset)
        return std::nullopt;
    for (int palette = 0; palette < *paletteCount; ++palette) {
        auto flags = readUInt32(*typesOffset + 4 * palette);
        if (!flags)
            return std::nullopt;
        if (*flags & typeFlag)
            return palette;
    }
    return std::nullopt;
}

SkiaFontPalette skiaFontPalette(const SkTypeface& typeface, const FontDescription& description, const FontCreationContext& fontCreationContext)
{
    // The values of palette types in the font file.
    constexpr uint32_t usableWithLightBackground = 1;
    constexpr uint32_t usableWithDarkBackground = 2;

    SkiaFontPalette result;
    switch (description.fontPalette().type) {
    case FontPalette::Type::Normal:
    case FontPalette::Type::Mix: // Not blended yet (docs/STUBS.md, "palette-mix()").
        break;
    case FontPalette::Type::Light:
        result.index = firstPaletteOfType(typeface, usableWithLightBackground).value_or(0);
        break;
    case FontPalette::Type::Dark:
        result.index = firstPaletteOfType(typeface, usableWithDarkBackground).value_or(0);
        break;
    case FontPalette::Type::Custom: {
        // The @font-palette-values rule of that name for this family, if there is one.
        auto* values = fontCreationContext.fontPaletteValues();
        if (!values)
            break;
        if (auto basePalette = values->basePalette()) {
            switch (basePalette->type) {
            case FontPaletteIndex::Type::Light:
                result.index = firstPaletteOfType(typeface, usableWithLightBackground).value_or(0);
                break;
            case FontPaletteIndex::Type::Dark:
                result.index = firstPaletteOfType(typeface, usableWithDarkBackground).value_or(0);
                break;
            case FontPaletteIndex::Type::Integer:
                // The font file counts its palettes in 16 bits. Skia uses the first palette for a number the font does not have.
                if (isInBounds<uint16_t>(basePalette->integer))
                    result.index = basePalette->integer;
                break;
            }
        }
        for (auto& [index, color] : values->overrideColors()) {
            // Skia skips an entry the palette does not have.
            if (!isInBounds<uint16_t>(index))
                continue;
            auto [red, green, blue, alpha] = color.toColorTypeLossy<SRGBA<uint8_t>>().resolved();
            result.overrides.append({ static_cast<uint16_t>(index), SkColorSetARGB(alpha, red, green, blue) });
        }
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
