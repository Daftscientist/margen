# overflow: visible on images, and the text that stands in for an image

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-overflow-replaced`. Group 240, opened 2026-12-24 by the package `gap-paint-2`.

| | |
|---|---|
| Tests in this group | 5 (5 WPT reftests); the list is [tests/css-overflow-replaced.txt](tests/css-overflow-replaced.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout`, `paintcompose` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 193 ([overflow-clip-margin](css-overflow-clip-painting.md)) |

### Cause

**`overflow: visible` on a replaced element** (4 tests: `overflow-img*.html` without `-scroll-`). CSS Overflow 4 lets the picture of an `<img>`, with `object-fit` and `object-position`, show outside the content box, and makes `overflow: clip` with `overflow-clip-margin: content-box` the default for such elements in the browser's style sheet. WebKit has no such rule in `html.css`, and `RenderImage` always cuts the picture at the content box (`paintReplacedImplementation()`: `context.clip(contentBoxRect)`). The rule and the painting have to change together, or every image that is larger than its box would spill.

**The text that stands in for an image** (1 test: `overflow-img-scroll-non-replaced.html`). An `<img>` that shows its `alt` text is not a replaced element any more: the text is inline content, it wraps, and `overflow: scroll` gives the box scrollbars. WebKit draws the text on one line in the image's own box (`RenderImage::paintMissingImageState()`).

### Brief

1. Add the rule to `html.css` for `img`, `svg`, `video`, `canvas`, `iframe`, `object` and `embed`, and check what `getComputedStyle()` says in the web-platform-tests of CSS Overflow.
2. Let `RenderReplaced` take its clip from `RenderBox::overflowClipRect()`, which knows `overflow-clip-margin`, and add the picture to the visual overflow when it is not clipped.
3. The `alt` text needs a block box with a text child instead of `RenderImage`, as the specification of HTML describes. Do it last; it is a change of the render tree.

### Done when

- every test of [tests/css-overflow-replaced.txt](tests/css-overflow-replaced.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/html.css`
- `crates/rendertree/native/Source/WebCore/rendering/RenderReplaced.cpp`, `RenderImage.cpp`
- `crates/paintcompose/native/Source/WebCore/paint/g5/e/`
- tests next to the code you change, and this brief if the cause turns out to be different
