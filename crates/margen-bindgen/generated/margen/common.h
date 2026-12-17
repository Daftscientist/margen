/*
 * Margen web API C ABI: what every generated group header shares beyond margen/abi.h.
 *
 * Part of the margen-bindgen output; copied unchanged into every generated tree. The runtime itself (strings, status codes
 * and the last error, optional values, the document thread and the release queue, MARGEN_API and the ABI version) is the
 * margen-abi crate's margen/abi.h. This header adds the two things the generated headers need that it does not have:
 * lists of numbers and booleans, and MARGEN_INLINE. The design is in docs/BINDINGS.md.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef MARGEN_COMMON_H
#define MARGEN_COMMON_H

#include <margen/abi.h>

/* Inline helpers in the headers (the upcasts). Marked unused so that a header compiled on its own, or a program that
   uses none of them, gets no warning. */
#if defined(__GNUC__)
#  define MARGEN_INLINE static inline __attribute__((unused))
#else
#  define MARGEN_INLINE static inline
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------------------------------------------------------
 * Sequences of numbers and booleans (section 6). Slices are borrowed inputs; arrays are owned outputs, freed with
 * margen_<type>_array_free. Strings have margen_str_slice and margen_string_array in margen/abi.h.
 * ------------------------------------------------------------------------------------------------------------------- */

#define MARGEN_SEQUENCE(name, type) \
    typedef struct margen_##name##_slice { const type* items; size_t len; } margen_##name##_slice; \
    typedef struct margen_##name##_array { type* items; size_t len; } margen_##name##_array; \
    MARGEN_API void margen_##name##_array_free(margen_##name##_array a)
MARGEN_SEQUENCE(bool, bool);
MARGEN_SEQUENCE(i8, int8_t);
MARGEN_SEQUENCE(u8, uint8_t);
MARGEN_SEQUENCE(i16, int16_t);
MARGEN_SEQUENCE(u16, uint16_t);
MARGEN_SEQUENCE(i32, int32_t);
MARGEN_SEQUENCE(u32, uint32_t);
MARGEN_SEQUENCE(i64, int64_t);
MARGEN_SEQUENCE(u64, uint64_t);
MARGEN_SEQUENCE(f32, float);
MARGEN_SEQUENCE(f64, double);
#undef MARGEN_SEQUENCE

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MARGEN_COMMON_H */
