// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// Version 1 ABI. These are native handles, never addresses of C++ WebCore types.
// G3/G4 own DOM/style handles. The N1 adapter retains their native owners.
typedef struct MargenDOMDocument MargenDOMDocument;
typedef struct MargenDOMNode MargenDOMNode;
typedef struct MargenComputedStyle MargenComputedStyle;
typedef struct MargenRenderTree MargenRenderTree;
typedef uint64_t MargenRendererID; // nonzero, tree-scoped, never reused in a tree

typedef enum MargenRenderStatus {
    MARGEN_RENDER_OK = 0,
    MARGEN_RENDER_INVALID_ARGUMENT = 1,
    MARGEN_RENDER_INVALID_HANDLE = 2,
    MARGEN_RENDER_MISSING_LAYOUT = 3,
    MARGEN_RENDER_MISSING_PAINT = 4,
    MARGEN_RENDER_NEEDS_LAYOUT = 5,
    MARGEN_RENDER_BUSY = 6,
    MARGEN_RENDER_BUFFER_TOO_SMALL = 7,
    MARGEN_RENDER_UNSUPPORTED_ABI = 8,
    MARGEN_RENDER_OUT_OF_MEMORY = 9
} MargenRenderStatus;

// LayoutUnit raw fixed point, 1/64 CSS px. No float round trip in adapters.
typedef struct MargenLayoutRect { int32_t x, y, width, height; } MargenLayoutRect;
typedef struct MargenRenderTreeInputs {
    uint32_t abi_version; // must be 1
    uint32_t struct_size; // sizeof(MargenRenderTreeInputs)
    MargenDOMDocument* document;
    MargenComputedStyle* root_style;
} MargenRenderTreeInputs;
typedef struct MargenRendererInputs {
    MargenDOMNode* node; // nullable only for an anonymous renderer
    MargenComputedStyle* style;
    MargenRendererID parent; // 0 selects root
    MargenRendererID before; // 0 appends; otherwise must be a child of parent
} MargenRendererInputs;
typedef enum MargenGeometryState { MARGEN_GEOMETRY_NEEDS_LAYOUT = 0, MARGEN_GEOMETRY_CURRENT = 1 } MargenGeometryState;
typedef struct MargenRendererFacts {
    MargenRendererID renderer, parent, first_child, next_sibling;
    uint32_t renderer_kind; // G3 ElementRendererKind's stable native mapping
    uint32_t geometry_state;
    uint64_t geometry_version;
    MargenLayoutRect border_box;
} MargenRendererFacts;

// Success owns one context reference; failure leaves *out null. Same-thread
// access only. Inputs are retained; caller may release its handles after return.
MargenRenderStatus margen_render_tree_create(const MargenRenderTreeInputs*, MargenRenderTree** out);
void margen_render_tree_retain(MargenRenderTree*);
void margen_render_tree_release(MargenRenderTree*);
MargenRenderStatus margen_render_tree_create_renderer(MargenRenderTree*, const MargenRendererInputs*, MargenRendererID* out);
MargenRenderStatus margen_render_tree_update_style(MargenRenderTree*, MargenRendererID, MargenComputedStyle*);
MargenRenderStatus margen_render_tree_remove_renderer(MargenRenderTree*, MargenRendererID);
// Tree topology is inspectable with stale geometry. border_box is valid only
// for CURRENT. Geometry-only reads return NEEDS_LAYOUT while stale.
MargenRenderStatus margen_render_tree_inspect(const MargenRenderTree*, MargenRendererID, MargenRendererFacts* out);
MargenRenderStatus margen_render_tree_read_geometry(const MargenRenderTree*, MargenRendererID, MargenLayoutRect* out, uint64_t* version);
// Returns explicit capability failure until boxlayout is attached. No Page or
// painting is implicitly created. N1 implements only the dispatch, never layout.
MargenRenderStatus margen_render_tree_layout(MargenRenderTree*);
#ifdef __cplusplus
}
#endif
