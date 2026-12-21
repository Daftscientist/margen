/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/cssstyle.h: the C functions of the . crate.
 *
 * WebKit's style system over the DOM tree (shim/cssstyle_ffi.cpp): the style layer, the environment (viewport, page
 * zoom, device pixel ratio, colour scheme, media type), computed values as getComputedStyle() serializes them, and the
 * CSSOM edits that change style. Nodes are domtree's handles (margen/domtree.h).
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

/* The environment a document without a host is styled for. The fields are plain numbers so that every language can fill
 * them in (color_scheme: 0 light, 1 dark; media_type: 0 screen, 1 print). */
typedef struct margen_style_environment_values {
    unsigned width;
    unsigned height;
    float page_zoom_factor;
    float device_scale_factor;
    int color_scheme;
    int media_type;
} margen_style_environment_values;

/*
 * Gives a document without a host (every document the domtree crate creates) the viewport size, page zoom, device scale
 * factor, colour scheme and media type in `environment`, replacing an earlier one: viewport-percentage units, the viewport
 * and display media features, `color-scheme` and `light-dark()`, border snapping and `@media print` measure it, and styles
 * computed so far are resolved again on their next read. Returns 1, or 0 when `document_node` is not a document, the
 * document has a host, or the environment is not valid (a zoom or scale factor that is not above zero).
 */
int margen_style_set_environment(margen_dom_node* document_node, const margen_style_environment_values* environment);

/*
 * Reads the environment margen_style_set_environment() gave the document. Returns 1, or 0 when `document_node` is not a
 * document, the document has a host, or it was never given an environment.
 */
int margen_style_environment(margen_dom_node* document_node, margen_style_environment_values* environment);

/*
 * The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
 * longhand, a shorthand, or a custom property (`--name`). Returns a UTF-8 string (free it with margen_style_string_free()), or
 * null when the node is not a connected element (status 1) or the property name is unknown (status 2).
 */
char* margen_style_computed_value(margen_dom_node* node, const char* name, size_t name_length, size_t* out_length, int* status);

/*
 * The CSSOM edits that change style: inserting and deleting rules, changing a rule's or an element's declarations, and
 * disabling a sheet. `owner_node` is the `<style>` element that owns the sheet (or, for the declaration functions with a
 * negative `rule_index`, the element whose `style` is meant). Every function returns 0 on success, the code of the
 * DOMException the CSSOM throws (12 SyntaxError, 1 IndexSizeError, 3 HierarchyRequestError...), or -1 when the node is
 * not a `<style>` element or the rule is not a style rule.
 */

/* CSSStyleSheet.cssRules.length. */
int margen_style_sheet_rule_count(margen_dom_node* owner_node, unsigned* count);

/* CSSStyleSheet.insertRule(rule, index); `*inserted` is the index the rule took. */
int margen_style_sheet_insert_rule(margen_dom_node* owner_node, const char* rule, size_t rule_length, unsigned index, unsigned* inserted);

/* CSSStyleSheet.deleteRule(index). */
int margen_style_sheet_delete_rule(margen_dom_node* owner_node, unsigned index);

/* CSSStyleSheet.disabled. */
int margen_style_sheet_disabled(margen_dom_node* owner_node, int* disabled);

/* Sets CSSStyleSheet.disabled. */
int margen_style_sheet_set_disabled(margen_dom_node* owner_node, int disabled);

/*
 * CSSStyleDeclaration.setProperty(name, value, priority) on the declarations of rule `rule_index` of the owner's sheet, or
 * on `element.style` when `rule_index` is negative. `priority` is "important" or empty.
 */
int margen_style_declaration_set_property(margen_dom_node* owner_node, int rule_index, const char* name, size_t name_length, const char* value, size_t value_length, const char* priority, size_t priority_length);

/* CSSStyleDeclaration.removeProperty(name). */
int margen_style_declaration_remove_property(margen_dom_node* owner_node, int rule_index, const char* name, size_t name_length);

/*
 * CSSStyleDeclaration.getPropertyValue(name): a UTF-8 string (free it with margen_style_string_free()), or null with
 * `*status` set as above.
 */
char* margen_style_declaration_property(margen_dom_node* owner_node, int rule_index, const char* name, size_t name_length, size_t* out_length, int* status);

/*
 * Frees a string returned by a margen_style_* function. The strings are allocated here, so they are freed here.
 */
void margen_style_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_CSSSTYLE_H */
