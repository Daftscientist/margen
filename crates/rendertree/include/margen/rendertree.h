/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (c) 2026 Margen contributors
 *
 * margen/rendertree.h: the C functions of the . crate.
 *
 * WebCore's render stage contract (rendering/stage/RenderStageServices), with small probe clients so the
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

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_RENDERTREE_H */
