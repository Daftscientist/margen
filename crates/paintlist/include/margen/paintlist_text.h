/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/paintlist_text.h: the paintlist crate's C functions for drawing text.
 *
 * A font cascade's (fontcore's) primary font as the PaintFont a graphics context draws glyphs of, and a run of
 * text drawn into a graphics context as the engine paints text (FontCascade::drawText; shim/text_ffi.cpp). Which
 * glyphs there are is the installed font backend's answer; with none, text draws nothing. Every function runs on
 * the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_PAINTLIST_TEXT_H
#define MARGEN_PAINTLIST_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <margen/fontcore.h>
#include <margen/paintlist.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The cascade's primary font as the drawing vocabulary sees it (a WebCore::PaintFont), with a reference taken for
 * the caller, who draws glyphs with it and drops the reference with margen_paintlist_font_deref().
 */
const margen_paintlist_font* margen_paintlist_cascade_primary_paint_font(const margen_fontcore_cascade* cascade);

/*
 * Draws the text into a graphics context as the engine paints a run of text, its baseline starting at (x, y), laid
 * out right to left when `rtl` is true; returns the run's width.
 */
float margen_paintlist_cascade_draw_text(const margen_fontcore_cascade* cascade, margen_paintlist_context* context, const char* text, size_t length, bool rtl, float x, float y);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_PAINTLIST_TEXT_H */
