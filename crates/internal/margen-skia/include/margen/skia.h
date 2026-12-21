/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/skia.h: the C functions of the margen-skia crate, two probes that show the Skia build works: draw a
 * rectangle and read the pixels back, and match a font through fontconfig and measure a glyph
 * (shim/probe.cpp, wrapped by src/probe.rs).
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_SKIA_H
#define MARGEN_SKIA_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Clears a width x height RGBA raster surface to `background`, fills the rectangle (left, top, right, bottom) with
 * `color` (both 0xAARRGGBB) without anti-aliasing, and reads the surface back into `pixels` (width * height * 4
 * bytes) as unpremultiplied RGBA, row after row. Returns false if Skia could not make the surface or read it.
 */
bool margen_skia_probe_fill_rect(int32_t width, int32_t height, uint32_t background, float left, float top, float right, float bottom,
    uint32_t color, uint8_t* pixels);

/* What margen_skia_probe_measure_glyph reports. Bounds are relative to the glyph origin on the baseline, y down. */
typedef struct margen_skia_glyph_measure {
    /* The family name of the font fontconfig matched, NUL-terminated. */
    char family[128];
    uint16_t glyph;
    float advance;
    float left, top, right, bottom;
    float ascent, descent;
} margen_skia_glyph_measure;

/*
 * Matches `family` (normal weight, width and slant) through fontconfig, with the font manager the engine's FontCache
 * makes (SkFontMgr_New_FontConfig with the FreeType scanner), and measures the glyph of `codepoint` at `size` pixels.
 * The font manager is made for this call and loads fontconfig's configuration then, so FONTCONFIG_FILE as set at the
 * time of the call applies. Returns false when no installed font has that family, or the font has no such glyph.
 */
bool margen_skia_probe_measure_glyph(const char* family, float size, uint32_t codepoint, margen_skia_glyph_measure* out);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_SKIA_H */
