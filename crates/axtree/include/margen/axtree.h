/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/axtree.h: the C functions of the axtree crate: the accessibility tree of a document that no page shows. Build it,
 * walk it, and bring it up to date after the document changed.
 *
 * Documents and nodes are the handles of margen/domtree.h. A document needs a render tree first (margen/rendertree.h);
 * whoever made it brings it up to date, and margen_ax_tree_update() then follows. Every function runs on the engine
 * thread.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the compiler checks
 * every definition against it, and the crate's Rust declarations are generated from it (margen_build::Ffi). Plain C11;
 * it also compiles as C++.
 */
#ifndef MARGEN_AXTREE_H
#define MARGEN_AXTREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MARGEN_AXTREE_HANDLE_TYPES
typedef struct margen_ax_tree margen_ax_tree;
/* An object of a tree. The handle is the caller's; the object may leave the tree before the handle is freed. */
typedef struct margen_ax_object margen_ax_object;
#endif

/* What margen_ax_object_text() reads. */
enum margen_ax_text {
    /* The engine's name of the object's role, such as "Heading". Every object has one. */
    MARGEN_AX_TEXT_KIND = 1,
    /* The ARIA role, such as "heading". Empty for objects that ARIA has no role for. */
    MARGEN_AX_TEXT_ROLE = 2,
    /* What the object is called: its label, alternative text or content. */
    MARGEN_AX_TEXT_NAME = 3,
    /* What is said about it besides its name, such as a title. */
    MARGEN_AX_TEXT_DESCRIPTION = 4,
    /* Its value as text: what a field holds, the chosen option of a menu, the marker of a list item
       (empty while the document has no layout). */
    MARGEN_AX_TEXT_VALUE = 5,
    /* The text it shows: what a paragraph, a table cell or a field says, with that of everything inside it. */
    MARGEN_AX_TEXT_TEXT = 6,
};

/* The states of an object, as bits. */
enum margen_ax_state {
    /* Can be used: not disabled. */
    MARGEN_AX_STATE_ENABLED = 1u << 0,
    /* Reacts to the user. The same as Enabled today; AT-SPI has both. */
    MARGEN_AX_STATE_SENSITIVE = 1u << 1,
    /* Is not hidden by its style. */
    MARGEN_AX_STATE_VISIBLE = 1u << 2,
    /* Is visible and inside the viewport. Comes from layout: in a document without one it does not say that. */
    MARGEN_AX_STATE_SHOWING = 1u << 3,
    /* Is the current item of its set (aria-current), or the active option of its list. */
    MARGEN_AX_STATE_ACTIVE = 1u << 4,
    /* Can take the focus. */
    MARGEN_AX_STATE_FOCUSABLE = 1u << 5,
    /* Has the focus, itself or as the active descendant of what has it. */
    MARGEN_AX_STATE_FOCUSED = 1u << 6,
    /* Can be checked. */
    MARGEN_AX_STATE_CHECKABLE = 1u << 7,
    /* Its text can be edited. */
    MARGEN_AX_STATE_EDITABLE = 1u << 8,
    /* Has a value that cannot be changed. */
    MARGEN_AX_STATE_READ_ONLY = 1u << 9,
    /* Is checked. */
    MARGEN_AX_STATE_CHECKED = 1u << 10,
    /* Is a toggle button that is pressed. */
    MARGEN_AX_STATE_PRESSED = 1u << 11,
    /* Must be filled in. */
    MARGEN_AX_STATE_REQUIRED = 1u << 12,
    /* Is a text field of several lines. */
    MARGEN_AX_STATE_MULTI_LINE = 1u << 13,
    /* Is a text field of one line. */
    MARGEN_AX_STATE_SINGLE_LINE = 1u << 14,
    /* Its text can be selected with a caret. */
    MARGEN_AX_STATE_SELECTABLE_TEXT = 1u << 15,
    /* Can be selected. */
    MARGEN_AX_STATE_SELECTABLE = 1u << 16,
    /* Several of its items can be selected. */
    MARGEN_AX_STATE_MULTISELECTABLE = 1u << 17,
    /* Is selected. */
    MARGEN_AX_STATE_SELECTED = 1u << 18,
    /* Can be expanded and collapsed. */
    MARGEN_AX_STATE_EXPANDABLE = 1u << 19,
    /* Is expanded. */
    MARGEN_AX_STATE_EXPANDED = 1u << 20,
    /* Opens a menu or another popup. */
    MARGEN_AX_STATE_HAS_POPUP = 1u << 21,
    /* Is laid out horizontally. */
    MARGEN_AX_STATE_HORIZONTAL = 1u << 22,
    /* Is laid out vertically. */
    MARGEN_AX_STATE_VERTICAL = 1u << 23,
    /* Is neither checked nor unchecked, or has no known value. */
    MARGEN_AX_STATE_INDETERMINATE = 1u << 24,
    /* Is a modal dialog. */
    MARGEN_AX_STATE_MODAL = 1u << 25,
    /* Is being updated (aria-busy). */
    MARGEN_AX_STATE_BUSY = 1u << 26,
    /* Holds a value that is not valid. */
    MARGEN_AX_STATE_INVALID_ENTRY = 1u << 27,
    /* Suggests completions of what is typed. */
    MARGEN_AX_STATE_SUPPORTS_AUTOCOMPLETION = 1u << 28,
};

/*
 * Builds the accessibility tree of a document. Returns the tree, which the caller frees with margen_ax_tree_free(), or
 * null with `status` set: 1 when the node is not a document, 2 when the document has no render tree, 3 when a page shows
 * it (the page owns its tree), 4 when it has a tree already.
 */
margen_ax_tree* margen_ax_tree_build(margen_dom_node* document, int* status);

/* Brings the tree up to date with the document and its render tree. */
void margen_ax_tree_update(margen_ax_tree* tree);

/* Destroys the tree. Handles to its objects stay valid, and answer that the object is gone. */
void margen_ax_tree_free(margen_ax_tree* tree);

/* The object of the document, above all others. */
margen_ax_object* margen_ax_tree_root(margen_ax_tree* tree);

/* The object of a node, or null when the tree leaves the node out. */
margen_ax_object* margen_ax_tree_object_of(margen_ax_tree* tree, margen_dom_node* node);

/* Frees a handle. The object is not affected. */
void margen_ax_object_free(margen_ax_object* object);

/* Whether the object is still in its tree. Every function below answers zero, null or empty once it is not. */
bool margen_ax_object_exists(margen_ax_object* object);

/* Whether two handles are of the same object. */
bool margen_ax_object_same(margen_ax_object* a, margen_ax_object* b);

/* One of the texts of margen_ax_text, as UTF-8 (free it with margen_ax_string_free()). Never null. */
char* margen_ax_object_text(margen_ax_object* object, uint32_t which, size_t* out_length);

/* The states of the object: bits of margen_ax_state. */
uint32_t margen_ax_object_states(margen_ax_object* object);

/* The level of a heading, from 1; 0 when the object is not a heading. */
uint32_t margen_ax_object_heading_level(margen_ax_object* object);

/* The current, lowest and highest value of a slider, progress bar and the like. False when the object has no range. */
bool margen_ax_object_range(margen_ax_object* object, float* current, float* minimum, float* maximum);

/*
 * Where the object is, in CSS pixels from the top left of the document: x, y, width and height. Text that sticks out of the
 * object's box counts. False while the document has no layout.
 */
bool margen_ax_object_bounds(margen_ax_object* object, float out_rect[4]);

/* The node the object stands for (one reference, which the caller takes over), or null when it stands for none. */
margen_dom_node* margen_ax_object_node(margen_ax_object* object);

/* The parent in the tree, or null for the root. */
margen_ax_object* margen_ax_object_parent(margen_ax_object* object);

/*
 * The children in order. Returns an array of `out_count` handles, or null when there are none. The caller frees each handle
 * and then the array, with margen_ax_object_array_free().
 */
margen_ax_object** margen_ax_object_children(margen_ax_object* object, size_t* out_count);
void margen_ax_object_array_free(margen_ax_object** objects);

void margen_ax_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_AXTREE_H */
