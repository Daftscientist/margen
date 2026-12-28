/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/svgdom.h: the C functions of the . crate.
 *
 * WebKit's SVG DOM (shim/svgdom_ffi.cpp): the SVG element classes, their attribute parsing and reflection,
 * and length resolution, on a DOM tree made by domtree. Nodes are domtree's handles (margen/domtree.h). No
 * SVG renderer, filter, rasteriser or style resolution is behind it.
 *
 * Strings come back as UTF-8 allocated by this crate; free them with margen_svg_string_free(). Every
 * function runs on the engine thread, after margen_svg_register_namespace().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_SVGDOM_H
#define MARGEN_SVGDOM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Registers the SVG namespace provider (the SVG element factory and document extensions) with the DOM layer registry:
 * Document::createElementNS and the parsers ask it for the provider of the SVG namespace, and without one they make plain
 * elements of an unknown namespace. Called once, by the Rust side's SVG_NAMESPACE initializer on the engine thread,
 * before any other function here (the integrated engine registers the same provider in registerEngineDOMLayers()).
 */
void margen_svg_register_namespace(void);

/*
 * An element in the SVG namespace, null when the name is invalid. Known SVG names create their class; unknown ones a plain SVGElement.
 */
margen_dom_node* margen_svg_create_element(margen_dom_node* node, const char* name, size_t length);

/*
 * 1 when the node is an SVGElement, 2 when it is an <svg> element, 0 otherwise.
 */
int margen_svg_kind(margen_dom_node* node);

/*
 * The viewBox of an <svg> element after attribute parsing: 1 and four numbers when it is valid, 0 otherwise.
 */
int margen_svg_view_box(margen_dom_node* node, float* out);

/*
 * The local transform of a graphics element (its transform attribute, the matrix of the list): 1 and a b c d e f, 0 when it is not one.
 */
int margen_svg_transform_attribute(margen_dom_node* node, double* out);

/*
 * A length attribute value in user units: parses `text` in the given mode (0 other, 1 width, 2 height) and resolves its unit with the
 * element as context. Returns 0 on a parse error.
 */
int margen_svg_resolve_length(margen_dom_node* node, const char* text, size_t length, int mode, float* out);

/*
 * The canonical string of a parsed length (unit and number normalised), empty-null on a parse error.
 */
char* margen_svg_normalize_length(const char* text, size_t length, size_t* out_length);

/*
 * Frees a string returned by a margen_svg_* function. The strings are allocated here, so they are freed here.
 */
void margen_svg_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_SVGDOM_H */
