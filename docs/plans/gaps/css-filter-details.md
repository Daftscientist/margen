# Filters: empty and invalid primitives, feImage, and filters from another file

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-filter-details`. Group 202, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 44 (44 WPT reftests); the list is [tests/css-filter-details.txt](tests/css-filter-details.txt) |
| First goal (stage) | paint |
| Crates | `paintlist`, `pixpaint`, `svgdom` |
| Effort estimate | 5 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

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
