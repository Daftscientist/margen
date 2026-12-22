/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/imgcodec.h: the C functions of the . crate.
 *
 * WebKit's image decoders (PNG, JPEG, GIF, WebP, BMP and ICO/CUR) (shim/imgcodec_ffi.cpp).
 *
 * A decoder is fed the whole encoded file received so far (margen_imgcodec_decoder_set_data) and answers what
 * that much data allows: the format, the size, the frame count, and the pixels of each frame. Pixels come back
 * as the decoder's own storage, which a frame handle keeps alive until margen_imgcodec_frame_free. One handle
 * must not be used from two threads at once.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_IMGCODEC_H
#define MARGEN_IMGCODEC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/* Opaque handles. The C++ that implements these functions defines the structs. */
typedef struct margen_imgcodec_decoder margen_imgcodec_decoder;
typedef struct margen_imgcodec_frame margen_imgcodec_frame;

/* ==== Functions ============================================================================================= */

/*
 * Creates the decoder for the format the data's signature names, and gives it the data. Returns null when no decoder
 * recognises the signature, including when there are too few bytes to tell yet (fewer than 14: the WebP signature is
 * the longest). The options are the engine's: premultiplied alpha, and whether embedded colour profiles and gamma are
 * applied.
 */
margen_imgcodec_decoder* margen_imgcodec_decoder_new(const uint8_t* bytes, size_t length, bool all_data_received, bool premultiply_alpha, bool apply_color_profiles);

void margen_imgcodec_decoder_free(margen_imgcodec_decoder* decoder);

/*
 * Replaces the data with the whole file received so far (not just the new bytes), as the engine does while a load
 * progresses.
 */
void margen_imgcodec_decoder_set_data(margen_imgcodec_decoder* decoder, const uint8_t* bytes, size_t length, bool all_data_received);

/*
 * EncodedDataStatus: 0 error, 1 unknown, 2 type available, 3 size available, 4 complete.
 */
int margen_imgcodec_decoder_status(const margen_imgcodec_decoder* decoder);

void margen_imgcodec_decoder_size(const margen_imgcodec_decoder* decoder, int* width, int* height);

size_t margen_imgcodec_decoder_frame_count(const margen_imgcodec_decoder* decoder);

/*
 * RepetitionCount: 0 none (a still image), -1 forever, otherwise the number of times the animation plays.
 */
int margen_imgcodec_decoder_repetition_count(const margen_imgcodec_decoder* decoder);

/*
 * The file name extension the format usually has ("png", "jpg", "gif", "webp", "bmp", "ico"), as UTF-8 allocated with
 * malloc; free it with margen_imgcodec_string_free.
 */
char* margen_imgcodec_decoder_filename_extension(const margen_imgcodec_decoder* decoder, size_t* length);

/* Frees a string returned by a margen_imgcodec_* function. */
void margen_imgcodec_string_free(char* string);

/*
 * The cursor hot spot of a CUR file; false for every other format.
 */
bool margen_imgcodec_decoder_hot_spot(const margen_imgcodec_decoder* decoder, int* x, int* y);

void margen_imgcodec_decoder_frame_size(const margen_imgcodec_decoder* decoder, size_t index, int* width, int* height);

bool margen_imgcodec_decoder_frame_is_complete(const margen_imgcodec_decoder* decoder, size_t index);

bool margen_imgcodec_decoder_frame_has_alpha(const margen_imgcodec_decoder* decoder, size_t index);

/*
 * How long the frame is shown, in seconds, with the engine's rule that 10 ms or less means 100 ms.
 */
double margen_imgcodec_decoder_frame_duration(const margen_imgcodec_decoder* decoder, size_t index);

/*
 * ImageOrientation: the EXIF orientation value 1 to 8 (1 is upright).
 */
int margen_imgcodec_decoder_frame_orientation(const margen_imgcodec_decoder* decoder, size_t index);

/*
 * Decodes the frame as far as the data allows. Returns null when there is nothing to show yet or the frame is invalid.
 */
margen_imgcodec_frame* margen_imgcodec_decoder_decode_frame(margen_imgcodec_decoder* decoder, size_t index);

/*
 * The frame's pixels: width * height 32-bit words, rows top to bottom with no padding, each an ARGB colour read as a
 * native-endian uint32_t (bytes B, G, R, A on little-endian machines), in sRGB.
 */
const uint8_t* margen_imgcodec_frame_pixels(const margen_imgcodec_frame* frame, size_t* length, int* width, int* height, bool* premultiplied);

void margen_imgcodec_frame_free(margen_imgcodec_frame* frame);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_IMGCODEC_H */
