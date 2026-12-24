// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebCore's font value layer: matching a requested weight, width and slope against the faces of a family
// (FontSelectionAlgorithm), the relative weights `bolder` and `lighter`, the script a locale is written in
// (LocaleToScriptMapping), the per-script generic family settings (FontGenericFamilies), font descriptions
// (FontCascadeDescription), font-size-adjust resolution (FontSizeAdjust) and the character classes of CSS text
// spacing (TextSpacing). Every answer comes from the engine's own code; the Rust side (src/) only carries values.
//
// Strings cross as UTF-8: in as pointer and length, out in buffers allocated with malloc that the caller frees with
// margen_fontvalues_string_free(). Scripts cross as ICU UScriptCode numbers. Font descriptions and generic family
// tables are heap objects owned by the caller through the *_new and *_free pairs.
//
// Family names are atom strings, which belong to the thread that made them; the Rust side calls everything on the
// process's engine thread (margen_wtf::engine, through src/engine.rs), after webnames has built the generic family
// names there.
#include "config.h"
#include "FontCascadeDescription.h"
#include "FontDescription.h"
#include "FontGenericFamilies.h"
#include "FontMetrics.h"
#include "FontSelectionAlgorithm.h"
#include "FontSizeAdjust.h"
#include "FontTaggedSettings.h"
#include "LocaleToScriptMapping.h"
#include "TextSpacing.h"
#include "WebKitFontFamilyNames.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <span>
#include <unicode/uscript.h>
#include <wtf/MainThread.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// The handles of margen/fontvalues.h are these engine objects.
namespace WebCore {
class FontGenericFamilies;
class FontCascadeDescription;
}
#define MARGEN_FONTVALUES_HANDLE_TYPES
typedef WebCore::FontGenericFamilies margen_fontvalues_generic_families;
typedef WebCore::FontCascadeDescription margen_fontvalues_description;
#include <margen/fontvalues.h>

// Every C function defined here is declared in margen/fontvalues.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

// The order of the generic families in MargenGenericFamily (src/families.rs keeps the same numbers).
enum class GenericKind : uint8_t { Standard, Serif, SansSerif, Fixed, Cursive, Fantasy, Pictograph, Math };

const String* genericFamily(const FontGenericFamilies& families, uint8_t kind, UScriptCode script)
{
    switch (static_cast<GenericKind>(kind)) {
    case GenericKind::Standard:
        return &families.standardFontFamily(script);
    case GenericKind::Serif:
        return &families.serifFontFamily(script);
    case GenericKind::SansSerif:
        return &families.sansSerifFontFamily(script);
    case GenericKind::Fixed:
        return &families.fixedFontFamily(script);
    case GenericKind::Cursive:
        return &families.cursiveFontFamily(script);
    case GenericKind::Fantasy:
        return &families.fantasyFontFamily(script);
    case GenericKind::Pictograph:
        return &families.pictographFontFamily(script);
    case GenericKind::Math:
        return &families.mathFontFamily(script);
    }
    return nullptr;
}

bool setGenericFamily(FontGenericFamilies& families, uint8_t kind, const String& family, UScriptCode script)
{
    switch (static_cast<GenericKind>(kind)) {
    case GenericKind::Standard:
        return families.setStandardFontFamily(family, script);
    case GenericKind::Serif:
        return families.setSerifFontFamily(family, script);
    case GenericKind::SansSerif:
        return families.setSansSerifFontFamily(family, script);
    case GenericKind::Fixed:
        return families.setFixedFontFamily(family, script);
    case GenericKind::Cursive:
        return families.setCursiveFontFamily(family, script);
    case GenericKind::Fantasy:
        return families.setFantasyFontFamily(family, script);
    case GenericKind::Pictograph:
        return families.setPictographFontFamily(family, script);
    case GenericKind::Math:
        return families.setMathFontFamily(family, script);
    }
    return false;
}

FontFeatureSettings featureSettings(const char (*tags)[4], const int32_t* values, size_t count)
{
    FontFeatureSettings settings;
    for (size_t i = 0; i < count; ++i)
        settings.insert({ FontTag { tags[i][0], tags[i][1], tags[i][2], tags[i][3] }, values[i] });
    return settings;
}

} // namespace

extern "C" {

// The engine's FontMetrics for the metrics font-size-adjust reads (C++ linkage: it returns a C++ type).
extern "C++" {
static FontMetrics fontMetrics(const margen_fontvalues_font_metrics& metrics)
{
    FontMetrics result;
    if (!std::isnan(metrics.x_height))
        result.setXHeight(metrics.x_height);
    if (!std::isnan(metrics.cap_height))
        result.setCapHeight(metrics.cap_height);
    if (!std::isnan(metrics.zero_width))
        result.setZeroWidth(metrics.zero_width);
    if (!std::isnan(metrics.ideogram_width))
        result.setIdeogramWidth(metrics.ideogram_width);
    return result;
}
} // extern "C++"

void margen_fontvalues_string_free(char* string)
{
    std::free(string);
}

// The index of the face that CSS Fonts 4 font matching (section 5.2) picks for the request: width first, then
// style, then weight. `count` must be at least 1.
size_t margen_fontvalues_select_face(const margen_fontvalues_font_request* request, const margen_fontvalues_face_capabilities* faces, size_t count)
{
    RELEASE_ASSERT(count);
    FontSelectionRequest selectionRequest {
        FontSelectionValue { request->weight },
        FontSelectionValue { request->width },
        request->has_slope ? std::optional { FontSelectionValue { request->slope } } : std::nullopt,
    };
    Vector<FontSelectionCapabilities> capabilities;
    for (auto& face : std::span { faces, count }) {
        capabilities.append({
            { FontSelectionValue { face.weight_min }, FontSelectionValue { face.weight_max } },
            { FontSelectionValue { face.width_min }, FontSelectionValue { face.width_max } },
            { FontSelectionValue { face.slope_min }, FontSelectionValue { face.slope_max } },
        });
    }
    return FontSelectionAlgorithm { selectionRequest, WTF::move(capabilities) }.indexOfBestCapabilities();
}

// The weights CSS `bolder` and `lighter` give relative to an inherited weight (CSS Fonts 4, section 2.2).
float margen_fontvalues_bolder_weight(float weight)
{
    return static_cast<float>(FontCascadeDescription::bolderWeight(FontSelectionValue { weight }));
}

float margen_fontvalues_lighter_weight(float weight)
{
    return static_cast<float>(FontCascadeDescription::lighterWeight(FontSelectionValue { weight }));
}

// Whether a face with slopes from `slope_min` to `slope_max` degrees is slanted by the engine for the requested slope.
bool margen_fontvalues_needs_synthetic_oblique(float requested, float slope_min, float slope_max)
{
    return needsSyntheticOblique(FontSelectionValue { requested }, FontSelectionValue { slope_min }, FontSelectionValue { slope_max });
}

// The script a BCP 47 locale is written in, as WebKit chooses fonts for it (USCRIPT_COMMON when it does not know).
int32_t margen_fontvalues_locale_script(const char* locale, size_t length)
{
    return localeToScriptCode(fromUTF8(locale, length));
}

// An ISO 15924 script code ("Hant", "arab", "Zyyy") as the UScriptCode WebKit keys per-script fonts by, or
// USCRIPT_INVALID_CODE (-1) for a code it does not know.
int32_t margen_fontvalues_script_from_name(const char* name, size_t length)
{
    return scriptNameToCode(StringView { fromUTF8(name, length) });
}

// ICU's ISO 15924 short name of a script ("Hant", "Arab"), or null for a number ICU does not know.
char* margen_fontvalues_script_name(int32_t script, size_t* length)
{
    auto* name = uscript_getShortName(static_cast<UScriptCode>(script));
    if (!name)
        return nullptr;
    return copyOut(String::fromLatin1(name), length);
}

FontGenericFamilies* margen_fontvalues_generic_families_new()
{
    return new FontGenericFamilies;
}

void margen_fontvalues_generic_families_free(FontGenericFamilies* families)
{
    delete families;
}

// Set the family for one generic family and script; an empty family removes the setting. True when it changed.
bool margen_fontvalues_generic_families_set(FontGenericFamilies* families, uint8_t kind, int32_t script, const char* family, size_t length)
{
    return setGenericFamily(*families, kind, fromUTF8(family, length), static_cast<UScriptCode>(script));
}

// The family used for a generic family in a script, after WebKit's fallbacks (Han to the preferred Chinese
// script, then the common script). Empty when nothing is set.
char* margen_fontvalues_generic_families_get(const FontGenericFamilies* families, uint8_t kind, int32_t script, size_t* length)
{
    auto* family = genericFamily(*families, kind, static_cast<UScriptCode>(script));
    return copyOut(family ? *family : emptyString(), length);
}

FontCascadeDescription* margen_fontvalues_description_new()
{
    return new FontCascadeDescription;
}

void margen_fontvalues_description_free(FontCascadeDescription* description)
{
    delete description;
}

// Replace the family list. `names` holds `count` UTF-8 names of `lengths[i]` bytes; `generic[i]` marks a generic
// family (written in WebKit's internal form, such as "-webkit-monospace").
void margen_fontvalues_description_set_families(FontCascadeDescription* description, const char* const* names, const size_t* lengths, const bool* generic, size_t count)
{
    Vector<FontFamily> families;
    for (size_t i = 0; i < count; ++i)
        families.append({ AtomString { fromUTF8(names[i], lengths[i]) }, generic[i] ? FontFamilyKind::Generic : FontFamilyKind::Specified });
    description->setFamilies(families);
}

void margen_fontvalues_description_set_size(FontCascadeDescription* description, float specified, float computed)
{
    description->setSpecifiedSize(specified);
    description->setComputedSize(computed);
}

void margen_fontvalues_description_set_style(FontCascadeDescription* description, const margen_fontvalues_font_request* request)
{
    description->setWeight(FontSelectionValue { request->weight });
    description->setWidth(FontSelectionValue { request->width });
    description->setFontStyleSlope(request->has_slope ? std::optional { FontSelectionValue { request->slope } } : std::nullopt);
}

// `font-kerning`: 0 auto, 1 normal, 2 none.
void margen_fontvalues_description_set_kerning(FontCascadeDescription* description, uint8_t kerning)
{
    static constexpr std::array values { Kerning::Auto, Kerning::Normal, Kerning::NoShift };
    RELEASE_ASSERT(kerning < values.size());
    description->setKerning(values[kerning]);
}

void margen_fontvalues_description_set_locale(FontCascadeDescription* description, const char* locale, size_t length)
{
    description->setSpecifiedLocale(AtomString { fromUTF8(locale, length) });
}

int32_t margen_fontvalues_description_script(const FontCascadeDescription* description)
{
    return description->script();
}

// The locale used for shaping and fallback: the specified one, except that plain Chinese becomes the user's
// preferred Chinese (the first zh- language among the preferred languages, else zh-hans).
char* margen_fontvalues_description_computed_locale(const FontCascadeDescription* description, size_t* length)
{
    return copyOut(description->computedLocale(), length);
}

bool margen_fontvalues_description_uses_fixed_default_size(const FontCascadeDescription* description)
{
    return description->useFixedDefaultSize();
}

bool margen_fontvalues_description_equal(const FontCascadeDescription* a, const FontCascadeDescription* b)
{
    return *a == *b;
}

// Family names compare case-insensitively in ASCII, as CSS requires.
bool margen_fontvalues_family_names_equal(const char* a, size_t aLength, const char* b, size_t bLength)
{
    return FontCascadeDescription::familyNamesAreEqual(AtomString { fromUTF8(a, aLength) }, AtomString { fromUTF8(b, bLength) });
}

uint32_t margen_fontvalues_family_name_hash(const char* name, size_t length)
{
    return FontCascadeDescription::familyNameHash(AtomString { fromUTF8(name, length) });
}

// font-size-adjust: the aspect value (metric / font size) that `from-font` resolves to for a font with these
// metrics, or NaN when the font lacks the metric. `metric` is FontSizeAdjust::Metric (0 ex-height, 1 cap-height,
// 2 ch-width, 3 ic-width, 4 ic-height).
float margen_fontvalues_font_size_adjust_aspect(uint8_t metric, float computedSize, const margen_fontvalues_font_metrics* metrics)
{
    FontSizeAdjust adjust { static_cast<FontSizeAdjust::Metric>(metric), FontSizeAdjust::ValueType::FromFont, { } };
    auto aspect = adjust.resolve(computedSize, fontMetrics(*metrics));
    return aspect ? *aspect : std::nanf("");
}

// font-size-adjust: the size a font of `size` pixels with these metrics is drawn at for `font-size-adjust: <metric>
// <aspect>` (FontPlatformData::updateSizeWithFontSizeAdjust before its upper bound). `aspect` must be positive.
float margen_fontvalues_font_size_adjust_size(uint8_t metric, float aspect, float size, const margen_fontvalues_font_metrics* metrics)
{
    FontSizeAdjust adjust { static_cast<FontSizeAdjust::Metric>(metric), FontSizeAdjust::ValueType::Number, aspect };
    return adjust.adjustedSize(size, fontMetrics(*metrics));
}

// The CSS text-spacing class of a character (TextSpacing::CharacterClass bits).
uint8_t margen_fontvalues_spacing_class(uint32_t character)
{
    return static_cast<uint8_t>(TextSpacing::characterClass(static_cast<char32_t>(character)));
}

// Build a font-feature-settings list from `count` (tag, value) pairs in the order given, as the style code does: a
// later setting of a tag replaces an earlier one and the list keeps itself sorted by tag. Writes the resulting
// settings (at most `count`) to `outTags` and `outValues` and returns how many there are.
size_t margen_fontvalues_feature_settings(const char (*tags)[4], const int32_t* values, size_t count, char (*outTags)[4], int32_t* outValues)
{
    size_t index = 0;
    for (auto& setting : featureSettings(tags, values, count)) {
        auto tag = setting.tag();
        std::memcpy(outTags[index], tag.data(), 4);
        outValues[index] = setting.value();
        ++index;
    }
    return index;
}

// Whether two lists of (tag, value) pairs make equal font-feature-settings, as font descriptions compare them.
bool margen_fontvalues_feature_settings_equal(const char (*aTags)[4], const int32_t* aValues, size_t aCount, const char (*bTags)[4], const int32_t* bValues, size_t bCount)
{
    return featureSettings(aTags, aValues, aCount) == featureSettings(bTags, bValues, bCount);
}

} // extern "C"
