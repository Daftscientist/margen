# 3D transforms: perspective, preserve-3d, depth order and hidden back faces

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-3d-rendering-contexts`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 82 (82 WPT reftests); the list is [tests/paint-3d-rendering-contexts.txt](tests/paint-3d-rendering-contexts.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `paintlist`, `pixpaint` |
| Effort estimate | 4 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 80 of 82 pass with the package's changes outside its paths, 77 without them. |

### Cause

WebKit draws 3D scenes in its compositor, which the engine does not have, and its software painter flattens every transform to a 2D one: no perspective, no shared space, no depth order, and back faces that stay visible. The backgrounds of transformed root elements were also transformed.

### Brief

The layers of a 3D rendering context are painted as planes. `RenderLayerPaint.cpp` collects them, `DepthSortedPlanes.h` cuts planes that cross and sorts the pieces from back to front, and each piece is drawn through `GraphicsContext::concatProjection`, a full 4x4 matrix.

What remains:

| Tests | Cause |
|---|---|
| `preserve3d-and-filter-with-perspective`, `ttwf-css-3d-polygon-cycle` | Antialiased edges: 22 pixels, and the seams between the pieces of planes that were cut. |

Three tests of `backface-visibility: hidden` on a child of a `preserve-3d` element need the setting `CSS3DTransformBackfaceVisibilityInteroperabilityEnabled` in `webkit/Source/Margen/Engine.cpp`.

### Done when

- every test of [tests/paint-3d-rendering-contexts.txt](tests/paint-3d-rendering-contexts.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/paint/g5/h/`
