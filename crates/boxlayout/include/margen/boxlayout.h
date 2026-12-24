/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/boxlayout.h: the C functions of the boxlayout crate.
 *
 * Layout (shim/boxlayout_ffi.cpp): lay out a document on its own, once, or the render tree of a document, again after each
 * change; then read the geometry of the boxes its nodes generate. Documents and nodes are domtree's handles
 * (margen/domtree.h); a layout is an opaque handle owned by the caller, freed with margen_boxlayout_free().
 * Strings and arrays come back allocated by this crate; free them with the margen_boxlayout_*_free()
 * functions. Every function runs on the engine thread, after cssstyle's style layer is registered.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_BOXLAYOUT_H
#define MARGEN_BOXLAYOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_BOXLAYOUT_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_BOXLAYOUT_HANDLE_TYPES
typedef struct margen_boxlayout margen_boxlayout;
#endif

/*
 * One piece of a text node or an inline box on a line: its rectangle, the range of the text it shows (UTF-16
 * offsets, for a text node), and the index of its line.
 */
typedef struct margen_boxlayout_fragment {
    float x;
    float y;
    float width;
    float height;
    unsigned start;
    unsigned end;
    size_t line;
} margen_boxlayout_fragment;

/*
 * The CSSOM View geometry of an element (margen_boxlayout_element_metrics): getBoundingClientRect(), offsetParent (a
 * node the caller owns a reference to, or null), offset*, client* and scroll* sizes. Rounded as the engine rounds them.
 */
typedef struct margen_boxlayout_metrics {
    float bounding_x;
    float bounding_y;
    float bounding_width;
    float bounding_height;
    margen_dom_node* offset_parent;
    int offset_left;
    int offset_top;
    int offset_width;
    int offset_height;
    int client_left;
    int client_top;
    int client_width;
    int client_height;
    int scroll_width;
    int scroll_height;
} margen_boxlayout_metrics;

/* ==== Functions ============================================================================================= */

/*
 * Lays out the document `documentNode`. Returns the layout (free it with margen_boxlayout_free), or null with `status`
 * set: 1 when the node is not a document, 2 when the document has no viewport, 3 when it needs a box this layout does
 * not build yet (then `detail` is a UTF-8 explanation; free it with margen_boxlayout_string_free()).
 */
margen_boxlayout* margen_boxlayout_layout(margen_dom_node* document_node, int* status, char** detail, size_t* detail_length);

/*
 * Gives the document `document_node` the layout services its renderers will use, before it has a render tree. Returns the layout
 * of the tree to come (free it with margen_boxlayout_free, after the tree), or null with `status` set: 1 when the node is not a
 * document, 4 when the document has layout services or a render tree already.
 */
margen_boxlayout* margen_boxlayout_attach(margen_dom_node* document_node, int* status);

/*
 * Lays out the render tree of a document: `layout` comes from margen_boxlayout_attach. Later calls lay out what changed in the tree
 * since. Returns 0, or 3 when the tree has a box that cannot be laid out (then `detail` says which and why, as for
 * margen_boxlayout_layout, and the layout has no geometry until a call succeeds), or 5 when the document has no render tree.
 */
int margen_boxlayout_run(margen_boxlayout* layout, char** detail, size_t* detail_length);

/*
 * The render tree and its geometry as UTF-8 text, in the format of WebKit's render tree dumps (free it with
 * margen_boxlayout_string_free()). `layout` comes from margen_boxlayout_attach. Empty when there is no geometry.
 */
char* margen_boxlayout_dump(margen_boxlayout* layout, size_t* length);

void margen_boxlayout_free(margen_boxlayout* layout);

/*
 * The geometry of the box `node` generates, as 16 floats: the border box (x, y, width, height), then the margins, the
 * borders and the padding, each as top, right, bottom, left. Returns 0 when the node generates no box.
 */
int margen_boxlayout_box(margen_boxlayout* layout, margen_dom_node* node, float* out);

/*
 * The fragments of a text node or an inline box, as an array (free it with margen_boxlayout_fragments_free()); `*out` is
 * null when there are none.
 */
size_t margen_boxlayout_fragments(margen_boxlayout* layout, margen_dom_node* node, margen_boxlayout_fragment** out);

/*
 * The line boxes of an element that lays out inline content, as an array of (x, y, width, height) floats (free it with
 * margen_boxlayout_lines_free()); returns the number of lines, and `*out` is null when there are none.
 */
size_t margen_boxlayout_lines(margen_boxlayout* layout, margen_dom_node* node, float** out);

/*
 * getClientRects() of an element: the border boxes of its box's pieces, as an array of (x, y, width, height) floats (free it
 * with margen_boxlayout_rects_free()); returns the number of rectangles, and `*out` is null when there are none.
 */
size_t margen_boxlayout_client_rects(margen_boxlayout* layout, margen_dom_node* node, float** out);

/*
 * The CSSOM View geometry of an element. Returns 0 when the node is not an element; an element without a box gets zeros.
 * A non-null `out->offset_parent` carries a reference the caller takes over.
 */
int margen_boxlayout_element_metrics(margen_boxlayout* layout, margen_dom_node* node, margen_boxlayout_metrics* out);

/*
 * The strings and arrays returned here are allocated here, so they are freed here.
 */
void margen_boxlayout_string_free(char* string);

void margen_boxlayout_fragments_free(margen_boxlayout_fragment* fragments);

void margen_boxlayout_lines_free(float* lines);

void margen_boxlayout_rects_free(float* rects);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_BOXLAYOUT_H */
