/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef MARGEN_FONTS_H
#define MARGEN_FONTS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A builder for an ordered snapshot. Use from one thread at a time.
   The list starts empty. Paths are UTF-8 locators in the platform's font
   catalogue. For other paths the host can supply bytes, which are copied. */
typedef struct margen_fonts_list margen_fonts_list;
margen_fonts_list* margen_fonts_new(void);
void margen_fonts_free(margen_fonts_list*);
void margen_fonts_add_bundled(margen_fonts_list*);
bool margen_fonts_add_bytes(margen_fonts_list*, const uint8_t* bytes, size_t length);
size_t margen_fonts_add_system(margen_fonts_list*);
size_t margen_fonts_add_file(margen_fonts_list*, const uint8_t* path, size_t length);
size_t margen_fonts_add_directory(margen_fonts_list*, const uint8_t* path, size_t length);

/* For the backend. Null list selects the bundle. Borrowed bytes remain
   valid until mutation or free. A negative face index means all faces. */
size_t margen_fonts_count(const margen_fonts_list*);
const uint8_t* margen_fonts_get(const margen_fonts_list*, size_t position,
    size_t* length, int64_t* face, bool* named_only);

#ifdef __cplusplus
}
#endif
#endif
