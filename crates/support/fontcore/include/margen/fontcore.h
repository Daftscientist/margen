/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/fontcore.h: the C functions of the fontcore crate.
 *
 * WebKit's fonts: font cascades with their metrics, glyphs, widths and shaped runs (shim/fontcore_ffi.cpp). The
 * fonts are read through the installed font backend (FontBackend.h); with none installed every font is an empty
 * face. The font descriptions cascades are made from are fontvalues' (margen/fontvalues.h).
 *
 * Text crosses as UTF-8. Strings come back allocated by this crate, with their length next to them; free them
 * with margen_fontcore_string_free(). Every function runs on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_FONTCORE_H
#define MARGEN_FONTCORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/fontvalues.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_FONTCORE_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_FONTCORE_HANDLE_TYPES
typedef struct margen_fontcore_cascade margen_fontcore_cascade;
#endif

/*
 * A font set of the font backend (FontBackend.h's FontBackendFontSet): the fonts that families and fallback fonts are
 * found in. The C++ that implements the font set functions defines MARGEN_FONTCORE_FONT_SET_TYPE and gives the handle
 * its engine type.
 */
#ifndef MARGEN_FONTCORE_FONT_SET_TYPE
typedef struct margen_fontcore_font_set margen_fontcore_font_set;
#endif

/* A run of shaped glyphs, in visual order (left to right), with the font each glyph comes from. */
typedef struct margen_fontcore_shaped_run margen_fontcore_shaped_run;

/* The metrics of a font, in CSS pixels at the cascade's size. */
typedef struct margen_fontcore_font_info {
    float size;
    float ascent;
    float descent;
    float line_spacing;
    float x_height;
    float space_width;
    unsigned units_per_em;
} margen_fontcore_font_info;

/* One glyph of a shaped run: the glyph, its advance, and the UTF-16 offset of its character (-1 for none). */
typedef struct margen_fontcore_shaped_glyph {
    uint16_t glyph;
    float advance;
    int64_t offset;
} margen_fontcore_shaped_glyph;

/* ==== Functions ============================================================================================= */

/* Frees a string returned by a margen_fontcore_* function. */
void margen_fontcore_string_free(char* string);

/*
 * A font cascade over a copy of `description`: its families resolved to fonts through the font cache, which asks
 * the installed font backend, with no web fonts (no font selector).
 */
margen_fontcore_cascade* margen_fontcore_cascade_new(const margen_fontvalues_description* description);

void margen_fontcore_cascade_free(margen_fontcore_cascade* cascade);

/*
 * The primary font: the first family of the list that is installed (the font cache's last resort font when none
 * is). Returns its family name and fills `info`.
 */
char* margen_fontcore_cascade_primary_font(const margen_fontcore_cascade* cascade, margen_fontcore_font_info* info, size_t* family_length);

/*
 * The glyph the cascade draws `character` with: the first font of the family list that has it, else a system
 * fallback font from the font backend. Returns the font's family name, or null when no font has the character.
 */
char* margen_fontcore_cascade_glyph(const margen_fontcore_cascade* cascade, uint32_t character, uint16_t* glyph, size_t* family_length);

/*
 * Which shaper the engine picks for the text: 0 simple, 1 complex, 2 simple with glyph overflow (FontCascadeCodePath).
 */
uint8_t margen_fontcore_cascade_code_path(const margen_fontcore_cascade* cascade, const char* text, size_t length);

/*
 * The width of the text, laid out the way the engine measures it for layout (FontCascade::width picks the shaper).
 */
float margen_fontcore_cascade_width(const margen_fontcore_cascade* cascade, const char* text, size_t length, bool rtl);

/*
 * Shape the text with one of the two shapers: `complex` false runs WidthIterator, true runs ComplexTextController
 * (the backend's shaper). `rtl` lays the run out right to left.
 */
margen_fontcore_shaped_run* margen_fontcore_cascade_shape(const margen_fontcore_cascade* cascade, const char* text, size_t length, bool rtl, bool complex);

size_t margen_fontcore_shaped_run_count(const margen_fontcore_shaped_run* run);

float margen_fontcore_shaped_run_width(const margen_fontcore_shaped_run* run);

/*
 * Glyph `index` of the run; returns the family name of its font.
 */
char* margen_fontcore_shaped_run_glyph(const margen_fontcore_shaped_run* run, size_t index, margen_fontcore_shaped_glyph* glyph, size_t* family_length);

void margen_fontcore_shaped_run_free(margen_fontcore_shaped_run* run);

/*
 * The family the font backend gives for a family name, when the font cache finds a font of that family: the
 * name as the font spells it ("ahem" finds "Ahem"), or null when the backend has no font of the family.
 */
char* margen_fontcore_installed_family(const char* family, size_t length, size_t* family_length);

/*
 * Font sets are what a host selects for a while and a cascade keeps for its life. A handle is an owned reference:
 * free it once.
 *
 * The font set that is active on the engine thread, or null with no backend, or one without font sets.
 */
margen_fontcore_font_set* margen_fontcore_font_set_current(void);

/*
 * Makes `replacement` the active font set and returns the previous one (null when there was none). The font cache
 * forgets the fonts it found in the previous set. A null replacement changes nothing.
 */
margen_fontcore_font_set* margen_fontcore_font_set_exchange(margen_fontcore_font_set* replacement);

bool margen_fontcore_font_set_is_current(const margen_fontcore_font_set* font_set);

void margen_fontcore_font_set_free(margen_fontcore_font_set* font_set);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_FONTCORE_H */
