# overflow-clip-margin and overflow: clip in painting

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-overflow-clip-painting`. Group 193, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 32 (32 WPT reftests) when it was opened; 2 left in [tests/css-overflow-clip-painting.txt](tests/css-overflow-clip-painting.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `rendertree`, `cssparse` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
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

### Result (`gap-paint-2`, 2026-12-24)

25 of 32 pass with the package's changes outside its paths, 3 without them.

Checked causes, and what was done:

- **The clip was made at the padding box**, whatever box `overflow-clip-margin` named. `RenderBox::overflowClipShape()` now computes the edge once, on each side, with corners that grow as those of a shadow do. Painting, clip rectangles and visual overflow use it, for blocks, `<svg>` elements and columns.
- **A box that clips one axis only** had rounded corners. It has none now.
- **An inline element with a layer** cut off what overflows from the inline blocks in it.

What is left:

| Test | Cause |
|---|---|
| `overflow-clip-margin-010.html` | 2 pixels, at most 4 of 255: smoothing at the corner |
| `overflow-clip-margin-border-radius.html` | 8 pixels, at most 8 of 255: a clip is smoothed a little differently from a filled shape, which the reference has |
| `overflow-img.html`, `-border-radius`, `-object-position`, `-svg` | `overflow: visible` on images is not built: moved to group 240 ([replaced elements](css-overflow-replaced.md)) |
| `overflow-img-scroll-non-replaced.html` | The `alt` text of an image is not laid out as text: moved to group 240 |
