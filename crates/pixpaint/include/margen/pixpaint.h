/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/pixpaint.h: the C functions of the . crate.
 *
 * The Skia paint backend: installing it, raster surfaces (an unaccelerated Skia image buffer and its graphics
 * context) with their pixels read back, and drawable images made by the backend (shim/pixpaint_ffi.cpp). A
 * surface's graphics context and the images are paintlist's handles (margen/paintlist.h). Every function runs
 * on the engine thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_PIXPAINT_H
#define MARGEN_PIXPAINT_H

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
 * engine type before including this header (and defines MARGEN_PIXPAINT_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_PIXPAINT_HANDLE_TYPES
typedef struct margen_pixpaint_surface margen_pixpaint_surface;
#endif

/* ==== Functions ============================================================================================= */

/*
 * Installs the Skia backend, unless another backend (such as paintlist's null backend) was installed first, which the
 * registry keeps for the life of the process: then nothing changes and the answer is false. Installing it again is a
 * no-op. The backend also installs itself when the program starts (SkiaPaintBackend.cpp), so this call is what keeps
 * the linker from leaving the backend out of a program that never names it otherwise.
 */
bool margen_pixpaint_install(void);

bool margen_pixpaint_is_installed(void);

/*
 * A raster surface of width x height pixels in sRGB: an unaccelerated image buffer, made by the installed backend
 * (the Skia one), cleared to transparent black. Null when the size is empty or too large for a buffer. Comes with one
 * reference, which margen_pixpaint_surface_free() drops.
 */
margen_pixpaint_surface* margen_pixpaint_surface_new(uint32_t width, uint32_t height);

void margen_pixpaint_surface_free(margen_pixpaint_surface* buffer);

margen_paintlist_context* margen_pixpaint_surface_context(margen_pixpaint_surface* buffer);

/*
 * Copies the surface's pixels into rgba, rows top to bottom with no padding, 4 bytes each in the order red, green,
 * blue, alpha, unpremultiplied, in sRGB. False, with nothing written, when length is not exactly that size.
 */
bool margen_pixpaint_surface_read_rgba(const margen_pixpaint_surface* buffer, uint8_t* rgba, size_t length);

void margen_pixpaint_surface_size(const margen_pixpaint_surface* buffer, uint32_t* width, uint32_t* height);

/*
 * An image the installed backend can draw, made from width x height pixels in sRGB, 4 bytes each in the order blue,
 * green, red, alpha (an image decoder's layout): the pixels are copied into a decoded frame, which the backend wraps
 * as it wraps the frames the engine decodes. Null when bgra is not exactly that long or the backend has no image for
 * it. Comes with one reference, which the Rust side's paintlist::Image owns.
 */
margen_paintlist_image* margen_pixpaint_image_new(uint32_t width, uint32_t height, const uint8_t* bgra, size_t length, bool premultiplied);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_PIXPAINT_H */
