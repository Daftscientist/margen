# A filter on an inline element, and the floats inside it

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-filter-inline-floats`. Group 242, opened 2026-12-24 by the package `gap-paint-2`.

| | |
|---|---|
| Tests in this group | 1 (1 WPT reftest); the list is [tests/css-filter-inline-floats.txt](tests/css-filter-inline-floats.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, rendered page and engine code read) |
| Related groups | 202 ([filters](css-filter-details.md)) |

### Cause

`css/filter-effects/filtered-inline-applies-to-float.html` has `filter: blur(2px)` on a `<span>` that holds a float. The float is a descendant of the span, so the filter applies to it. WebKit paints a float with the block that holds it, in the float phase of that block, and not with the layer of the inline element, so the float is drawn sharp. The same is true of `opacity`, `clip-path` and blending on an inline element with a float inside.

### Brief

1. When a block paints its floats, leave out those with an inline ancestor that has a layer of its own.
2. Paint them when that layer paints, between its background and its text.
3. Count them in the bounds of the layer (`RenderLayer::localBoundingBox()`), or the filter cuts them.

### Done when

- every test of [tests/css-filter-inline-floats.txt](tests/css-filter-inline-floats.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/paint/g5/`
- `crates/rendertree/native/Source/WebCore/rendering/RenderLayer.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
