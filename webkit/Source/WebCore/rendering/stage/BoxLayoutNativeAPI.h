// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderTreeNativeAPI.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct MargenBoxLayout MargenBoxLayout;
typedef struct MargenBoxLayoutInputs {
    uint32_t abi_version;
    uint32_t struct_size;
    int32_t viewport_width, viewport_height; // raw LayoutUnit, nonnegative
    float device_scale_factor; // finite, positive
} MargenBoxLayoutInputs;
typedef struct MargenBoxLayoutRequest {
    MargenRendererID subtree; // 0 = full tree; preserve legacy subtree guards
    uint64_t input_generation; // style/resource/viewport generation
} MargenBoxLayoutRequest;
typedef struct MargenBoxLayoutResult {
    uint64_t geometry_version; // monotonic, published only on completed layout
    uint64_t input_generation;
    uint64_t fragment_count;
    MargenLayoutRect content_bounds;
} MargenBoxLayoutResult;
typedef struct MargenLayoutFragment {
    MargenRendererID renderer;
    uint64_t fragment_index;
    MargenLayoutRect border_box;
    int32_t baseline; // raw LayoutUnit in the renderer's writing mode
} MargenLayoutFragment;

// N2 owns implementation. Attach retains the tree until detach. Exactly one
// layout context per tree; a second attach or reentrant run returns BUSY.
// No tree reference cycle: tree stores only abstract attachments/weak context.
MargenRenderStatus margen_box_layout_attach(MargenRenderTree*, const MargenBoxLayoutInputs*, MargenBoxLayout** out);
MargenRenderStatus margen_box_layout_set_viewport(MargenBoxLayout*, const MargenBoxLayoutInputs*);
MargenRenderStatus margen_box_layout_run(MargenBoxLayout*, const MargenBoxLayoutRequest*, MargenBoxLayoutResult* out);
MargenRenderStatus margen_box_layout_read_result(const MargenBoxLayout*, MargenBoxLayoutResult* out);
// Query required capacity with fragments=null/capacity=0. required is always
// set; short capacity returns BUFFER_TOO_SMALL and writes no partial fragments.
// A stale/completed-version mismatch returns NEEDS_LAYOUT, never mixed versions.
MargenRenderStatus margen_box_layout_read_fragments(const MargenBoxLayout*, uint64_t geometry_version,
    MargenLayoutFragment* fragments, size_t capacity, size_t* required);
// Must not execute in a callback/run; returns BUSY there. Detach first removes
// lookup/cache keys, then destroys attachments while renderers still live,
// then releases service clients and finally its retained tree reference.
MargenRenderStatus margen_box_layout_detach(MargenBoxLayout*);
#ifdef __cplusplus
}
#endif
