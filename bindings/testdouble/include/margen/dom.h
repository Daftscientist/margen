/*
 * TEST DOUBLE. Not shipped.
 *
 * A small hand-written subset of the header that margen-bindgen generates for the `dom` group
 * (docs/BINDINGS.md, sections 2 to 13). It has the same shape as the real header, for the handful of interfaces the
 * language packages are tested with: EventTarget, Node, Element, Document, Event, EventListener and DOMTokenList.
 * margen_testdouble.c implements it in a few hundred lines of plain C; it does not parse or render anything.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#ifndef MARGEN_DOM_H
#define MARGEN_DOM_H

#include "runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Handle types (section 2). Every handle of one object holds the same address (section 12). ---- */

typedef struct margen_event_target margen_event_target;
typedef struct margen_node margen_node;
typedef struct margen_element margen_element;
typedef struct margen_document margen_document;
typedef struct margen_event margen_event;
typedef struct margen_event_listener margen_event_listener;
typedef struct margen_dom_token_list margen_dom_token_list;

/* retain adds a reference and returns its argument; release drops one. Any ancestor's function works. */
MARGEN_API margen_event_target* margen_event_target_retain(margen_event_target* self);
MARGEN_API void margen_event_target_release(margen_event_target* self);
MARGEN_API margen_node* margen_node_retain(margen_node* self);
MARGEN_API void margen_node_release(margen_node* self);
MARGEN_API margen_element* margen_element_retain(margen_element* self);
MARGEN_API void margen_element_release(margen_element* self);
MARGEN_API margen_document* margen_document_retain(margen_document* self);
MARGEN_API void margen_document_release(margen_document* self);
MARGEN_API margen_event* margen_event_retain(margen_event* self);
MARGEN_API void margen_event_release(margen_event* self);
MARGEN_API margen_event_listener* margen_event_listener_retain(margen_event_listener* self);
MARGEN_API void margen_event_listener_release(margen_event_listener* self);
MARGEN_API margen_dom_token_list* margen_dom_token_list_retain(margen_dom_token_list* self);
MARGEN_API void margen_dom_token_list_release(margen_dom_token_list* self);

/* ---- Upcasts are free and change no reference counts (section 12). ---- */

static inline margen_event_target* margen_node_as_event_target(margen_node* h) { return (margen_event_target*)h; }
static inline margen_node* margen_element_as_node(margen_element* h) { return (margen_node*)h; }
static inline margen_event_target* margen_element_as_event_target(margen_element* h) { return (margen_event_target*)h; }
static inline margen_node* margen_document_as_node(margen_document* h) { return (margen_node*)h; }
static inline margen_event_target* margen_document_as_event_target(margen_document* h) { return (margen_event_target*)h; }

/* ---- Downcasts take the root interface and return the same object as a more derived interface, or NULL. ---- */

MARGEN_API margen_node* margen_node_downcast(margen_event_target* object);
MARGEN_API margen_element* margen_element_downcast(margen_event_target* object);
MARGEN_API margen_document* margen_document_downcast(margen_event_target* object);

/* ---- Dictionaries (section 5) ---- */

/* The members, their order and their types are the engine's (crates/domtree/webapi/margen/dom.h): bindings/layout/check.py
   fails when a struct here differs in size or offsets. */
typedef struct margen_abort_signal margen_abort_signal;

typedef struct margen_event_init {
    size_t struct_size;   /* sizeof(margen_event_init) */
    bool bubbles;         /* default: false */
    bool cancelable;      /* default: false */
    bool composed;        /* default: false */
    bool trusted;         /* default: false */
} margen_event_init;
MARGEN_API void margen_event_init_default(margen_event_init* out);

typedef struct margen_add_event_listener_options {
    size_t struct_size;   /* sizeof(margen_add_event_listener_options) */
    bool capture;         /* default: false */
    bool has_passive;     /* passive: no default */
    bool passive;
    bool once;            /* default: false */
    margen_abort_signal* signal; /* absent unless set */
    bool webkit_trusted_only; /* default: false */
} margen_add_event_listener_options;
MARGEN_API void margen_add_event_listener_options_default(margen_add_event_listener_options* out);

/* WebKit's ElementCreationOptions has no member the engine reads, so the struct is only its size. */
typedef struct margen_element_creation_options {
    size_t struct_size;   /* sizeof(margen_element_creation_options) */
} margen_element_creation_options;
MARGEN_API void margen_element_creation_options_default(margen_element_creation_options* out);

/* ---- Unions (section 7) ---- */

typedef enum margen_add_event_listener_options_or_bool_tag {
    MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS = 0,
    MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_BOOL = 1,
} margen_add_event_listener_options_or_bool_tag;

typedef struct margen_add_event_listener_options_or_bool {
    margen_add_event_listener_options_or_bool_tag tag;
    union {
        const margen_add_event_listener_options* add_event_listener_options;
        bool bool_value;
    } value;
} margen_add_event_listener_options_or_bool;

typedef enum margen_string_or_element_creation_options_tag {
    MARGEN_STRING_OR_ELEMENT_CREATION_OPTIONS_STRING = 0,
    MARGEN_STRING_OR_ELEMENT_CREATION_OPTIONS_ELEMENT_CREATION_OPTIONS = 1,
} margen_string_or_element_creation_options_tag;

typedef struct margen_string_or_element_creation_options {
    margen_string_or_element_creation_options_tag tag;
    union {
        margen_str string;
        const margen_element_creation_options* element_creation_options;
    } value;
} margen_string_or_element_creation_options;

/* ---- Callback interface (section 8) ---- */

typedef void (*margen_event_listener_handle_event_fn)(void* user_data, margen_event* event);
MARGEN_API margen_event_listener* margen_event_listener_new(margen_event_listener_handle_event_fn handle_event,
                                                            void* user_data,
                                                            void (*free_user_data)(void* user_data));

/* ---- EventTarget ---- */

MARGEN_API margen_status margen_event_target_add_event_listener(margen_event_target* self, margen_str type,
                                                                margen_event_listener* listener,
                                                                const margen_add_event_listener_options_or_bool* options);
MARGEN_API margen_status margen_event_target_dispatch_event(margen_event_target* self, margen_event* event, bool* result);

/* ---- Event ---- */

MARGEN_API margen_status margen_event_new(margen_str type, const margen_event_init* init, margen_event** result);
MARGEN_API margen_string margen_event_type(margen_event* self);
MARGEN_API bool margen_event_bubbles(margen_event* self);
MARGEN_API margen_event_target* margen_event_current_target(margen_event* self);   /* nullable, new reference */

/* ---- Node ---- */

MARGEN_API margen_string margen_node_node_name(margen_node* self);
MARGEN_API margen_node* margen_node_first_child(margen_node* self);                 /* nullable, new reference */
MARGEN_API margen_status margen_node_append_child(margen_node* self, margen_node* node, margen_node** result);
MARGEN_API margen_status margen_node_has_child_nodes(margen_node* self, bool* result);

/* ---- Document ---- */

/* `document` is the document the constructor runs in ([CallWith=CurrentDocument]). The engine needs one; the test
 * double accepts NULL, so that a language without a Window can make its first document. */
MARGEN_API margen_status margen_document_new(margen_document* document, margen_document** result);
MARGEN_API margen_status margen_document_create_element(margen_document* self, margen_str local_name,
                                                        const margen_string_or_element_creation_options* options,
                                                        margen_element** result);

/* ---- Element ---- */

MARGEN_API margen_string margen_element_tag_name(margen_element* self);
MARGEN_API margen_string margen_element_id(margen_element* self);
MARGEN_API margen_status margen_element_set_id(margen_element* self, margen_str value);
MARGEN_API margen_status margen_element_get_attribute(margen_element* self, margen_str name, margen_string* result);
MARGEN_API margen_status margen_element_set_attribute(margen_element* self, margen_str name, margen_str value);
MARGEN_API margen_dom_token_list* margen_element_class_list(margen_element* self);

/* ---- DOMTokenList ---- */

MARGEN_API uint32_t margen_dom_token_list_length(margen_dom_token_list* self);
MARGEN_API margen_string margen_dom_token_list_value(margen_dom_token_list* self);
MARGEN_API margen_status margen_dom_token_list_add(margen_dom_token_list* self, margen_str_slice tokens);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_DOM_H */
