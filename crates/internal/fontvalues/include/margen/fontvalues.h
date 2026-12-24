/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/fontvalues.h: the C functions of the fontvalues crate.
 *
 * WebKit's font values: font face matching (the CSS Fonts font matching algorithm), scripts and locales,
 * generic family settings, font descriptions, font-size-adjust, font feature settings and the character
 * classes of CSS text spacing (shim/fontvalues_ffi.cpp). No font is loaded here.
 *
 * Text crosses as UTF-8. Strings come back allocated by this crate, with their length next to them; free them
 * with margen_fontvalues_string_free(). Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_FONTVALUES_H
#define MARGEN_FONTVALUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_FONTVALUES_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_FONTVALUES_HANDLE_TYPES
typedef struct margen_fontvalues_generic_families margen_fontvalues_generic_families;
typedef struct margen_fontvalues_description margen_fontvalues_description;
#endif

/*
 * A requested face: CSS font-weight, font-width (a percentage) and, when the style is italic or oblique, the slope
 * in degrees (italic is 14, WebKit's italicValue()).
 */
typedef struct margen_fontvalues_font_request {
    float weight;
    float width;
    bool has_slope;
    float slope;
} margen_fontvalues_font_request;

/*
 * What one face of a family offers: a closed range for each axis (a single value has minimum == maximum; a
 * variable font covers a range).
 */
typedef struct margen_fontvalues_face_capabilities {
    float weight_min;
    float weight_max;
    float width_min;
    float width_max;
    float slope_min;
    float slope_max;
} margen_fontvalues_face_capabilities;

/* Font metrics for font-size-adjust; NaN means the font does not have that metric. */
typedef struct margen_fontvalues_font_metrics {
    float x_height;
    float cap_height;
    float zero_width;
    float ideogram_width;
} margen_fontvalues_font_metrics;

/* ==== Functions ============================================================================================= */

/* Frees a string returned by a margen_fontvalues_* function. */
void margen_fontvalues_string_free(char* string);

/*
 * The index of the face that CSS Fonts 4 font matching (section 5.2) picks for the request: width first, then
 * style, then weight. `count` must be at least 1.
 */
size_t margen_fontvalues_select_face(const margen_fontvalues_font_request* request, const margen_fontvalues_face_capabilities* faces, size_t count);

/*
 * The weights CSS `bolder` and `lighter` give relative to an inherited weight (CSS Fonts 4, section 2.2).
 */
float margen_fontvalues_bolder_weight(float weight);

float margen_fontvalues_lighter_weight(float weight);

/*
 * Whether a face with slopes from `slope_min` to `slope_max` degrees is slanted by the engine for the requested slope.
 */
bool margen_fontvalues_needs_synthetic_oblique(float requested, float slope_min, float slope_max);

/*
 * The script a BCP 47 locale is written in, as WebKit chooses fonts for it (USCRIPT_COMMON when it does not know).
 */
int32_t margen_fontvalues_locale_script(const char* locale, size_t length);

/*
 * An ISO 15924 script code ("Hant", "arab", "Zyyy") as the UScriptCode WebKit keys per-script fonts by, or
 * USCRIPT_INVALID_CODE (-1) for a code it does not know.
 */
int32_t margen_fontvalues_script_from_name(const char* name, size_t length);

/*
 * ICU's ISO 15924 short name of a script ("Hant", "Arab"), or null for a number ICU does not know.
 */
char* margen_fontvalues_script_name(int32_t script, size_t* length);

margen_fontvalues_generic_families* margen_fontvalues_generic_families_new(void);

void margen_fontvalues_generic_families_free(margen_fontvalues_generic_families* families);

/*
 * Set the family for one generic family and script; an empty family removes the setting. True when it changed.
 */
bool margen_fontvalues_generic_families_set(margen_fontvalues_generic_families* families, uint8_t kind, int32_t script, const char* family, size_t length);

/*
 * The family used for a generic family in a script, after WebKit's fallbacks (Han to the preferred Chinese
 * script, then the common script). Empty when nothing is set.
 */
char* margen_fontvalues_generic_families_get(const margen_fontvalues_generic_families* families, uint8_t kind, int32_t script, size_t* length);

margen_fontvalues_description* margen_fontvalues_description_new(void);

void margen_fontvalues_description_free(margen_fontvalues_description* description);

/*
 * Replace the family list. `names` holds `count` UTF-8 names of `lengths[i]` bytes; `generic[i]` marks a generic
 * family (written in WebKit's internal form, such as "-webkit-monospace").
 */
void margen_fontvalues_description_set_families(margen_fontvalues_description* description, const char* const* names, const size_t* lengths, const bool* generic, size_t count);

void margen_fontvalues_description_set_size(margen_fontvalues_description* description, float specified, float computed);

void margen_fontvalues_description_set_style(margen_fontvalues_description* description, const margen_fontvalues_font_request* request);

/*
 * `font-kerning`: 0 auto, 1 normal, 2 none.
 */
void margen_fontvalues_description_set_kerning(margen_fontvalues_description* description, uint8_t kerning);

void margen_fontvalues_description_set_locale(margen_fontvalues_description* description, const char* locale, size_t length);

int32_t margen_fontvalues_description_script(const margen_fontvalues_description* description);

/*
 * The locale used for shaping and fallback: the specified one, except that plain Chinese becomes the user's
 * preferred Chinese (the first zh- language among the preferred languages, else zh-hans).
 */
char* margen_fontvalues_description_computed_locale(const margen_fontvalues_description* description, size_t* length);

bool margen_fontvalues_description_uses_fixed_default_size(const margen_fontvalues_description* description);

bool margen_fontvalues_description_equal(const margen_fontvalues_description* a, const margen_fontvalues_description* b);

/*
 * Family names compare case-insensitively in ASCII, as CSS requires.
 */
bool margen_fontvalues_family_names_equal(const char* a, size_t a_length, const char* b, size_t b_length);

uint32_t margen_fontvalues_family_name_hash(const char* name, size_t length);

/*
 * font-size-adjust: the aspect value (metric / font size) that `from-font` resolves to for a font with these
 * metrics, or NaN when the font lacks the metric. `metric` is FontSizeAdjust::Metric (0 ex-height, 1 cap-height,
 * 2 ch-width, 3 ic-width, 4 ic-height).
 */
float margen_fontvalues_font_size_adjust_aspect(uint8_t metric, float computed_size, const margen_fontvalues_font_metrics* metrics);

/*
 * font-size-adjust: the size a font of `size` pixels with these metrics is drawn at for `font-size-adjust: <metric>
 * <aspect>` (FontPlatformData::updateSizeWithFontSizeAdjust before its upper bound). `aspect` must be positive.
 */
float margen_fontvalues_font_size_adjust_size(uint8_t metric, float aspect, float size, const margen_fontvalues_font_metrics* metrics);

/*
 * The CSS text-spacing class of a character (TextSpacing::CharacterClass bits).
 */
uint8_t margen_fontvalues_spacing_class(uint32_t character);

/*
 * Build a font-feature-settings list from `count` (tag, value) pairs in the order given, as the style code does: a
 * later setting of a tag replaces an earlier one and the list keeps itself sorted by tag. Writes the resulting
 * settings (at most `count`) to `outTags` and `outValues` and returns how many there are.
 */
size_t margen_fontvalues_feature_settings(const char (*tags)[4], const int32_t* values, size_t count, char (*out_tags)[4], int32_t* out_values);

/*
 * Whether two lists of (tag, value) pairs make equal font-feature-settings, as font descriptions compare them.
 */
bool margen_fontvalues_feature_settings_equal(const char (*a_tags)[4], const int32_t* a_values, size_t a_count, const char (*b_tags)[4], const int32_t* b_values, size_t b_count);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_FONTVALUES_H */
