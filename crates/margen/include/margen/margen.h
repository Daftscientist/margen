/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/margen.h: everything the Margen library (libmargen) offers C, in one include.
 *
 *   margen/abi.h       strings, status codes and the last error, handles, callbacks, the document thread
 *   margen/window.h    the Window: the content, its settings and the engines, and window.getComputedStyle
 *   margen/dom.h       the DOM core: nodes, documents, elements, events, mutation observers, ranges
 *   margen/html.h      the HTML elements, forms and inputs
 *   margen/cssom.h     the CSS object model: style declarations, style sheets, rules
 *
 * Start with margen_window_new; the rest of the API is the web's, named margen_<interface>_<member>. The rules every
 * function follows (who owns what, how errors are reported, which thread to call on) are in docs/BINDINGS.md.
 */
#ifndef MARGEN_MARGEN_H
#define MARGEN_MARGEN_H

#include <margen/abi.h>
#include <margen/common.h>
#include <margen/dom.h>
#include <margen/html.h>
#include <margen/cssom.h>
#include <margen/window.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Makes the calling thread the document thread and sets the engine up on it: the name tables, the DOM, the HTML and
 * XML parsers, the style engine. Every other function must then be called on this thread. Returns true on the
 * document thread (also when called again there), false on any other thread. margen_window_new calls it for you; call
 * it yourself before using the web API without a window (new Event(...), for example).
 */
MARGEN_API bool margen_init(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_MARGEN_H */
