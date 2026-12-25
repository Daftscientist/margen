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

// The font cache's part of the Skia font backend (SkiaFontCache in SkiaFontBackend.h): the Skia port's
// skia/FontCacheSkia.cpp, moved here from FontCache when the font classes went to fontcore. It finds installed fonts
// through fontconfig (or, in the Cargo build, in the active font set: SkiaFontSet.h), makes their faces with their
// OpenType features, and keeps the HarfBuzz fonts and, with fontconfig, the system fallback fonts. The Cargo build
// defines MARGEN_FONT_SET: its fonts are deterministic (the bundled fonts, or the list a program supplies) and
// fontconfig takes no part; the whole-engine CMake build keeps fontconfig. What does not depend on the font files (code points that never fall back, font-size-adjust, the
// "serif" family before the last resort font) stayed with FontCache (fontcore's backend/FontCacheOnBackend.cpp).

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include "FontCache.h"
#include "FontCreationContext.h"
#include "FontDescription.h"
#include "SharedBuffer.h"
#include "WebKitFontFamilyNames.h"
#include <wtf/Assertions.h>
#include <wtf/text/CString.h>

#if PLATFORM(GTK) || (PLATFORM(WPE) && ENABLE(WPE_PLATFORM))
#include "SystemSettings.h"
#endif

WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkData.h>
#include <skia/ports/SkFontScanner_FreeType.h>

#if defined(MARGEN_FONT_SET)
// The font manager is SkiaFontManager (SkiaFontSet.h).
#elif OS(ANDROID)
#include <skia/ports/SkFontMgr_android.h>
#elif PLATFORM(WIN)
#include <dwrite.h>
#include <skia/ports/SkTypeface_win.h>
#else
#include <skia/ports/SkFontMgr_fontconfig.h>
#endif
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

SkiaFontCache::SkiaFontCache() = default;

SkiaFontCache::~SkiaFontCache() = default;

SkiaFontCache& SkiaFontCache::forCurrentThread()
{
    auto* backend = FontCache::forCurrentThread().backend();
    RELEASE_ASSERT(backend && backend->backendKey() == skiaFontBackendKey());
    return static_cast<SkiaFontCache&>(*backend);
}

FontBackendKey SkiaFontCache::backendKey() const
{
    return skiaFontBackendKey();
}

#if defined(MARGEN_FONT_SET)

SkiaFontManager& SkiaFontCache::manager() const
{
    if (!m_fontManager)
        m_fontManager = sk_make_sp<SkiaFontManager>();
    return *m_fontManager;
}

SkFontMgr& SkiaFontCache::fontManager() const
{
    return manager();
}

RefPtr<FontBackendFontSet> SkiaFontCache::activeFontSet()
{
    return manager().active();
}

void SkiaFontCache::selectFontSet(Ref<FontBackendFontSet>&& fontSet)
{
    // The one font backend of the process makes every font set.
    manager().select(Ref<SkiaFontSet> { static_cast<SkiaFontSet&>(fontSet.get()) });
}

#else

SkFontMgr& SkiaFontCache::fontManager() const
{
    if (!m_fontManager) {
#if OS(ANDROID)
        m_fontManager = SkFontMgr_New_Android(nullptr, SkFontScanner_Make_FreeType());
#elif OS(WINDOWS)
        auto result = createDWriteFactory();
        m_fontManager = SkFontMgr_New_DirectWrite(result.factory.get(), result.fontCollection.get());
#else
        m_fontManager = SkFontMgr_New_FontConfig(FcConfigReference(nullptr), SkFontScanner_Make_FreeType());
#endif
    }
    RELEASE_ASSERT(m_fontManager);
    return *m_fontManager.get();
}

#endif // defined(MARGEN_FONT_SET)

static SkFontStyle skiaFontStyle(const FontDescription& fontDescription)
{
    int skWeight = SkFontStyle::kNormal_Weight;
    auto weight = fontDescription.weight();
    if (weight > FontSelectionValue(SkFontStyle::kInvisible_Weight) && weight <= FontSelectionValue(SkFontStyle::kExtraBlack_Weight))
        skWeight = static_cast<int>(weight);

    int skWidth = SkFontStyle::kNormal_Width;
    auto width = fontDescription.width();
    if (width <= ultraCondensedWidthValue())
        skWidth = SkFontStyle::kUltraCondensed_Width;
    else if (width <= extraCondensedWidthValue())
        skWidth = SkFontStyle::kExtraCondensed_Width;
    else if (width <= condensedWidthValue())
        skWidth = SkFontStyle::kCondensed_Width;
    else if (width <= semiCondensedWidthValue())
        skWidth = SkFontStyle::kSemiCondensed_Width;
    else if (width >= semiExpandedWidthValue())
        skWidth = SkFontStyle::kSemiExpanded_Width;
    else if (width >= expandedWidthValue())
        skWidth = SkFontStyle::kExpanded_Width;
    if (width >= extraExpandedWidthValue())
        skWidth = SkFontStyle::kExtraExpanded_Width;
    if (width >= ultraExpandedWidthValue())
        skWidth = SkFontStyle::kUltraExpanded_Width;

    SkFontStyle::Slant skSlant = SkFontStyle::kUpright_Slant;
    if (auto fontStyleSlope = fontDescription.fontStyleSlope()) {
        if (fontStyleSlope.value() > normalItalicValue() && fontStyleSlope.value() <= italicThreshold())
            skSlant = SkFontStyle::kItalic_Slant;
        else if (fontStyleSlope.value() > italicThreshold())
            skSlant = SkFontStyle::kOblique_Slant;
    }

    return SkFontStyle(skWeight, skWidth, skSlant);
}

static std::pair<bool, bool> computeSynthesisProperties(const SkTypeface& typeface, const FontDescription& fontDescription, OptionSet<FontLookupOptions> synthesisOptions)
{
    if (SkiaFontFace::typefaceHasAnySupportedColorTable(typeface))
        return { false, false };

    bool allowsSyntheticBold = fontDescription.hasAutoFontSynthesisWeight() && !synthesisOptions.contains(FontLookupOptions::DisallowBoldSynthesis);
    bool syntheticBold = allowsSyntheticBold && isFontWeightBold(fontDescription.weight()) && !typeface.isBold();
    bool allowsSyntheticOblique = fontDescription.allowsItalicOrObliqueFontSynthesisStyle() && !synthesisOptions.contains(FontLookupOptions::DisallowObliqueSynthesis);
    bool syntheticOblique = allowsSyntheticOblique && needsSyntheticOblique(fontDescription.fontStyleSlope(), normalItalicValue(), normalItalicValue()) && !typeface.isItalic();
    return { syntheticBold, syntheticOblique };
}

FontMetadata skiaFontMetadata(float size, const FontDescription& description, bool syntheticBold, bool syntheticOblique)
{
    FontMetadata metadata { size, description.orientation(), description.widthVariant(), description.textRenderingMode(), syntheticBold, syntheticOblique };
    if (auto slope = description.fontStyleSlope(); slope && syntheticOblique)
        metadata.syntheticObliqueAngle = static_cast<float>(*slope);
    return metadata;
}

std::optional<FontPlatformData> SkiaFontCache::systemFallbackForCharacterCluster(const FontDescription& description, bool isEmoji, StringView stringView)
{
#if defined(MARGEN_FONT_SET)
    // The fallback is a face of the font set, in source order; no machine font takes part, and neither the locale nor
    // a request for a colour font changes the order.
    UNUSED_PARAM(isEmoji);
    auto typeface = manager().activeSet().forCluster(stringView);
#elif OS(ANDROID) || PLATFORM(WIN)
    // FIXME: handle locale.
    char32_t baseCharacter = *stringView.codePoints().begin();
    Vector<const char*, 1> bcp47;
    if (isEmoji)
        bcp47.append("und-Zsye");
    auto typeface = fontManager().matchFamilyStyleCharacter(nullptr, { }, bcp47.mutableSpan().data(), bcp47.size(), baseCharacter);
#else
    auto typeface = m_skiaSystemFallbackFontCache.fontForCharacterCluster(isEmoji ? "und-Zsye"_s : description.computedLocale(), stringView);
#endif
    if (!typeface)
        return std::nullopt;

    auto features = computeFeatures(description, { });
    auto [syntheticBold, syntheticOblique] = computeSynthesisProperties(*typeface, description, { });

    // @font-face size-adjust does not affect fallback font sizes, but font-size-adjust does, which the font cache
    // applies to the computed size used here.
    auto metadata = skiaFontMetadata(description.computedSize(), description, syntheticBold, syntheticOblique);
    return FontPlatformData(SkiaFontFace::create(WTF::move(typeface), metadata, WTF::move(features)), metadata);
}

Vector<String> SkiaFontCache::systemFontFamilies()
{
    auto& manager = fontManager();
    int count = manager.countFamilies();
    Vector<String> fontFamilies;
    fontFamilies.reserveInitialCapacity(count);
    for (int i = 0; i < count; ++i) {
        SkString familyName;
        manager.getFamilyName(i, &familyName);
        fontFamilies.append(String::fromUTF8(familyName.data()));
    }
    return fontFamilies;
}

std::optional<FontPlatformData> SkiaFontCache::lastResortFallbackFont(const FontDescription& fontDescription)
{
    // Passing nullptr as family name makes Skia use a weak match.
    auto typeface = fontManager().matchFamilyStyle(nullptr, skiaFontStyle(fontDescription));
    if (!typeface) {
        // LastResort is guaranteed to be non-null, so fallback to empty font with not glyphs.
        typeface = SkTypeface::MakeEmpty();
    }

    auto [syntheticBold, syntheticOblique] = computeSynthesisProperties(*typeface, fontDescription, { });
    auto metadata = skiaFontMetadata(fontDescription.computedSize(), fontDescription, syntheticBold, syntheticOblique);
    return FontPlatformData(SkiaFontFace::create(WTF::move(typeface), metadata, computeFeatures(fontDescription, { })), metadata);
}

#if PLATFORM(GTK) || (PLATFORM(WPE) && ENABLE(WPE_PLATFORM))
static bool isSystemUIFamilyFont(const String& family)
{
    return family == "-webkit-system-font"_s
        || family == "-webkit-system-ui"_s
        || family == "system-font"_s
        || family == "system-ui"_s
        || family == "ui-sans-serif"_s
        || family == "ui-rounded"_s;
}
#endif

static String getFamilyNameStringFromFamily(const String& family)
{
#if PLATFORM(GTK) || (PLATFORM(WPE) && ENABLE(WPE_PLATFORM))
    if (isSystemUIFamilyFont(family))
        return SystemSettings::singleton().defaultSystemFont();
#endif

    // https://drafts.csswg.org/css-fonts-4/#ui-serif-def and the next two. No desktop has a setting for these user
    // interface fonts, so they are the plain generic families; ui-rounded, above, is the system font.
    if (family == "ui-serif"_s)
        return "serif"_s;
    if (family == "ui-monospace"_s)
        return "monospace"_s;

    // If we're creating a fallback font (e.g. "-webkit-monospace"), convert the name into
    // the generic name (like "monospace") that fontconfig, and the font set, understand.
    if (family.length() && !family.startsWith("-webkit-"_s))
        return family;

    if (family == *familyNamesData->at(FamilyNamesIndex::StandardFamily) || family == *familyNamesData->at(FamilyNamesIndex::SerifFamily))
        return "serif"_s;
    if (family == *familyNamesData->at(FamilyNamesIndex::SansSerifFamily))
        return "sans-serif"_s;
    if (family == *familyNamesData->at(FamilyNamesIndex::MonospaceFamily))
        return "monospace"_s;
    if (family == *familyNamesData->at(FamilyNamesIndex::CursiveFamily))
        return "cursive"_s;
    if (family == *familyNamesData->at(FamilyNamesIndex::FantasyFamily))
        return "fantasy"_s;
    if (family == *familyNamesData->at(FamilyNamesIndex::MathFamily))
        return "math"_s;

    return emptyString();
}

Vector<hb_feature_t> SkiaFontCache::computeFeatures(const FontDescription& fontDescription, const FontCreationContext& fontCreationContext)
{
    FeaturesMap featuresToBeApplied;

    // 7.2. Feature precedence
    // https://www.w3.org/TR/css-fonts-3/#feature-precedence

    // 1. Font features enabled by default, including features required for a given script.

    // FIXME: optical sizing.

    // 2. If the font is defined via an @font-face rule, the font features implied by the
    //    font-feature-settings descriptor in the @font-face rule.
    if (fontCreationContext.fontFaceFeatures()) {
        for (auto& fontFaceFeature : *fontCreationContext.fontFaceFeatures())
            featuresToBeApplied.set(fontFaceFeature.tag(), fontFaceFeature.value());
    }

    // 3. Font features implied by the value of the ‘font-variant’ property, the related ‘font-variant’
    //    subproperties and any other CSS property that uses OpenType features.
    for (auto& newFeature : computeFeatureSettingsFromVariants(fontDescription.variantSettings(), fontCreationContext.fontFeatureValues()))
        featuresToBeApplied.set(newFeature.key, newFeature.value);

    // 4. Feature settings determined by properties other than ‘font-variant’ or ‘font-feature-settings’.
    // `text-rendering: optimizeSpeed` and letter spacing turn off ligatures and contextual alternates, also those that
    // `font-variant-ligatures` asks for, as in WebKit's Core Text code (UnrealizedCoreTextFont.cpp).
    // `font-feature-settings` can turn them on again.
    if (fontDescription.textRenderingMode() == TextRenderingMode::OptimizeSpeed || fontDescription.shouldDisableLigaturesForSpacing()) {
        featuresToBeApplied.set(fontFeatureTag("liga"), 0);
        featuresToBeApplied.set(fontFeatureTag("clig"), 0);
        featuresToBeApplied.set(fontFeatureTag("dlig"), 0);
        featuresToBeApplied.set(fontFeatureTag("hlig"), 0);
        featuresToBeApplied.set(fontFeatureTag("calt"), 0);
    }

    switch (fontDescription.widthVariant()) {
    case FontWidthVariant::RegularWidth:
        break;
    case FontWidthVariant::HalfWidth:
        featuresToBeApplied.set(fontFeatureTag("hwid"), 1);
        break;
    case FontWidthVariant::ThirdWidth:
        featuresToBeApplied.set(fontFeatureTag("twid"), 1);
        break;
    case FontWidthVariant::QuarterWidth:
        featuresToBeApplied.set(fontFeatureTag("qwid"), 1);
        break;
    }

    switch (fontDescription.variantEastAsianVariant()) {
    case FontVariantEastAsianVariant::Normal:
        break;
    case FontVariantEastAsianVariant::Jis78:
        featuresToBeApplied.set(fontFeatureTag("jp78"), 1);
        break;
    case FontVariantEastAsianVariant::Jis83:
        featuresToBeApplied.set(fontFeatureTag("jp83"), 1);
        break;
    case FontVariantEastAsianVariant::Jis90:
        featuresToBeApplied.set(fontFeatureTag("jp90"), 1);
        break;
    case FontVariantEastAsianVariant::Jis04:
        featuresToBeApplied.set(fontFeatureTag("jp04"), 1);
        break;
    case FontVariantEastAsianVariant::Simplified:
        featuresToBeApplied.set(fontFeatureTag("smpl"), 1);
        break;
    case FontVariantEastAsianVariant::Traditional:
        featuresToBeApplied.set(fontFeatureTag("trad"), 1);
        break;
    }

    switch (fontDescription.variantEastAsianWidth()) {
    case FontVariantEastAsianWidth::Normal:
        break;
    case FontVariantEastAsianWidth::Full:
        featuresToBeApplied.set(fontFeatureTag("fwid"), 1);
        break;
    case FontVariantEastAsianWidth::Proportional:
        featuresToBeApplied.set(fontFeatureTag("pwid"), 1);
        break;
    }

    switch (fontDescription.variantEastAsianRuby()) {
    case FontVariantEastAsianRuby::Normal:
        break;
    case FontVariantEastAsianRuby::Yes:
        featuresToBeApplied.set(fontFeatureTag("ruby"), 1);
        break;
    }

    switch (fontDescription.variantNumericFigure()) {
    case FontVariantNumericFigure::Normal:
        break;
    case FontVariantNumericFigure::LiningNumbers:
        featuresToBeApplied.set(fontFeatureTag("lnum"), 1);
        break;
    case FontVariantNumericFigure::OldStyleNumbers:
        featuresToBeApplied.set(fontFeatureTag("onum"), 1);
        break;
    }

    switch (fontDescription.variantNumericSpacing()) {
    case FontVariantNumericSpacing::Normal:
        break;
    case FontVariantNumericSpacing::ProportionalNumbers:
        featuresToBeApplied.set(fontFeatureTag("pnum"), 1);
        break;
    case FontVariantNumericSpacing::TabularNumbers:
        featuresToBeApplied.set(fontFeatureTag("tnum"), 1);
        break;
    }

    switch (fontDescription.variantNumericFraction()) {
    case FontVariantNumericFraction::Normal:
        break;
    case FontVariantNumericFraction::DiagonalFractions:
        featuresToBeApplied.set(fontFeatureTag("frac"), 1);
        break;
    case FontVariantNumericFraction::StackedFractions:
        featuresToBeApplied.set(fontFeatureTag("afrc"), 1);
        break;
    }

    if (fontDescription.variantNumericOrdinal() == FontVariantNumericOrdinal::Yes)
        featuresToBeApplied.set(fontFeatureTag("ordn"), 1);

    if (fontDescription.variantNumericSlashedZero() == FontVariantNumericSlashedZero::Yes)
        featuresToBeApplied.set(fontFeatureTag("zero"), 1);

    // 5. Font features implied by the value of ‘font-feature-settings’ property.
    for (auto& newFeature : fontDescription.featureSettings())
        featuresToBeApplied.set(newFeature.tag(), newFeature.value());

    if (featuresToBeApplied.isEmpty())
        return { };

    Vector<hb_feature_t> features;
    features.reserveInitialCapacity(featuresToBeApplied.size());
    for (const auto& iter : featuresToBeApplied)
        features.append({ HB_TAG(iter.key[0], iter.key[1], iter.key[2], iter.key[3]), static_cast<uint32_t>(iter.value), 0, static_cast<unsigned>(-1) });
    return features;
}

static bool isUnsupportedFamilyFont(const AtomString& family)
{
    return family == "-apple-system"
        || family == "-apple-system-font";
}

static bool hasFamilyName(const SkTypeface& typeface, ASCIILiteral family)
{
    SkString name;
    typeface.getFamilyName(&name);
    return name.equals(family.characters());
}

// How far a weight is down the order that CSS tries the weights of a family in for a desired weight: 0 is the desired weight.
// https://drafts.csswg.org/css-fonts-4/#font-style-matching
static int cssWeightDistance(int weight, int desiredWeight)
{
    constexpr int secondChoice = 1000;
    constexpr int thirdChoice = 2000;
    if (desiredWeight >= 400 && desiredWeight <= 500) {
        if (weight >= desiredWeight && weight <= 500)
            return weight - desiredWeight;
        return weight < desiredWeight ? secondChoice + desiredWeight - weight : thirdChoice + weight - desiredWeight;
    }
    if (desiredWeight < 400)
        return weight <= desiredWeight ? desiredWeight - weight : secondChoice + weight - desiredWeight;
    return weight >= desiredWeight ? weight - desiredWeight : secondChoice + desiredWeight - weight;
}

// The font managers answer with the face of the nearest weight, which is not always the face that CSS chooses: for 300, a
// family of 100 and 400 has to answer with 100. Returns the face for CSS's choice among the weights that the family has in the
// width and slant of the given face.
static sk_sp<SkTypeface> typefaceWithCSSWeight(SkFontMgr& fontManager, sk_sp<SkTypeface>&& typeface, int desiredWeight)
{
    auto style = typeface->fontStyle();
    if (style.weight() == desiredWeight)
        return WTF::move(typeface);

    SkString familyName;
    typeface->getFamilyName(&familyName);
    auto styles = fontManager.matchFamily(familyName.c_str());
    if (!styles)
        return WTF::move(typeface);

    int bestWeight = style.weight();
    for (int i = 0; i < styles->count(); ++i) {
        SkFontStyle candidate;
        styles->getStyle(i, &candidate, nullptr);
        if (candidate.width() == style.width() && candidate.slant() == style.slant() && cssWeightDistance(candidate.weight(), desiredWeight) < cssWeightDistance(bestWeight, desiredWeight))
            bestWeight = candidate.weight();
    }
    if (bestWeight == style.weight())
        return WTF::move(typeface);
    if (auto betterTypeface = fontManager.matchFamilyStyle(familyName.c_str(), SkFontStyle(bestWeight, style.width(), style.slant())))
        return betterTypeface;
    return WTF::move(typeface);
}

std::optional<FontPlatformData> SkiaFontCache::createFontPlatformData(const FontDescription& fontDescription, const AtomString& family, const FontCreationContext& fontCreationContext, OptionSet<FontLookupOptions> options)
{
    if (isUnsupportedFamilyFont(family))
        return std::nullopt;
    auto familyName = getFamilyNameStringFromFamily(family);
    auto skFontStyle = skiaFontStyle(fontDescription);
    bool isGenericSerif = familyName == "serif"_s;
    sk_sp<SkTypeface> typeface;
#if !defined(MARGEN_FONT_SET)
    // Ask the machine's fonts for the default serif by name, as the font set does (SkiaFontSet::match), so that the choice does
    // not depend on the machine's configuration. Skia's font managers answer a named family only with that
    // family, so a machine without it keeps its own `serif`.
    if (isGenericSerif)
        typeface = fontManager().matchFamilyStyle(defaultSerifFamily.characters(), skFontStyle);
#endif
    if (!typeface)
        typeface = fontManager().matchFamilyStyle(familyName.utf8().data(), skFontStyle);
    if (!typeface)
        return std::nullopt;

    typeface = typefaceWithCSSWeight(fontManager(), WTF::move(typeface), skFontStyle.weight());

    // Only the default serif gets the metrics of Times. A page that names the family, and another face that answers
    // `serif` (a host's own fonts), keep the metrics of the font file.
    auto verticalMetrics = isGenericSerif && hasFamilyName(*typeface, defaultSerifFamily) ? VerticalMetrics::Times : VerticalMetrics::Font;

    auto size = fontDescription.adjustedSizeForFontFace(fontCreationContext.sizeAdjust());
    auto features = computeFeatures(fontDescription, fontCreationContext);
    auto [syntheticBold, syntheticOblique] = computeSynthesisProperties(*typeface, fontDescription, options);
    auto metadata = skiaFontMetadata(size, fontDescription, syntheticBold, syntheticOblique);
    metadata.metricsOverride = fontCreationContext.metricsOverride();
    if (auto palette = skiaFontPalette(*typeface, fontDescription, fontCreationContext); !palette.isDefault()) {
        if (auto typefaceWithPalette = typeface->makeClone(SkFontArguments().setPalette(palette.arguments())))
            typeface = WTF::move(typefaceWithPalette);
    }
    return FontPlatformData(SkiaFontFace::create(WTF::move(typeface), metadata, WTF::move(features), verticalMetrics), metadata);
}

// Upstream FontCustomPlatformData::create (skia/FontCustomPlatformDataSkia.cpp): a web font file as a Skia typeface,
// the named face of a font collection.
RefPtr<FontBackendCustomFont> SkiaFontCache::createCustomFont(SharedBuffer& buffer, const String& itemInCollection)
{
    sk_sp<SkTypeface> typeface;
    SkString familyName;

    const auto bufferData = buffer.createSkData();
    bool isCollection = spanHasPrefix(buffer.span(), "ttcf"_span);
    if (itemInCollection.isNull() || !isCollection)
        typeface = fontManager().makeFromData(bufferData);
    else {
        size_t index = 0;
        while (true) {
            typeface = fontManager().makeFromData(bufferData, index++);
            if (!typeface)
                break;
            typeface->getFamilyName(&familyName);
            if (equalIgnoringASCIICase(itemInCollection, String::fromLatin1(familyName.c_str())))
                break;
        }
    }

    if (!typeface)
        return nullptr;
    return SkiaCustomFont::create(WTF::move(typeface));
}

void SkiaFontCache::purgeInactiveFontData()
{
    m_harfBuzzFontCache.clear();
#if !defined(MARGEN_FONT_SET) && !OS(ANDROID) && !PLATFORM(WIN)
    m_skiaSystemFallbackFontCache.clear();
#endif
}

} // namespace WebCore

#endif // USE(SKIA)
