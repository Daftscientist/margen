/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/textshape.h: the C functions of the textshape crate.
 *
 * WebKit's font backend: font cascades over the installed fonts (fontconfig) with their metrics, glyphs, widths
 * and shaped runs (shim/fonts_ffi.cpp). The font descriptions they are made from are fontvalues' (margen/fontvalues.h).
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
#include <margen/fontvalues.h>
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
typedef struct margen_textshape_cascade margen_textshape_cascade;
#endif

/* A run of shaped glyphs, in visual order (left to right), with the font each glyph comes from. */
typedef struct margen_textshape_shaped_run margen_textshape_shaped_run;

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
 * A font cascade over a copy of `description`: its families resolved to fonts through the font cache, which asks
 * fontconfig, with no web fonts (no font selector).
 */
margen_textshape_cascade* margen_textshape_cascade_new(const margen_fontvalues_description* description);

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
 * fallback font from fontconfig. Returns the font's family name, or null when no installed font has the character.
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
 * The family fontconfig gives for a family name, when the font cache finds an installed font of that family: the
 * name as the font spells it ("ahem" finds "Ahem"), or null when no installed font has the family.
 */
char* margen_textshape_installed_family(const char* family, size_t length, size_t* family_length);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TEXTSHAPE_H */
