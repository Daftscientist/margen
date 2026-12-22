// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI of the Skia font backend: installing it and opening font sets (src/lib.rs). The fonts themselves are used
// through fontcore's API.
#include "config.h"
#include "SkiaFontBackend.h"

// The font set handle of margen/fontcore.h is the engine's font set; the other handles stay opaque here.
namespace WebCore {
class FontBackendFontSet;
class FontCascade;
}
#define MARGEN_FONTCORE_HANDLE_TYPES
typedef struct margen_fontcore_cascade margen_fontcore_cascade;
#define MARGEN_FONTCORE_FONT_SET_TYPE
typedef WebCore::FontBackendFontSet margen_fontcore_font_set;
#include <margen/textshape.h>

// Every C function defined here is declared in margen/textshape.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

extern "C" {

void margen_textshape_install()
{
    WebCore::installSkiaFontBackend();
}

margen_fontcore_font_set* margen_textshape_font_set_open(const margen_fonts_list* list)
{
    return &WebCore::SkiaFontSet::create(list).leakRef();
}

} // extern "C"
