# Filters inside SVG: backdrops, a hidden root element, and calc() in the filter region

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-svg-css-filters`. Group 241, opened 2026-12-24 by the package `gap-paint-2`.

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests); the list is [tests/svg-css-filters.txt](tests/svg-css-filters.txt) |
| First goal (stage) | paint |
| Crates | `svgdom`, `rendertree`, `paintcompose` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 202 ([filters](css-filter-details.md)), 203 ([backdrop-filter](css-backdrop-filter.md)) |

### Cause

Three causes, one test each.

- **A backdrop filter on an element inside `<svg>`** (`backdrop-filter-svg-foreignObject.html`). The backdrop is drawn where a layer begins, and the default SVG engine makes no layers for the elements inside `<svg>`.
- **A hidden `<svg>` with a filtered shape** (`svg-visibility-hidden-element-with-filter-002.html`). The filter makes a picture of its own, so the shape has to be painted although it is hidden. Margen paints a hidden shape with a filter. Here the `<svg>` is hidden as well and has a layer, and a layer without visible content is skipped before its shapes are asked.
- **`calc()` in the attributes of `<filter>`** (`filter-region-calc-001.html`: `width="calc(25% + 0.25px)"`). `SVGLengthValue` reads a number with a unit and has a "FIXME: Add support for calculated lengths". This is true of every length attribute of SVG, not only of filters.

### Brief

1. For `calc()`: keep the parsed value in `SVGLengthValue` and resolve it in `SVGLengthContext`, for all length attributes at once.
2. For the hidden root: let the layer of an `<svg>` count as visible when something inside it has a filter.
3. For the backdrop: draw it from `SVGRenderingContext`, where the filter functions of SVG elements are applied, with `GraphicsContext::captureBackdrop()`.

### Done when

- every test of [tests/svg-css-filters.txt](tests/svg-css-filters.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/svgdom/native/Source/WebCore/svg/SVGLengthValue.*`, `SVGLengthContext.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderLayer.cpp`
- `crates/paintcompose/native/Source/WebCore/paint/g5/svg-geo/`
- tests next to the code you change, and this brief if the cause turns out to be different
