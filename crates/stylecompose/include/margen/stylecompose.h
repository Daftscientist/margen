/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/stylecompose.h: the C functions of the stylecompose crate.
 *
 * WebKit's style composer on a document made by domtree (shim/stylecompose_ffi.cpp): it builds the document's render tree
 * and then keeps the tree and the styles in step with the document, doing again only what a change touched. The document
 * needs a viewport (margen/cssstyle.h) and no page, window or layout engine.
 *
 * Documents are domtree's handles (margen/domtree.h). The renderers are read with the functions of margen/rendertree.h,
 * from margen_render_object_of(). Every function runs on the engine thread, after margen_style_composer_register().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the compiler checks
 * every definition against it, and the crate's Rust declarations are generated from it (margen_build::Ffi). Plain C11; it
 * also compiles as C++.
 */
#ifndef MARGEN_STYLECOMPOSE_H
#define MARGEN_STYLECOMPOSE_H

#include <stdbool.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Opaque handle to a document that is being composed. The C++ that implements these functions gives it its engine type
 * before including this header (and defines MARGEN_STYLECOMPOSE_HANDLE_TYPES), so the compiler checks the definitions with
 * the real type.
 */
#ifndef MARGEN_STYLECOMPOSE_HANDLE_TYPES
typedef struct margen_style_composer margen_style_composer;
#endif

/* What one update did. All zero when nothing had changed. */
typedef struct margen_style_composer_work {
    /* Passes over the document that resolved style. */
    uint32_t passes;
    /* Elements whose style was resolved; an element that a second pass visits again counts again. */
    uint32_t elements_resolved;
    /* Renderers made for elements, their ::before and ::after, and text. */
    uint32_t renderers_created;
} margen_style_composer_work;

/*
 * Registers the composer with the style layer as the update driver of the documents it is attached to. Called once, after
 * the style, animation and render layers are registered and before any other function here.
 */
void margen_style_composer_register(void);

/*
 * Attaches a composer to a document. With `update_now` this builds the document's render tree, and `work` receives what that
 * took; without it the first update does, or the first question about a style or the layout. Returns the composer, which the
 * caller frees with margen_style_composer_detach(), or null with `status` set: 1 when the node is not a document, 2 when the
 * document has no viewport (margen_cssstyle_set_environment), 3 when it has a render tree already.
 */
margen_style_composer* margen_style_composer_attach(margen_dom_node* document, bool update_now, margen_style_composer_work* work, int* status);

/* Brings the styles and the render tree up to date with the document, its style sheets and its viewport. */
void margen_style_composer_update(margen_style_composer* composer, margen_style_composer_work* work);

/* Destroys the render tree and frees the composer. The document can be composed again. */
void margen_style_composer_detach(margen_style_composer* composer);

/* Whether the node belongs to the composer's document. */
bool margen_style_composer_has_node(margen_style_composer* composer, margen_dom_node* node);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_STYLECOMPOSE_H */
