/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/domtree.h: the C functions of the . crate.
 *
 * WebKit's DOM tree (shim/domtree_ffi.cpp): documents, nodes, attributes, mutation, selectors and
 * serialisation, with no style, render, page-runtime or loader behind it. The localization functions are in
 * margen/localization.h.
 *
 * Nodes cross the boundary as owning handles (one reference each); every node handle is released with
 * margen_dom_release(), and a document with margen_dom_release_document(). Strings come back as UTF-8
 * allocated by this crate; free them with margen_dom_free_string(). Functions that can fail return 0 on
 * success, or the legacy DOMException code of the failure (see margen_dom_error_code()). Every function runs
 * on the engine thread, after webnames has built the name tables there.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_DOMTREE_H
#define MARGEN_DOMTREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_DOMTREE_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_DOMTREE_HANDLE_TYPES
typedef struct margen_dom_node margen_dom_node;
#endif

/* An HTML document with its own settings. */
typedef struct margen_dom_document margen_dom_document;

/* ==== Functions ============================================================================================= */

/*
 * The code the functions here return for a failure with the WebKit ExceptionCode `exception_code`, for the crates
 * built on the tree.
 */
int margen_dom_error_code(uint8_t exception_code);

margen_dom_document* margen_dom_document_new(const char* url, size_t url_length);

void margen_dom_release_document(margen_dom_document* document);

margen_dom_node* margen_dom_document_node(margen_dom_document* document);

void margen_dom_release(margen_dom_node* node);

/* Frees a string returned by a margen_dom_* function. */
void margen_dom_free_string(char* string);

/*
 * Creation: null on an invalid name. An element of the HTML namespace with that (lower-cased) local name: the plain HTMLElement class, so the
 * element classes with form, media and rendering behaviour (the HTML element factory) stay out of the link; the text control below is the one exception.
 */
margen_dom_node* margen_dom_create_element(margen_dom_document* document, const char* name, size_t length);

margen_dom_node* margen_dom_create_text(margen_dom_document* document, const char* data, size_t length);

/*
 * Mutation: 0 on success, the DOMException code otherwise.
 */
int margen_dom_append_child(margen_dom_node* parent, margen_dom_node* child);

int margen_dom_insert_before(margen_dom_node* parent, margen_dom_node* child, margen_dom_node* reference);

int margen_dom_remove_child(margen_dom_node* parent, margen_dom_node* child);

int margen_dom_replace_child(margen_dom_node* parent, margen_dom_node* child, margen_dom_node* old);

int margen_dom_set_attribute(margen_dom_node* node, const char* name, size_t name_length, const char* value, size_t value_length);

int margen_dom_remove_attribute(margen_dom_node* node, const char* name, size_t name_length);

/*
 * Returns a malloc'd value, or null when the attribute is absent.
 */
char* margen_dom_get_attribute(margen_dom_node* node, const char* name, size_t name_length, size_t* length);

int margen_dom_set_text_content(margen_dom_node* node, const char* data, size_t length);

char* margen_dom_text_content(margen_dom_node* node, size_t* length);

margen_dom_node* margen_dom_clone(margen_dom_node* node, int deep);

/*
 * Tree navigation: borrowed pointers are never handed out, every result is a new owning handle or null.
 */
margen_dom_node* margen_dom_parent(margen_dom_node* node);

margen_dom_node* margen_dom_first_child(margen_dom_node* node);

margen_dom_node* margen_dom_next_sibling(margen_dom_node* node);

unsigned margen_dom_node_type(margen_dom_node* node);

char* margen_dom_node_name(margen_dom_node* node, size_t* length);

/*
 * Selectors: the first match under the node, null when none (error: *error is set to the exception code).
 */
margen_dom_node* margen_dom_query_selector(margen_dom_node* node, const char* selectors, size_t length, int* error);

unsigned margen_dom_query_selector_all_count(margen_dom_node* node, const char* selectors, size_t length, int* error);

int margen_dom_matches(margen_dom_node* node, const char* selectors, size_t length, int* error);

/*
 * Serialisation: the markup of the node's descendants (the node itself for a text node), as the HTML fragment serialisation algorithm.
 */
char* margen_dom_serialize_children(margen_dom_node* node, size_t* length);

char* margen_dom_serialize_node(margen_dom_node* node, size_t* length);

/*
 * The text-control path (inner text element, its shadow tree and value synchronisation) with no renderer: a <textarea>.
 */
margen_dom_node* margen_dom_create_textarea(margen_dom_document* document);

void margen_dom_text_control_set_value(margen_dom_node* node, const char* data, size_t length);

/*
 * Sets the inner text directly (the assertion-enabled path of HTMLTextFormControlElement::setInnerTextValue).
 */
void margen_dom_text_control_set_inner_text(margen_dom_node* node, const char* data, size_t length);

char* margen_dom_text_control_value(margen_dom_node* node, size_t* length);

/*
 * The web API (margen/dom.h, generated in webapi/): the same node as a handle of the web API's Node interface, a new
 * reference that is released with margen_node_release. It lets a program built on this crate's functions call the
 * generated web API on its nodes. Only the type is named here: margen/dom.h defines it.
 */
struct margen_node;
struct margen_node* margen_dom_node_web(margen_dom_node* node);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_DOMTREE_H */
