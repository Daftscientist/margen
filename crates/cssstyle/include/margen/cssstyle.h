/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/cssstyle.h: the C functions of the . crate.
 *
 * WebKit's style system over the DOM tree (shim/cssstyle_ffi.cpp): the style layer, a standalone viewport,
 * and computed values as getComputedStyle() serializes them. Nodes are domtree's handles (margen/domtree.h).
 *
 * Strings come back as UTF-8 allocated by this crate; free them with margen_style_string_free(). Every
 * function runs on the engine thread, after margen_style_register_layer().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_CSSSTYLE_H
#define MARGEN_CSSSTYLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Installs the style theme (Adwaita: system colours and the form control styles) and registers the style layer with the
 * DOM layer registry, which the DOM asks for style sheets, style resolution and media queries; without it a document
 * has no style. Called once, by the Rust side's STYLE_LAYER initializer on the engine thread, before any other function
 * here. The integrated engine installs the same theme and registers the same layer (registerEngineDOMLayers()).
 */
void margen_style_register_layer(void);

/*
 * Gives a document without a host (every document the domtree crate creates) a viewport of `width` x `height` CSS pixels,
 * which viewport-percentage units and the viewport media features measure. Returns 1, or 0 when `documentNode` is not a
 * document or the document has a host.
 */
int margen_style_set_viewport(margen_dom_node* document_node, unsigned width, unsigned height);

/*
 * The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
 * longhand, a shorthand, or a custom property (`--name`). Returns a UTF-8 string (free it with margen_style_string_free()), or
 * null when the node is not a connected element (status 1) or the property name is unknown (status 2).
 */
char* margen_style_computed_value(margen_dom_node* node, const char* name, size_t name_length, size_t* out_length, int* status);

/*
 * Frees a string returned by a margen_style_* function. The strings are allocated here, so they are freed here.
 */
void margen_style_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_CSSSTYLE_H */
