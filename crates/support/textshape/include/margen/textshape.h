/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/textshape.h: the C functions of the textshape crate.
 *
 * The Skia font backend: installing it (shim/textshape_ffi.cpp). The fonts themselves are used through
 * fontcore's functions (margen/fontcore.h).
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_TEXTSHAPE_H
#define MARGEN_TEXTSHAPE_H

#include <margen/fontcore.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Installs the Skia font backend for the process: from then on fonts are those of the font set, the bundled fonts
 * unless a program selects another. Call it before the first font is made; calling it again does nothing.
 */
void margen_textshape_install(void);

/*
 * A list of font sources, as margen-fonts builds it (margen/fonts.h). It is only read here, through its C functions.
 */
typedef struct margen_fonts_list margen_fonts_list;

/*
 * Opens a snapshot of a list of font sources as a font set, which fontcore selects (margen_fontcore_font_set_exchange)
 * for the jobs that use it. A null list is the bundled fonts. The list is not kept: free it independently after
 * opening. Data that is not a font is ignored; an empty list is an empty set. Returns an owned font set.
 */
margen_fontcore_font_set* margen_textshape_font_set_open(const margen_fonts_list* list);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TEXTSHAPE_H */
