/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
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

/* A document that this handle does not keep alive. */
typedef struct margen_dom_weak_document margen_dom_weak_document;

/* The elements a selector matched. */
typedef struct margen_dom_node_list margen_dom_node_list;

/* The document laid out by a layout engine: the engine's own object, which only the engine looks into. */
typedef struct margen_dom_layout margen_dom_layout;

/* Where a layout engine writes why it cannot lay a document out (margen_dom_layout_error_set()). */
typedef struct margen_dom_layout_error margen_dom_layout_error;

/* Where a layout engine writes the rectangles of an element's boxes (margen_dom_client_rects_append()). */
typedef struct margen_dom_client_rects margen_dom_client_rects;

/* ==== Geometry ============================================================================================== */

/*
 * The geometry an element reports to script (CSSOM View): getBoundingClientRect() (x, y, width, height), offsetParent
 * (a node whose reference the reader of the struct takes over, or null), offset*, client* and scroll*.
 */
typedef struct margen_dom_element_geometry {
    float x;
    float y;
    float width;
    float height;
    margen_dom_node* offset_parent;
    int offset_left;
    int offset_top;
    int offset_width;
    int offset_height;
    int client_left;
    int client_top;
    int client_width;
    int client_height;
    int scroll_left;
    int scroll_top;
    int scroll_width;
    int scroll_height;
} margen_dom_element_geometry;

/*
 * A layout engine from a crate above, which answers an element's geometry for documents without a render tree. Every
 * function is called on the engine thread. The nodes given to element_geometry and client_rects are lent for the call.
 */
typedef struct margen_dom_layout_engine {
    /* Given to `layout` as it is. */
    void* context;
    /*
     * Lays the document out. The engine takes over the document handle (margen_dom_release_document). Returns null when it
     * cannot, after saying why with margen_dom_layout_error_set().
     */
    margen_dom_layout* (*layout)(void* context, margen_dom_document* document, margen_dom_layout_error* error);
    /* Fills in the geometry of an element: `out` starts as zeros, which is the answer for an element without a box. */
    void (*element_geometry)(margen_dom_layout* layout, margen_dom_node* element, margen_dom_element_geometry* out);
    /* Appends the rectangles of getClientRects(); none for an element without a box. */
    void (*client_rects)(margen_dom_layout* layout, margen_dom_node* element, margen_dom_client_rects* out);
    /* Frees a layout. */
    void (*release)(margen_dom_layout* layout);
} margen_dom_layout_engine;

/* Whether a document is laid out when script asks for geometry. */
typedef enum margen_dom_layout_mode {
    /* It is not: asking for geometry through the web API fails and says that the Layout engine is missing. */
    MARGEN_DOM_LAYOUT_OFF = 0,
    /*
     * It is, and the layout is kept until the document or its styles change. A kept layout holds references to the document
     * and its nodes, so whoever chooses this mode must end it, or the document is never freed.
     */
    MARGEN_DOM_LAYOUT_KEPT = 1,
    /* It is, for each call again. */
    MARGEN_DOM_LAYOUT_PER_CALL = 2
} margen_dom_layout_mode;

/* ==== Functions ============================================================================================= */

/*
 * The code the functions here return for a failure with the WebKit ExceptionCode `exception_code`, for the crates
 * built on the tree.
 */
int margen_dom_error_code(uint8_t exception_code);

margen_dom_document* margen_dom_document_new(const char* url, size_t url_length);

void margen_dom_release_document(margen_dom_document* document);

margen_dom_node* margen_dom_document_node(margen_dom_document* document);

/* A document handle for the document `node` belongs to (for a document node, itself), released like any other. */
margen_dom_document* margen_dom_document_of(margen_dom_node* node);

/* A handle that does not keep the document alive, released with margen_dom_release_weak_document(). */
margen_dom_weak_document* margen_dom_document_downgrade(margen_dom_document* document);

/* Whether the document still exists. It does as long as a handle to it, or to one of its nodes, is held. */
bool margen_dom_weak_document_is_alive(const margen_dom_weak_document* document);

void margen_dom_release_weak_document(margen_dom_weak_document* document);

void margen_dom_release(margen_dom_node* node);

/* Frees a string returned by a margen_dom_* function. */
void margen_dom_free_string(char* string);

/*
 * Creation: null on an invalid name. An element of the HTML namespace with that (lower-cased) local name, of the class the element factory
 * makes for it (a "p" is an HTMLParagraphElement).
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

/*
 * Every match under the node, in document order, as a list released with margen_dom_node_list_free(); null on an error
 * (*error is set to the exception code). margen_dom_node_list_item() returns a new owning handle, or null behind the end.
 */
margen_dom_node_list* margen_dom_query_selector_all(margen_dom_node* node, const char* selectors, size_t length, int* error);

size_t margen_dom_node_list_length(const margen_dom_node_list* list);

margen_dom_node* margen_dom_node_list_item(const margen_dom_node_list* list, size_t index);

void margen_dom_node_list_free(margen_dom_node_list* list);

int margen_dom_matches(margen_dom_node* node, const char* selectors, size_t length, int* error);

/*
 * Shadow trees: attaches a shadow root to the element (Element.attachShadow) and stores a new owning handle to it in
 * `shadow_root`. Returns 0 on success; the DOMException code when the element cannot have a shadow root or has one
 * already.
 */
int margen_dom_attach_shadow(margen_dom_node* element, bool open, margen_dom_node** shadow_root);

/*
 * The element's shadow root, open or closed, as a new owning handle; null when it has none, or only the engine's own (that
 * of a text control, for example).
 */
margen_dom_node* margen_dom_shadow_root(margen_dom_node* element);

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
 * Registers the process's layout engine (the struct is copied). The first one stays; registering again does nothing. A
 * render layer registered with the DOM comes before it.
 */
void margen_dom_register_layout_engine(const margen_dom_layout_engine* engine);

/* For a layout engine, inside `layout`: why the document cannot be laid out, in UTF-8. */
void margen_dom_layout_error_set(margen_dom_layout_error* error, const char* message, size_t length);

/* For a layout engine, inside `client_rects`: one more rectangle. */
void margen_dom_client_rects_append(margen_dom_client_rects* list, float x, float y, float width, float height);

/*
 * Turns layout on or off for a document (`document` is the document node). A document this was never called for is in no
 * window: its elements have no boxes, and every value is zero.
 */
void margen_dom_set_document_layout(margen_dom_node* document, margen_dom_layout_mode mode);

/*
 * The geometry of an element as script reads it, through the same members of the engine's Element. Returns 0 on success; 1
 * when the node is not an element; 2 when layout is off for its document; 3 when the document cannot be laid out, with the
 * reason in `detail` (UTF-8, free it with margen_dom_free_string()).
 */
int margen_dom_geometry(margen_dom_node* element, margen_dom_element_geometry* out, char** detail, size_t* detail_length);

/*
 * Installs the store behind the engine's Blob and File objects, which the values of a form with a file input hold. It keeps
 * their sizes and types, not their bytes: nothing outside a browser can load one. A host that keeps the bytes installs a
 * store of its own afterwards. The DOM's initializer calls this once.
 */
void margen_dom_install_blob_store(void);

/* How many blobs that store holds now. For tests that check that none is left behind. */
size_t margen_dom_blob_count(void);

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
