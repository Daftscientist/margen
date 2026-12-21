/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/webnames.h: the C functions of the . crate.
 *
 * WebKit's name tables: element and attribute names with their qualified names and namespaces, the tag ids
 * the HTML tree builder switches on, DOM event type names and the generic font family names
 * (shim/webnames_ffi.cpp).
 *
 * Strings returned as `char*` are UTF-8 with their length in `*length`; free them with
 * margen_names_string_free().
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_WEBNAMES_H
#define MARGEN_WEBNAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Build the tables, in the order the engine does at startup (ProcessWarming::initializeNames). Called once, by the
 * Rust side's NAME_TABLES initializer on the engine thread, which margen-wtf has made WebKit's main thread (the
 * namespace URI atoms assert it) and on which it has built the common atom strings.
 */
void margen_names_initialize(void);

/* Frees a string returned by a margen_names_* function. */
void margen_names_string_free(char* string);

/*
 * The element named `local` in namespace `ns` (a WebCore::Namespace value), as a NodeName; 0 (Unknown) when the
 * namespace has no such element. Only HTML, SVG and MathML have elements; matching is case-sensitive.
 */
uint16_t margen_names_find_element(uint8_t ns, const char* local, size_t length);

/*
 * The attribute named `local` in namespace `ns`, as a NodeName; 0 (Unknown) when there is none. HTML, SVG and
 * MathML attributes are in no namespace (Namespace::None); xlink:, xml: and xmlns attributes are in their own.
 */
uint16_t margen_names_find_attribute(uint8_t ns, const char* local, size_t length);

/*
 * The parts of a known element's or attribute's qualified name. `part`: 0 prefix, 1 local name, 2 namespace URI.
 * An absent prefix or namespace is returned as the empty string.
 */
char* margen_names_qualified_name_part(uint16_t node, uint32_t part, size_t* length);

/*
 * The namespace a known element or attribute is in.
 */
uint8_t margen_names_node_namespace(uint16_t node);

/*
 * The Namespace for a namespace URI; 1 (None) for the empty string, 0 (Unknown) for any other unknown URI.
 */
uint8_t margen_names_find_namespace(const char* uri, size_t length);

/*
 * The URI of a known namespace (HTML, MathML, SVG, XLink, XML or XMLNS), from the engine's own tables.
 */
char* margen_names_namespace_uri(uint8_t ns, size_t* length);

/*
 * The namespace-independent tag id (WebCore::TagName) the HTML tree builder switches on; 0 (Unknown) if none.
 */
uint16_t margen_names_find_tag(const char* local, size_t length);

char* margen_names_tag_string(uint16_t tag, size_t* length);

/*
 * The SVG spelling of a lowercased SVG tag ("foreignobject" -> "foreignObject"), as the tree builder adjusts tags
 * inside SVG content; any other tag unchanged. A switch over ids: safe on any thread.
 */
uint16_t margen_names_adjust_svg_tag(uint16_t tag);

/*
 * The EventType of a known event type name ("click"); 0 (custom) for a name the engine does not know.
 */
uint16_t margen_names_find_event_type(const char* name, size_t length);

char* margen_names_event_type_name(uint16_t type, size_t* length);

/*
 * Whether `name` is an event handler content attribute such as "onclick". Thread-safe in the engine.
 */
bool margen_names_is_event_handler_attribute(const char* name, size_t length);

/*
 * The generic font family names the engine maps CSS generic families to ("-webkit-serif", ...), in table order.
 */
size_t margen_names_font_family_count(void);

char* margen_names_font_family(size_t index, size_t* length);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_WEBNAMES_H */
