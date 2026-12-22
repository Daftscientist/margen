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
// It holds the font file's typeface and the typefaces made from it for variation axis settings. Loading the file is
// SkiaFontCache::createCustomFont; the format list is SkiaFontBackend's.

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include "FontCreationContext.h"
#include "FontCustomPlatformData.h"
#include "FontDescription.h"
#include "FontVariationsSkia.h"
#include <wtf/Hasher.h>

namespace WebCore {

SkiaCustomFont::SkiaCustomFont(sk_sp<SkTypeface>&& typeface)
    : m_typeface(WTF::move(typeface))
{
}

FontPlatformData SkiaCustomFont::fontPlatformData(const FontDescription& description, const FontCreationContext& fontCreationContext, const FontCustomPlatformData& customPlatformData)
{
    sk_sp<SkTypeface> typeface = m_typeface;

    auto defaultValues = defaultFontVariationValues(*typeface);
    bool hasWeightVariationAxis = defaultValues.contains(FontVariationAxisTag::wght);
    bool hasSlopeVariationAxis = defaultValues.contains(FontVariationAxisTag::slnt) || defaultValues.contains(FontVariationAxisTag::ital);
    if (!defaultValues.isEmpty()) {
        Vector<SkFontArguments::VariationPosition::Coordinate> variationsToBeApplied;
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
            float slope = description.fontStyleSlope().value_or(normalItalicValue());
            if (auto slopeValue = fontCreationContext.fontFaceCapabilities().slope)
                slope = std::max(std::min(slope, static_cast<float>(slopeValue->maximum)), static_cast<float>(slopeValue->minimum));
            // The 'slnt' axis is positive counter-clockwise; a CSS oblique angle is positive clockwise.
            applyVariation(FontVariationAxisTag::slnt, -slope);
        }

        // FIXME: optical sizing.

        const auto& variations = description.variationSettings();
        for (auto& variation : variations)
            applyVariation(variation.tag(), variation.value());

        if (!variationsToBeApplied.isEmpty())
            typeface = retrieveOrAddCachedTypeface(variationsToBeApplied);
    }

    auto size = description.adjustedSizeForFontFace(fontCreationContext.sizeAdjust());
    auto features = SkiaFontCache::computeFeatures(description, fontCreationContext);

    // FontCustomPlatformData applies font-size-adjust.
    FontMetadata metadata { size, description.orientation(), description.widthVariant(), description.textRenderingMode(), computeSyntheticBold(hasWeightVariationAxis, description, fontCreationContext), computeSyntheticItalic(hasSlopeVariationAxis, description, fontCreationContext) };
    return FontPlatformData(SkiaFontFace::create(WTF::move(typeface), metadata, WTF::move(features)), metadata, &customPlatformData);
}

sk_sp<SkTypeface> SkiaCustomFont::retrieveOrAddCachedTypeface(const Vector<SkFontArguments::VariationPosition::Coordinate>& variationsToBeApplied)
{
    WTF::Hasher variationHasher;
    for (auto& coordinate : variationsToBeApplied) {
        WTF::add(variationHasher, coordinate.axis);
        WTF::add(variationHasher, coordinate.value);
    }
    constexpr size_t variationTypefacesCacheMaximumSize = 8;
    if (m_variationTypefacesCache.size() >= variationTypefacesCacheMaximumSize)
        m_variationTypefacesCache.remove(m_variationTypefacesCache.random());
    auto addResult = m_variationTypefacesCache.ensure(variationHasher.hash(), [&]() -> sk_sp<SkTypeface> {
        SkFontArguments fontArgs;
        fontArgs.setVariationDesignPosition({ variationsToBeApplied.span().data(), static_cast<int>(variationsToBeApplied.size()) });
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
