# Intrinsic sizes: aspect ratios, min-content heights, and the ch and ic units

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-sizing-other`. Group 215, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 24 (24 WPT reftests); the list is [tests/css-sizing-other.txt](tests/css-sizing-other.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 112, 117 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Separate causes: `min-content` and `max-content` as a block size are computed with the wrong width; the aspect ratio of grid and flex items is ignored in some cases; `ch` uses another advance in upright vertical text; text fields have a fixed intrinsic width.

Examples: `css/css-sizing/aspect-ratio/flex-aspect-ratio-038.html`, `css/css-sizing/replaced-max-width-with-height-min-content.html`.

Found 2026-12-23 by the package `gap-text-fonts-g`: `grid-aspect-ratio-017`, `intrinsic-size-014` and `intrinsic-size-015` fail for one reason. `RenderBlock::computeIntrinsicLogicalWidthContributions` takes the width of the content for a box with `width: min-content` before it looks at the aspect ratio, so an empty box with a height and a ratio adds nothing to the width of its parent. The three passed until 2026-12-22.

### Brief

1. Sort the tests by cause; each is about four tests.

### Done when

- every test of [tests/css-sizing-other.txt](tests/css-sizing-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderBox.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
