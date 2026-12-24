# Filters: empty and invalid primitives, feImage, and filters from another file

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-filter-details`. Group 202, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 44 (44 WPT reftests) when it was opened; 4 left in [tests/css-filter-details.txt](tests/css-filter-details.txt) |
| First goal (stage) | paint |
| Crates | `paintlist`, `pixpaint`, `svgdom` |
| Effort estimate | 5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Many small causes. An empty element with a filter paints nothing, though the filter makes content; a primitive with an invalid value should give transparent black and turns the whole filter off; a filter in another file or a `data:` address is not loaded; `feImage` uses the wrong size.

Two tests are about something else: a filtered element with a `perspective` of its own, whose child is turned in space (`filter-in-3d-transformed-ancestor-child-crossing-eye-plane.html` and `…-near-eye-plane.html`). They passed while nothing was drawn in perspective ([KI-16](../../KNOWN-ISSUES.md)). Not confirmed: `RenderLayer::setupFilters()` sizes the filter's picture with the flat bounds of the layer, and the child in perspective is much larger. That code is in `crates/paintcompose`.

Examples: `css/filter-effects/blur-text.html`, `css/filter-effects/filter-region-calc-001.html`.

### Brief

1. Sort the tests by cause; the four above cover about half.
2. Fix the four, then list what is left.

### Done when

- every test of [tests/css-filter-details.txt](tests/css-filter-details.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/paintlist/native/Source/WebCore/platform/graphics/filters/`
- `crates/svgdom/native/Source/WebCore/svg/`
- `crates/paintcompose/native/Source/WebCore/paint/g5/h/RenderLayerPaint.cpp` (filters around a perspective)
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-paint-2`, 2026-12-24)

37 of 44 pass with the package's changes outside its paths, 5 without them.

The four causes were right, and there were more. What was done:

- **An element without a size** paints its filter.
- **Invalid values** give transparent black, as the specification says, and not an element without its filter. A divisor of 0 in `<feConvolveMatrix>` is the default divisor ([KI-32](../../KNOWN-ISSUES.md)).
- **Filters in another file or a `data:` address** are loaded and found, also for HTML elements.
- **`feImage`** draws an SVG image at the size it is shown, and a fragment of another file.
- **The user space of an HTML element** begins at its border box, and `em` lengths use its font size.
- **Filter functions on elements inside `<svg>`** are applied, and an SVG shape that is hidden still paints what its filter makes.
- **The two tests with a `perspective`**: the picture of the filter was 9,105 by 17,614 pixels and was never made smaller. The filter region is now limited before the picture is made.

What is left:

| Test | Cause |
|---|---|
| `filter-function/filter-function-006.html` | `border-image` asks a `filter()` image for its natural size, and the filter runs at that size, not at the size it is drawn in |
| `filter-function/filter-function-008.html` | A small filtered image is enlarged smoothly. The reference has a hard edge |
| `root-element-with-opacity-filter-001.html` | One pixel differs by 1 of 255 |
| `filtered-inline-is-container-with-block-content.html` | The picture is filtered right. A positioned box in an inline element with a filter is placed from the block around the inline and not from the inline itself: moved to group 122 ([inline containing blocks](css-position-inline-containing-block.md)) |
| `filter-region-calc-001.html`, `svg-visibility-hidden-element-with-filter-002.html` | Moved to group 241 ([filters in SVG](svg-css-filters.md)) |
| `filtered-inline-applies-to-float.html` | Moved to group 242 ([a filter on an inline element with a float](css-filter-inline-floats.md)) |
| `svg/filters/feConvolveMatrix-zero-divisor.svg` (LayoutTest) | It contradicts the specification and a web-platform-test ([KI-32](../../KNOWN-ISSUES.md)) |
