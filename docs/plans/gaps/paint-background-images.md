# Backgrounds: sizes of images without a ratio, the canvas background, fixed and local attachment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-background-images`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 36 (36 WPT reftests); the list is [tests/paint-background-images.txt](tests/paint-background-images.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `rendertree` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 29 of 36 pass. |

### Cause

The size of an image that has only a width, only a height or an extreme ratio was computed with a made-up ratio, tiles could become smaller than a pixel, and the background that the root element gives to the canvas started at the canvas and not at the element.

### Brief

The sizing follows CSS Backgrounds 3, 3.9 now, and the image of a canvas background is placed from the root element. A fixed background inside a transformed element scrolls with it, and a local background follows rounded corners.

What remains:

| Tests | Cause | Owner |
|---|---|---|
| `background-size-contain`, `background-repeat-round` | The colours at the edges of scaled bitmap tiles. | `pixpaint` |
| `background-size-cover-svg-view` | The `<view>` element's `viewBox` does not give the image its ratio. | `svgdom` |
| `background-attachment-local-hidden` | Antialiasing where the background meets a translucent border: 484 pixels. | `paintcompose` |
| `table-cell-background-local-002`, `-003` | The scrolled background of a table cell is drawn at the wrong place (not looked at further). | `paintcompose` or `rendertree` |
| `transform-fixed-bg-008` (tentative) | `will-change: transform` alone does not make a fixed background scroll. | `paintcompose` |

### Done when

- every test of [tests/paint-background-images.txt](tests/paint-background-images.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/rendering/`
