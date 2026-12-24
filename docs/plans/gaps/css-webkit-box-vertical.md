# -webkit-box in a vertical writing mode

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-webkit-box-vertical`. Opened by the package `gap-layout-f` (2026-12-23) with tests of earlier groups that still fail for a cause of their own.

| | |
|---|---|
| Tests in this group | 1 (1 WPT reftest); the list is [tests/css-webkit-box-vertical.txt](tests/css-webkit-box-vertical.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (the test, its reference and the engine code were read, and the page was compared with Chrome) |

### Cause

`display: -webkit-box` has its own old layout in WebKit (`RenderDeprecatedFlexibleBox`), which knows only horizontal text. So `StyleAdjuster` sets the writing mode of such a box back to `horizontal-tb`, and the text of the test runs horizontally. Chrome lays most `-webkit-box` containers out as normal flex containers and passes.

### Brief

1. Lay a `-webkit-box` out with the flex layout unless it uses what only the old layout has (`-webkit-line-clamp`, and `-webkit-box-flex-group`). Chrome's rule for this is a good start.
2. Then leave the writing mode alone in `StyleAdjuster` for the boxes that go to the flex layout.

The old layout has many render tree dump tests; run them with each step.

### Done when

- every test of [tests/css-webkit-box-vertical.txt](tests/css-webkit-box-vertical.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/StyleAdjuster.cpp`
- the place that chooses the renderer for a `display` value (`RenderElement::createFor`)
