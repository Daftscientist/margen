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

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Installs the Skia font backend for the process: from then on fonts are the fonts fontconfig lists. Call it
 * before the first font is made; calling it again does nothing.
 */
void margen_textshape_install(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TEXTSHAPE_H */
