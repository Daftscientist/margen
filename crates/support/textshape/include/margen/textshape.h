/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/textshape.h: the C functions of the . crate.
 *
 * WebKit's font layer: font face matching (the CSS Fonts font matching algorithm), scripts and locales,
 * generic family settings, font descriptions, font cascades over the font set (the bundled fonts by default, or the system fonts when the program asks for them) with their
 * metrics, glyphs, widths and shaped runs, and the small text value types around them
 * (shim/textshape_ffi.cpp, shim/fonts_ffi.cpp).
 *
 * Text crosses as UTF-8. Strings come back allocated by this crate, with their length next to them; free them
 * with margen_textshape_string_free(). Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_TEXTSHAPE_H
#define MARGEN_TEXTSHAPE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/paintlist.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_TEXTSHAPE_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_TEXTSHAPE_HANDLE_TYPES
typedef struct margen_textshape_generic_families margen_textshape_generic_families;
typedef struct margen_textshape_description margen_textshape_description;
typedef struct margen_textshape_cascade margen_textshape_cascade;
#endif

/* A run of shaped glyphs, in visual order (left to right), with the font each glyph comes from. */
typedef struct margen_textshape_shaped_run margen_textshape_shaped_run;

/*
 * A requested face: CSS font-weight, font-width (a percentage) and, when the style is italic or oblique, the slope
 * in degrees (italic is 14, WebKit's italicValue()).
 */
typedef struct margen_textshape_font_request {
    float weight;
    float width;
    bool has_slope;
    float slope;
} margen_textshape_font_request;

/*
 * What one face of a family offers: a closed range for each axis (a single value has minimum == maximum; a
 * variable font covers a range).
 */
typedef struct margen_textshape_face_capabilities {
    float weight_min;
    float weight_max;
    float width_min;
    float width_max;
    float slope_min;
    float slope_max;
} margen_textshape_face_capabilities;

/* Font metrics for font-size-adjust; NaN means the font does not have that metric. */
typedef struct margen_textshape_font_metrics {
    float x_height;
    float cap_height;
    float zero_width;
    float ideogram_width;
} margen_textshape_font_metrics;

/* The metrics of a font, in CSS pixels at the cascade's size. */
typedef struct margen_textshape_font_info {
    float size;
    float ascent;
    float descent;
    float line_spacing;
    float x_height;
    float space_width;
    unsigned units_per_em;
} margen_textshape_font_info;

/* One glyph of a shaped run: the glyph, its advance, and the UTF-16 offset of its character (-1 for none). */
typedef struct margen_textshape_shaped_glyph {
    uint16_t glyph;
    float advance;
    int64_t offset;
} margen_textshape_shaped_glyph;

/* ==== Functions ============================================================================================= */

/* Frees a string returned by a margen_textshape_* function. */
void margen_textshape_string_free(char* string);

/*
 * The index of the face that CSS Fonts 4 font matching (section 5.2) picks for the request: width first, then
 * style, then weight. `count` must be at least 1.
 */
size_t margen_textshape_select_face(const margen_textshape_font_request* request, const margen_textshape_face_capabilities* faces, size_t count);

/*
 * The weights CSS `bolder` and `lighter` give relative to an inherited weight (CSS Fonts 4, section 2.2).
 */
float margen_textshape_bolder_weight(float weight);

float margen_textshape_lighter_weight(float weight);

/*
 * The script a BCP 47 locale is written in, as WebKit chooses fonts for it (USCRIPT_COMMON when it does not know).
 */
int32_t margen_textshape_locale_script(const char* locale, size_t length);

/*
 * An ISO 15924 script code ("Hant", "arab", "Zyyy") as the UScriptCode WebKit keys per-script fonts by, or
 * USCRIPT_INVALID_CODE (-1) for a code it does not know.
 */
int32_t margen_textshape_script_from_name(const char* name, size_t length);

/*
 * ICU's ISO 15924 short name of a script ("Hant", "Arab"), or null for a number ICU does not know.
 */
char* margen_textshape_script_name(int32_t script, size_t* length);

margen_textshape_generic_families* margen_textshape_generic_families_new(void);

void margen_textshape_generic_families_free(margen_textshape_generic_families* families);

/*
 * Set the family for one generic family and script; an empty family removes the setting. True when it changed.
 */
bool margen_textshape_generic_families_set(margen_textshape_generic_families* families, uint8_t kind, int32_t script, const char* family, size_t length);

/*
 * The family used for a generic family in a script, after WebKit's fallbacks (Han to the preferred Chinese
 * script, then the common script). Empty when nothing is set.
 */
char* margen_textshape_generic_families_get(const margen_textshape_generic_families* families, uint8_t kind, int32_t script, size_t* length);

margen_textshape_description* margen_textshape_description_new(void);

void margen_textshape_description_free(margen_textshape_description* description);

/*
 * Replace the family list. `names` holds `count` UTF-8 names of `lengths[i]` bytes; `generic[i]` marks a generic
 * family (written in WebKit's internal form, such as "-webkit-monospace").
 */
void margen_textshape_description_set_families(margen_textshape_description* description, const char* const* names, const size_t* lengths, const bool* generic, size_t count);

void margen_textshape_description_set_size(margen_textshape_description* description, float specified, float computed);

void margen_textshape_description_set_style(margen_textshape_description* description, const margen_textshape_font_request* request);

void margen_textshape_description_set_locale(margen_textshape_description* description, const char* locale, size_t length);

int32_t margen_textshape_description_script(const margen_textshape_description* description);

/*
 * The locale used for shaping and fallback: the specified one, except that plain Chinese becomes the user's
 * preferred Chinese (the first zh- language among the preferred languages, else zh-hans).
 */
char* margen_textshape_description_computed_locale(const margen_textshape_description* description, size_t* length);

bool margen_textshape_description_uses_fixed_default_size(const margen_textshape_description* description);

bool margen_textshape_description_equal(const margen_textshape_description* a, const margen_textshape_description* b);

/*
 * Family names compare case-insensitively in ASCII, as CSS requires.
 */
bool margen_textshape_family_names_equal(const char* a, size_t a_length, const char* b, size_t b_length);

uint32_t margen_textshape_family_name_hash(const char* name, size_t length);

/*
 * font-size-adjust: the aspect value (metric / font size) that `from-font` resolves to for a font with these
 * metrics, or NaN when the font lacks the metric. `metric` is FontSizeAdjust::Metric (0 ex-height, 1 cap-height,
 * 2 ch-width, 3 ic-width, 4 ic-height).
 */
float margen_textshape_font_size_adjust_aspect(uint8_t metric, float computed_size, const margen_textshape_font_metrics* metrics);

/*
 * font-size-adjust: the size a font of `size` pixels with these metrics is drawn at for `font-size-adjust: <metric>
 * <aspect>` (FontPlatformData::updateSizeWithFontSizeAdjust before its upper bound). `aspect` must be positive.
 */
float margen_textshape_font_size_adjust_size(uint8_t metric, float aspect, float size, const margen_textshape_font_metrics* metrics);

/*
 * The CSS text-spacing class of a character (TextSpacing::CharacterClass bits).
 */
uint8_t margen_textshape_spacing_class(uint32_t character);

/*
 * Build a font-feature-settings list from `count` (tag, value) pairs in the order given, as the style code does: a
 * later setting of a tag replaces an earlier one and the list keeps itself sorted by tag. Writes the resulting
 * settings (at most `count`) to `outTags` and `outValues` and returns how many there are.
 */
size_t margen_textshape_feature_settings(const char (*tags)[4], const int32_t* values, size_t count, char (*out_tags)[4], int32_t* out_values);

/*
 * Whether two lists of (tag, value) pairs make equal font-feature-settings, as font descriptions compare them.
 */
bool margen_textshape_feature_settings_equal(const char (*a_tags)[4], const int32_t* a_values, size_t a_count, const char (*b_tags)[4], const int32_t* b_values, size_t b_count);

/*
 * A font cascade over a copy of `description`: its families resolved to fonts through the font cache, which asks
 * the font set, with no web fonts (no font selector).
 */
margen_textshape_cascade* margen_textshape_cascade_new(const margen_textshape_description* description);

void margen_textshape_cascade_free(margen_textshape_cascade* cascade);

/*
 * The primary font: the first family of the list that is installed (the font cache's last resort font when none
 * is). Returns its family name and fills `info`.
 */
char* margen_textshape_cascade_primary_font(const margen_textshape_cascade* cascade, margen_textshape_font_info* info, size_t* family_length);

/*
 * The primary font as the drawing vocabulary sees it (a WebCore::PaintFont), with a reference taken for the caller, who
 * draws glyphs with it and drops the reference through paintlist.
 */
const margen_paintlist_font* margen_textshape_cascade_primary_paint_font(const margen_textshape_cascade* cascade);

/*
 * The glyph the cascade draws `character` with: the first font of the family list that has it, else a system
 * fallback font from the font set. Returns the font's family name, or null when no font in the set has the character.
 */
char* margen_textshape_cascade_glyph(const margen_textshape_cascade* cascade, uint32_t character, uint16_t* glyph, size_t* family_length);

/*
 * Which shaper the engine picks for the text: 0 simple, 1 complex, 2 simple with glyph overflow (FontCascadeCodePath).
 */
uint8_t margen_textshape_cascade_code_path(const margen_textshape_cascade* cascade, const char* text, size_t length);

/*
 * The width of the text, laid out the way the engine measures it for layout (FontCascade::width picks the shaper).
 */
float margen_textshape_cascade_width(const margen_textshape_cascade* cascade, const char* text, size_t length, bool rtl);

/*
 * Draws the text into a graphics context (paintlist's) as the engine paints a run of text, its baseline starting at
 * (x, y); returns the run's width.
 */
float margen_textshape_cascade_draw_text(const margen_textshape_cascade* cascade, margen_paintlist_context* context, const char* text, size_t length, bool rtl, float x, float y);

/*
 * Shape the text with one of the two shapers: `complex` false runs WidthIterator, true runs ComplexTextController
 * (HarfBuzz). `rtl` lays the run out right to left.
 */
margen_textshape_shaped_run* margen_textshape_cascade_shape(const margen_textshape_cascade* cascade, const char* text, size_t length, bool rtl, bool complex);

size_t margen_textshape_shaped_run_count(const margen_textshape_shaped_run* run);

float margen_textshape_shaped_run_width(const margen_textshape_shaped_run* run);

/*
 * Glyph `index` of the run; returns the family name of its font.
 */
char* margen_textshape_shaped_run_glyph(const margen_textshape_shaped_run* run, size_t index, margen_textshape_shaped_glyph* glyph, size_t* family_length);

void margen_textshape_shaped_run_free(margen_textshape_shaped_run* run);

/*
 * The family the font set gives for a family name, when the font cache finds a font of that family: the
 * name as the font spells it ("ahem" finds "Ahem"), or null when no installed font has the family.
 */
char* margen_textshape_installed_family(const char* family, size_t length, size_t* family_length);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TEXTSHAPE_H */
