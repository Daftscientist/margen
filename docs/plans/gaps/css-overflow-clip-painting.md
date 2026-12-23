# overflow-clip-margin and overflow: clip in painting

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-overflow-clip-painting`. Group 193, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 32 (32 WPT reftests); the list is [tests/css-overflow-clip-painting.txt](tests/css-overflow-clip-painting.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `rendertree`, `cssparse` |
| Effort estimate | 3 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 91 in the [conformance gap list](../conformance-gaps.md) |

### Cause

`overflow-clip-margin` parses, and the clip of a box is made without it, or with the content edge and not the box the value names. Replaced elements and borders with a radius have the same problem.

Examples: `css/css-overflow/clip-008.html`, `css/css-overflow/overflow-clip-margin-mul-column-content-box.html`.

### Brief

1. Compute the clip edge from the named box and the length in one place, with the radius grown to match.
2. Use it for blocks, replaced elements, SVG and multi-column boxes.
3. Add it to the visual overflow, so that a layer outside the page is still painted.

### Done when

- every test of [tests/css-overflow-clip-painting.txt](tests/css-overflow-clip-painting.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderBox.cpp`
- `crates/paintcompose/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different
