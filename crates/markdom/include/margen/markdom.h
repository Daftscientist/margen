/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/markdom.h: the C functions of the . crate.
 *
 * WebKit's HTML and XML tree builders over the DOM tree (shim/markdom_ffi.cpp): whole HTML documents,
 * innerHTML fragments, and XML and XHTML documents. Nodes are domtree's handles (margen/domtree.h).
 *
 * Functions that can fail return 0 on success, -1 when the node is not of the right kind, or a DOMException
 * code as domtree's functions do. margen_mark_register_layer() runs once, on the engine thread, before any
 * other function here.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_MARKDOM_H
#define MARGEN_MARKDOM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/* Opaque handles. The C++ that implements these functions defines the structs. */
typedef struct margen_mark_xml_document margen_mark_xml_document;

/* ==== Functions ============================================================================================= */

/*
 * Registers this crate's markup layer with the DOM layer registry: the tree builders reach the DOM through it
 * (Document::setMarkupUnsafe, Element::setInnerHTML and the document parsers ask DOMLayerRegistry::markup(), whose null
 * layer parses nothing). Called once, by the Rust side's MARKUP_LAYER initializer on the engine thread, before any
 * other function here (the integrated engine registers the same layer in registerEngineDOMLayers()).
 */
void margen_mark_register_layer(void);

/*
 * Parses a complete HTML document into `node` (a Document): the tree builder runs the insertion modes from "initial" on.
 */
int margen_mark_parse_html_document(margen_dom_node* node, const char* markup, size_t length);

/*
 * The name of the encoding `label` stands for (UTF-8, windows-1252, Shift_JIS, ...), as ASCII that lives as long as the
 * process, or null when no encoding has that label. The label is compared as the Encoding Standard says: letter case and
 * white space around it do not matter.
 */
const char* margen_mark_encoding_name(const char* label, size_t length);

/*
 * As margen_mark_parse_html_document, for a document in bytes. A byte order mark decides the encoding; without one it is
 * the one `label` stands for. The document remembers the encoding (Document.characterSet). `encoding`, when it is not
 * null, gets the name of the encoding that was used, which lives as long as the process.
 */
int margen_mark_parse_html_bytes(margen_dom_node* node, const uint8_t* bytes, size_t length, const char* label, size_t label_length, const char** encoding);

int margen_mark_set_inner_html(margen_dom_node* node, const char* markup, size_t length);

margen_mark_xml_document* margen_mark_new_xml_document(const char* url, size_t length, int xhtml);

void margen_mark_release_xml_document(margen_mark_xml_document* owner);

margen_dom_node* margen_mark_xml_document_node(margen_mark_xml_document* owner);

int margen_mark_parse_xml_document(margen_mark_xml_document* owner, const char* markup, size_t length);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_MARKDOM_H */
