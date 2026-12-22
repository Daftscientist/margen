/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef MARGEN_TEXTSHAPE_FONT_SET_H
#define MARGEN_TEXTSHAPE_FONT_SET_H
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct margen_fonts_list margen_fonts_list;
typedef struct margen_textshape_font_set margen_textshape_font_set;

/* Engine thread only. Open a snapshot of a list from margen/fonts.h.
   Null list means the bundle. Free the list independently after opening.
   current() and exchange() return owned handles. exchange() borrows the
   replacement. Restore the previous set after each job, including jobs
   that measure or draw an existing cascade. Free each owned handle once. */
margen_textshape_font_set* margen_textshape_font_set_open(const margen_fonts_list*);
margen_textshape_font_set* margen_textshape_font_set_current(void);
margen_textshape_font_set* margen_textshape_font_set_exchange(const margen_textshape_font_set*);
bool margen_textshape_font_set_is_current(const margen_textshape_font_set*);
void margen_textshape_font_set_free(margen_textshape_font_set*);

#ifdef __cplusplus
}
#endif
#endif
