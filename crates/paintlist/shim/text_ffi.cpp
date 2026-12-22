// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI for drawing text: a FontCascade's (fontcore's) primary font as the PaintFont a context draws, and a run of
// text drawn into a graphics context as the engine paints text (FontCascade::drawText, FontCascadePaint.cpp). In a
// file of its own so that a program that only records and replays display lists does not link the font classes.
// Called on the engine thread only (margen_wtf::engine).
#include "config.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "GraphicsContext.h"
#include "TextRun.h"
#include <wtf/text/WTFString.h>

// The handles of margen/paintlist_text.h, and of the headers it includes, are these engine objects. Only the ones this
// file uses are given their types; the others stay opaque.
#define MARGEN_FONTCORE_HANDLE_TYPES
typedef WebCore::FontCascade margen_fontcore_cascade;
#define MARGEN_PAINTLIST_HANDLE_TYPES
typedef struct margen_paintlist_path margen_paintlist_path;
typedef struct margen_paintlist_gradient margen_paintlist_gradient;
typedef struct margen_paintlist_image margen_paintlist_image;
typedef WebCore::PaintFont margen_paintlist_font;
typedef struct margen_paintlist_recorder margen_paintlist_recorder;
typedef WebCore::GraphicsContext margen_paintlist_context;
typedef struct margen_paintlist_display_list margen_paintlist_display_list;
#include <margen/paintlist_text.h>

// Every C function defined here is declared in margen/paintlist_text.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

extern "C" {

// The primary font as the drawing vocabulary sees it (a WebCore::PaintFont), with a reference taken for the caller, who
// draws glyphs with it and drops the reference with margen_paintlist_font_deref().
const PaintFont* margen_paintlist_cascade_primary_paint_font(const FontCascade* cascade)
{
    const Font& font = cascade->primaryFont();
    font.ref();
    return &font;
}

// Draws the text into a graphics context as the engine paints a run of text, its baseline starting at (x, y); returns
// the run's width.
float margen_paintlist_cascade_draw_text(const FontCascade* cascade, GraphicsContext* context, const char* text, size_t length, bool rtl, float x, float y)
{
    auto string = String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(text), length });
    TextRun run { string, 0, 0, ExpansionBehavior::defaultBehavior(), rtl ? TextDirection::RTL : TextDirection::LTR };
    return cascade->drawText(*context, run, FloatPoint(x, y)).width();
}

} // extern "C"
