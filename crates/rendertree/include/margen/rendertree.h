/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/rendertree.h: the C functions of the rendertree crate, in two parts: the render tree of a document
 * (margen_render_*, at the end) and the stage contract.
 *
 * The stage contract is WebCore's (rendering/stage/RenderStageServices), with small probe clients so the
 * native code can be driven and observed without a document, a renderer, a layout engine or a painter
 * (shim/rendertree_ffi.cpp).
 *
 * RenderStageServices is the per-tree switchboard between the render tree and the stages that work on it
 * (layout, paint, compositing, invalidation, control metrics). The render tree installs one client per stage,
 * binds its renderers, and asks before each stage runs whether that stage is present, busy or detached. A
 * renderer or document here is an opaque token whose address stands in for the object.
 *
 * Statuses and kinds cross as the uint8_t values of RenderStageStatus and RenderStageKind. Every function
 * runs on the engine thread, and also holds one recursive lock, so callers on threads of their own are safe.
 *
 * This is the one declaration of each function. The C++ that defines them includes this header, so the
 * compiler checks every definition against it, and the crate's Rust declarations are generated from it
 * (margen_build::Ffi). Plain C11; it also compiles as C++.
 */
#ifndef MARGEN_RENDERTREE_H
#define MARGEN_RENDERTREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <margen/domtree.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Handles =============================================================================================== */

/*
 * Opaque handles to engine objects. The engine C++ that implements these functions gives each handle its
 * engine type before including this header (and defines MARGEN_RENDERTREE_HANDLE_TYPES), so the compiler checks the
 * definitions with the real types.
 */
#ifndef MARGEN_RENDERTREE_HANDLE_TYPES
typedef struct margen_stage_services margen_stage_services;
typedef struct margen_stage_weak_services margen_stage_weak_services;
typedef struct margen_stage_family_handle margen_stage_family_handle;
typedef struct margen_stage_execution margen_stage_execution;
typedef struct margen_stage_tree_scope margen_stage_tree_scope;
typedef struct margen_stage_binding margen_stage_binding;
#endif

/* The opaque identities of a renderer and a document: only their addresses matter. */
typedef struct margen_stage_renderer margen_stage_renderer;
typedef struct margen_stage_document margen_stage_document;

/* Probes that record what the stage code does to them (see their functions below). */
typedef struct margen_stage_lifecycle_probe margen_stage_lifecycle_probe;
typedef struct margen_stage_attachment_probe margen_stage_attachment_probe;

/*
 * A stage client implemented by the caller. `run` is called for the stage's main operation where the contract has
 * one that needs no engine type (today: RenderLayoutClient::layout); `will_detach_renderer` for every
 * willDetachRenderer callback; `destroy` once, when the native client is destroyed, so the caller can free
 * `context`. Any of them may be null.
 */
typedef struct margen_stage_client_callbacks {
    void* context;
    void (*run)(void* context, margen_stage_renderer* renderer);
    void (*will_detach_renderer)(void* context, margen_stage_renderer* renderer);
    void (*destroy)(void* context);
} margen_stage_client_callbacks;

/* An integrated installer: called for each new integrated tree, with that tree's services and document. */
typedef void (*margen_stage_installer)(void* context, margen_stage_services* services, margen_stage_document* document);

/* Events recorded by an attachment probe, in order. */
#define MARGEN_STAGE_EVENT_WILL_DETACH_UNBOUND 1 /* willDetach, after the renderer's lookup was removed */
#define MARGEN_STAGE_EVENT_DESTROYED 2           /* the attachment was destroyed */
#define MARGEN_STAGE_EVENT_WILL_DETACH_BOUND 3   /* willDetach, while the renderer still resolved to its services */

/* ==== Functions ============================================================================================= */

margen_stage_renderer* margen_stage_renderer_create(void);

/*
 * Destroying a renderer unbinds it first, as RenderObject's destruction path does: it leaves an integrated tree (which may shut
 * that tree down) and detaches from whichever services still resolve it, so no registry keeps a dangling address.
 */
void margen_stage_renderer_release(margen_stage_renderer* token);

margen_stage_document* margen_stage_document_create(void);

/*
 * A document must outlive every tree that names it (the native contract: scopes and integrated trees keep no reference).
 */
void margen_stage_document_release(margen_stage_document* token);

/*
 * Returns a new context holding one reference.
 */
margen_stage_services* margen_stage_services_create(void);

void margen_stage_services_retain(margen_stage_services* services);

void margen_stage_services_release(margen_stage_services* services);

bool margen_stage_is_active(const margen_stage_services* services);

void margen_stage_shutdown(margen_stage_services* services);

margen_stage_services* margen_stage_lookup_document(margen_stage_document* token);

margen_stage_services* margen_stage_lookup_renderer(margen_stage_renderer* token);

margen_stage_weak_services* margen_stage_weak_create(margen_stage_services* services);

bool margen_stage_weak_is_alive(const margen_stage_weak_services* weak);

void margen_stage_weak_release(margen_stage_weak_services* weak);

uint8_t margen_stage_install_layout(margen_stage_services* services, const margen_stage_client_callbacks* callbacks);

uint8_t margen_stage_install_paint(margen_stage_services* services, const margen_stage_client_callbacks* callbacks);

uint8_t margen_stage_install_compositing(margen_stage_services* services, const margen_stage_client_callbacks* callbacks);

uint8_t margen_stage_install_invalidation(margen_stage_services* services, const margen_stage_client_callbacks* callbacks);

uint8_t margen_stage_install_control_metrics(margen_stage_services* services, const margen_stage_client_callbacks* callbacks);

uint8_t margen_stage_detach_service(margen_stage_services* services, uint8_t kind);

uint8_t margen_stage_require(const margen_stage_services* services, uint8_t kind);

bool margen_stage_was_detached(const margen_stage_services* services, uint8_t kind);

/*
 * Calls the installed layout client's layout() on `renderer`, the way the render tree runs layout. Getting the client marks the
 * layout service used. Returns MissingLayout (or Detached) when there is no client to call.
 */
uint8_t margen_stage_run_layout(margen_stage_services* services, margen_stage_renderer* token);

uint8_t margen_stage_attach_renderer(margen_stage_services* services, margen_stage_renderer* token);

/*
 * Aborts (RELEASE_ASSERT) while a stage of this context is executing.
 */
void margen_stage_detach_renderer(margen_stage_services* services, margen_stage_renderer* token);

/*
 * Attaches a new probe attachment, recording into `probe`, to a renderer bound to `services`.
 */
uint8_t margen_stage_attach_layout(margen_stage_services* services, margen_stage_renderer* token, margen_stage_attachment_probe* probe);

/*
 * Reads the renderer's layout attachment. Returns false when it has none.
 */
bool margen_stage_layout_attachment(const margen_stage_services* services, margen_stage_renderer* token, uint64_t* published_geometry_version, bool* needs_layout);

/*
 * Aborts (RELEASE_ASSERT) while a stage of this context is executing.
 */
void margen_stage_detach_layout(margen_stage_services* services, margen_stage_renderer* token);

margen_stage_attachment_probe* margen_stage_attachment_probe_create(uint64_t published_geometry_version, bool needs_layout);

void margen_stage_attachment_probe_release(margen_stage_attachment_probe* probe);

/*
 * Copies up to `capacity` events into `out` and returns how many were recorded in total.
 */
size_t margen_stage_attachment_probe_events(const margen_stage_attachment_probe* probe, uint8_t* out, size_t capacity);

/*
 * True while the most recent attachment made from this probe is alive (its WeakPtr is not cleared).
 */
bool margen_stage_attachment_probe_is_alive(const margen_stage_attachment_probe* probe);

/*
 * Installs a fresh counting Probe as ProbeFamily, optionally gated on a stage kind (`gated`, `kind`).
 */
uint8_t margen_stage_install_probe_family(margen_stage_services* services, bool gated, uint8_t kind);

/*
 * Looks up the ProbeFamily slot and returns a cached handle to it (valid even before the family is installed).
 */
margen_stage_family_handle* margen_stage_probe_family(margen_stage_services* services);

void margen_stage_family_handle_release(margen_stage_family_handle* handle);

/*
 * The handle's operator bool: whether its family is usable now. For a capability-gated family this marks that capability used,
 * as every native use of the handle does.
 */
bool margen_stage_family_handle_is_usable(const margen_stage_family_handle* handle);

/*
 * Calls visit(renderer) on the family through the handle. Returns false (and leaves *count alone) when the handle is unusable.
 */
bool margen_stage_family_handle_visit(const margen_stage_family_handle* handle, margen_stage_renderer* token, uint32_t* count);

margen_stage_lifecycle_probe* margen_stage_lifecycle_probe_create(void);

void margen_stage_lifecycle_probe_release(margen_stage_lifecycle_probe* probe);

uint32_t margen_stage_lifecycle_probe_detaches(const margen_stage_lifecycle_probe* probe);

uint8_t margen_stage_install_lifecycle_family(margen_stage_services* services, margen_stage_lifecycle_probe* probe, bool gated, uint8_t kind);

/*
 * A RenderStageExecutionScope on the heap: begins executing `kind` now, ends when released (only if it began).
 */
margen_stage_execution* margen_stage_execution_begin(margen_stage_services* services, uint8_t kind);

uint8_t margen_stage_execution_status(const margen_stage_execution* scope);

bool margen_stage_is_executing(const margen_stage_services* services);

void margen_stage_execution_end(margen_stage_execution* scope);

/*
 * A RenderTreeStageScope: binds `document` to `services` until released, then shuts `services` down. Returns null instead of
 * asserting when the native preconditions do not hold (services inactive, or the document already bound).
 */
margen_stage_tree_scope* margen_stage_tree_scope_begin(margen_stage_document* token, margen_stage_services* services);

void margen_stage_tree_scope_end(margen_stage_tree_scope* scope);

/*
 * A RenderStageRendererBinding: binds `renderer` to `services` until released. Returns null instead of asserting when the native
 * precondition does not hold (services inactive, or the renderer already bound).
 */
margen_stage_binding* margen_stage_binding_begin(margen_stage_services* services, margen_stage_renderer* token);

void margen_stage_binding_end(margen_stage_binding* binding);

/*
 * Sets (or, with a null callback, clears) the installer run for every new integrated tree. The native code has no way to
 * unregister an installer, so the first non-null call registers a forwarding installer for the rest of the process: after it,
 * attachIntegratedRenderStageServices creates integrated trees even while the callback is cleared.
 */
void margen_stage_set_integrated_installer(margen_stage_installer callback, void* context);

/*
 * Returns a new context, with one reference, after running the registered installers on it.
 */
margen_stage_services* margen_stage_create_integrated(margen_stage_document* token);

/*
 * The render tree's creation hook: binds the renderer to its document's integrated tree, creating that tree on first use. A
 * no-op while no installer is registered.
 */
void margen_stage_attach_integrated(margen_stage_document* document, margen_stage_renderer* renderer);

/*
 * The render tree's destruction hook: unbinds the renderer; the last renderer of an integrated tree shuts it down.
 */
void margen_stage_detach_integrated(margen_stage_renderer* renderer);

/* ==== The render tree of a document ========================================================================= */

/*
 * The renderers of a document: the tree the engine makes from the DOM and its computed style, before layout. A document
 * has one tree at a time. The tree describes the document as it was when it was built or last updated, except that a node
 * removed from the document takes its renderers with it at once.
 *
 * Documents and nodes are the handles of margen/domtree.h; the document's style comes from the cssstyle crate. Every
 * function runs on the engine thread, after margen_render_tree_register_layer().
 */
#ifndef MARGEN_RENDER_TREE_HANDLE_TYPES
typedef struct margen_render_tree margen_render_tree;
/* A renderer in a tree. The handle is the caller's; the renderer is the tree's, and may go before the handle does. */
typedef struct margen_render_object margen_render_object;
/* The view of a document that no window shows (see margen_render_frame_view_attach). */
typedef struct margen_render_frame_view margen_render_frame_view;
#endif

/*
 * What a renderer is, by the box it makes. An SVG shape has one kind here, whichever of the engine's two SVG renderers
 * draws it.
 */
enum margen_render_kind {
    MARGEN_RENDER_KIND_BLOCK_FLOW = 1,
    MARGEN_RENDER_KIND_BUTTON = 2,
    MARGEN_RENDER_KIND_COMBINE_TEXT = 3,
    MARGEN_RENDER_KIND_COUNTER = 4,
    MARGEN_RENDER_KIND_DEPRECATED_FLEXIBLE_BOX = 5,
    MARGEN_RENDER_KIND_DETAILS_MARKER = 6,
    MARGEN_RENDER_KIND_EMBEDDED_OBJECT = 7,
    MARGEN_RENDER_KIND_FILE_UPLOAD_CONTROL = 8,
    MARGEN_RENDER_KIND_FLEXIBLE_BOX = 9,
    MARGEN_RENDER_KIND_FRAME = 10,
    MARGEN_RENDER_KIND_FRAME_SET = 11,
    MARGEN_RENDER_KIND_GRID = 12,
    MARGEN_RENDER_KIND_CANVAS = 13,
    MARGEN_RENDER_KIND_IFRAME = 14,
    MARGEN_RENDER_KIND_IMAGE = 15,
    MARGEN_RENDER_KIND_INLINE = 16,
    MARGEN_RENDER_KIND_LINE_BREAK = 17,
    MARGEN_RENDER_KIND_LIST_BOX = 18,
    MARGEN_RENDER_KIND_LIST_ITEM = 19,
    MARGEN_RENDER_KIND_LIST_MARKER = 20,
    MARGEN_RENDER_KIND_MENU_LIST = 21,
    MARGEN_RENDER_KIND_METER = 22,
    MARGEN_RENDER_KIND_MULTI_COLUMN_FLOW = 23,
    MARGEN_RENDER_KIND_MULTI_COLUMN_SET = 24,
    MARGEN_RENDER_KIND_MULTI_COLUMN_SPANNER_PLACEHOLDER = 25,
    MARGEN_RENDER_KIND_PROGRESS = 26,
    MARGEN_RENDER_KIND_QUOTE = 27,
    MARGEN_RENDER_KIND_REPLICA = 28,
    MARGEN_RENDER_KIND_SCROLLBAR_PART = 29,
    MARGEN_RENDER_KIND_SEARCH_FIELD = 30,
    MARGEN_RENDER_KIND_SLIDER = 31,
    MARGEN_RENDER_KIND_SLIDER_CONTAINER = 32,
    MARGEN_RENDER_KIND_TABLE = 33,
    MARGEN_RENDER_KIND_TABLE_CAPTION = 34,
    MARGEN_RENDER_KIND_TABLE_CELL = 35,
    MARGEN_RENDER_KIND_TABLE_COL = 36,
    MARGEN_RENDER_KIND_TABLE_ROW = 37,
    MARGEN_RENDER_KIND_TABLE_SECTION = 38,
    MARGEN_RENDER_KIND_TEXT = 39,
    MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_BLOCK = 40,
    MARGEN_RENDER_KIND_TEXT_CONTROL_INNER_CONTAINER = 41,
    MARGEN_RENDER_KIND_TEXT_CONTROL_MULTI_LINE = 42,
    MARGEN_RENDER_KIND_TEXT_CONTROL_SINGLE_LINE = 43,
    MARGEN_RENDER_KIND_TEXT_FRAGMENT = 44,
    MARGEN_RENDER_KIND_VIEW = 45,
    MARGEN_RENDER_KIND_VIEW_TRANSITION_CAPTURE = 46,
    MARGEN_RENDER_KIND_SVG_ELLIPSE = 47,
    MARGEN_RENDER_KIND_SVG_FOREIGN_OBJECT = 48,
    MARGEN_RENDER_KIND_SVG_GRADIENT_STOP = 49,
    MARGEN_RENDER_KIND_SVG_HIDDEN_CONTAINER = 50,
    MARGEN_RENDER_KIND_SVG_IMAGE = 51,
    MARGEN_RENDER_KIND_SVG_INLINE = 52,
    MARGEN_RENDER_KIND_SVG_INLINE_TEXT = 53,
    MARGEN_RENDER_KIND_SVG_PATH = 54,
    MARGEN_RENDER_KIND_SVG_RECT = 55,
    MARGEN_RENDER_KIND_SVG_RESOURCE_CLIPPER = 56,
    MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER = 57,
    MARGEN_RENDER_KIND_SVG_RESOURCE_FILTER_PRIMITIVE = 58,
    MARGEN_RENDER_KIND_SVG_RESOURCE_LINEAR_GRADIENT = 59,
    MARGEN_RENDER_KIND_SVG_RESOURCE_MARKER = 60,
    MARGEN_RENDER_KIND_SVG_RESOURCE_MASKER = 61,
    MARGEN_RENDER_KIND_SVG_RESOURCE_PATTERN = 62,
    MARGEN_RENDER_KIND_SVG_RESOURCE_RADIAL_GRADIENT = 63,
    MARGEN_RENDER_KIND_SVG_ROOT = 64,
    MARGEN_RENDER_KIND_SVG_TSPAN = 65,
    MARGEN_RENDER_KIND_SVG_TEXT = 66,
    MARGEN_RENDER_KIND_SVG_TEXT_PATH = 67,
    MARGEN_RENDER_KIND_SVG_TRANSFORMABLE_CONTAINER = 68,
    MARGEN_RENDER_KIND_SVG_VIEWPORT_CONTAINER = 69,
};

/*
 * Registers the render layer with the DOM, which then removes the renderers of the nodes it removes. Called once, after
 * the style layer is registered and before any other function here.
 */
void margen_render_tree_register_layer(void);

/*
 * Builds the render tree of a document. Returns the tree, which the caller frees with margen_render_tree_free(), or null
 * with `status` set: 1 when the node is not a document, 2 when the document has no viewport (margen_cssstyle_set_environment),
 * 3 when it has a render tree already.
 */
margen_render_tree* margen_render_tree_build(margen_dom_node* document, int* status);

/* Brings the tree up to date with the document and its style. */
void margen_render_tree_update(margen_render_tree* tree);

/* Destroys the tree with all its renderers. Handles to them stay valid, and answer that the renderer is gone. */
void margen_render_tree_free(margen_render_tree* tree);

/* The root of the tree: the renderer of the document, as large as the viewport. */
margen_render_object* margen_render_tree_root(margen_render_tree* tree);

/* The renderer of a node, or null when it has none in this tree. */
margen_render_object* margen_render_tree_renderer_of(margen_render_tree* tree, margen_dom_node* node);

/*
 * For a program that keeps the render tree of a document itself, as the style composer (the stylecompose crate) does,
 * instead of asking for one with margen_render_tree_build(). Every tree reads its viewport and page state from a frame
 * view; a browser's comes with the window. This gives a document without a window one: as large as the document's
 * viewport, never scrolled and never painted.
 *
 * Returns the view, or null with `status` set as margen_render_tree_build() sets it. The program builds the document's
 * tree, and must have destroyed it before it takes the view away with margen_render_frame_view_detach().
 */
margen_render_frame_view* margen_render_frame_view_attach(margen_dom_node* document, int* status);

/* Takes the document's viewport size again, after the document was given another viewport. */
void margen_render_frame_view_update_size(margen_render_frame_view* view);

/* Takes the view away from its document and frees it. */
void margen_render_frame_view_detach(margen_render_frame_view* view);

/* The renderer of a node in the render tree its document has, whoever built it; null when it has none. */
margen_render_object* margen_render_object_of(margen_dom_node* node);

/* Frees a handle. The renderer is not affected. */
void margen_render_object_free(margen_render_object* object);

/* Whether the renderer still exists. Every function below answers zero or null once it does not. */
bool margen_render_object_exists(margen_render_object* object);

/* Whether two handles are of the same renderer. */
bool margen_render_object_same(margen_render_object* a, margen_render_object* b);

/* A margen_render_kind, or 0. */
uint32_t margen_render_object_kind(margen_render_object* object);

/*
 * The node the renderer is made for (one reference, which the caller takes over): of a ::before or ::after box, the
 * element the pseudo-element belongs to. Null for an anonymous renderer.
 */
margen_dom_node* margen_render_object_node(margen_render_object* object);

/* The pseudo-element the renderer is a box of, such as "::before" (a static string), or null. */
const char* margen_render_object_pseudo_element(margen_render_object* object);

/* Whether the renderer has no node or pseudo-element: a box the engine adds to keep the tree well formed. */
bool margen_render_object_is_anonymous(margen_render_object* object);

/* Whether the renderer takes part in its parent as inline content. */
bool margen_render_object_is_inline(margen_render_object* object);

margen_render_object* margen_render_object_parent(margen_render_object* object);
margen_render_object* margen_render_object_first_child(margen_render_object* object);
margen_render_object* margen_render_object_next_sibling(margen_render_object* object);

/*
 * The text a text renderer shows, after text-transform, as UTF-8 (free it with margen_render_string_free()); null when the
 * renderer is not one of text.
 */
char* margen_render_object_text(margen_render_object* object, size_t* out_length);

/*
 * The computed value of a CSS property in the renderer's style, serialized as getComputedStyle() does (free it with
 * margen_render_string_free()), or in the style it has in the first line of its block. A text renderer has the style of its
 * parent. Null when the renderer is gone (status 1) or no property has this name (status 2).
 */
char* margen_render_object_style_value(margen_render_object* object, const char* name, size_t name_length, bool first_line, size_t* out_length, int* status);

void margen_render_string_free(char* string);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_RENDERTREE_H */
