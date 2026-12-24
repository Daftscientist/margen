# backdrop-filter is not painted

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-backdrop-filter`. Group 203, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 41 (41 WPT reftests) when it was opened; 3 left in [tests/css-backdrop-filter.txt](tests/css-backdrop-filter.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `pixpaint` |
| Effort estimate | 5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Only the layer compositor draws a backdrop filter (`RenderLayerBacking.cpp`), and Margen paints without one. No code of the painters reads the property, so the element is drawn as if it were not there.

Examples: `css/filter-effects/backdrop-filter-3d-transform-perspective.html`, `css/filter-effects/backdrop-filter-over-earlier-backdrop-filter.html`.

### Brief

1. When a layer has a backdrop filter, copy what its backdrop root has painted so far, filter it, and draw it clipped to the border box before the layer.
2. Find the backdrop root as the specification lists it: opacity, filters, masks, clips and blending.

### Done when

- every test of [tests/css-backdrop-filter.txt](tests/css-backdrop-filter.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/rendering/`
- `crates/pixpaint/native/Source/WebCore/platform/graphics/filters/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-paint-2`, 2026-12-24)

38 of 41 pass with the package's changes outside its paths, 37 without them.

The cause was right. The painter copies what is behind the element, filters it and draws it below the element; a display list records two drawing calls for that ([DECISIONS.md](../../DECISIONS.md), "`backdrop-filter` without a compositor"). It works in the pixel painter and in the display list.

`backdrop-filter-reference-filter.html` was not in this group, because it passed while nothing was drawn. It fails now and is in the list ([KI-30](../../KNOWN-ISSUES.md)).

What is left:

| Test | Cause |
|---|---|
| `backdrop-filter-blur-large-value.html` | A blur of a very large radius gives 126 or 127 where the reference has 128: rounding to 8 bits in each pass. At most 2 of 255 |
| `backdrop-filter-in-transform-clip-surface.html` | 46 pixels along an edge differ by 1 of 255 |
| `backdrop-filter-reference-filter.html` | The page works in linear RGB and its reference in sRGB |
| `backdrop-filter-svg-foreignObject.html` | The default SVG engine has no layers for the elements inside `<svg>`: moved to group 241 ([filters in SVG](svg-css-filters.md)) |
