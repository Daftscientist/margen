/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/margen.h: everything the Margen library (libmargen) offers C, in one include.
 *
 *   margen/abi.h       strings, status codes and the last error, handles, callbacks, the document thread
 *   margen/window.h    the Window: the content, its settings and the engines, and window.getComputedStyle
 *   margen/loader.h    what answers a page's requests: hooks, limits, caches and recordings
 *   margen/dom.h       the DOM core: nodes, documents, elements, events, mutation observers, ranges
 *   margen/html.h      the HTML elements, forms and inputs
 *   margen/svg.h       the SVG elements, their animated attributes, lengths, transforms and lists
 *   margen/cssom.h     the CSS object model: style declarations, style sheets, rules
 *   margen/cssom_view.h  geometry: getBoundingClientRect, offsetTop, clientWidth
 *   margen/web_animations.h
 *                      animations: element.animate(), CSS animations and transitions, their timelines and events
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
#include <margen/svg.h>
#include <margen/cssom.h>
#include <margen/cssom_view.h>
#include <margen/web_animations.h>
#include <margen/window.h>
#include <margen/loader.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Starts the engine thread, if it is not running, and sets the engine up on it: the name tables, the DOM, the HTML and
 * XML parsers, the style and layout engines and the loader. It may be called from any thread, and again. Every function may be called from any
 * thread afterwards (margen/abi.h, "Threads"). Returns false only if the engine cannot run, because a thread of the
 * program's own took the document thread. margen_window_new calls it for you; call it yourself before using the web
 * API without a window (new Event(...), for example).
 */
MARGEN_API bool margen_init(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_MARGEN_H */
