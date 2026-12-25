# Absolute positioning in an inline box that is split over lines

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-inline-containing-block`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 11 (11 WPT reftests); none left in [tests/css-position-inline-containing-block.txt](tests/css-position-inline-containing-block.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Result | Done. 10 of 10 pass (`gap-layout-f`, 2026-12-23), and the one added later (`gap-css-f`, 2026-12-24). |

### Cause

The containing block of an absolutely positioned box in a relatively positioned inline goes from the start of its first line box to the end of its last one. WebKit uses the box around all lines, so the edges are wrong when the inline is split over lines, in right-to-left text, or over columns.

`css/filter-effects/filtered-inline-is-container-with-block-content.html` (added by `gap-paint-2`, 2026-12-24) has another cause in the same code. A filter makes an inline element the containing block of the positioned boxes in it, but `offsetForInFlowPositionedInline()`, which moves such a box to the first line of the inline, is only called for an inline with `position: relative` (`RenderBox::offsetFromContainer()`, `RenderBox::computeVisibleRectsInContainer()`, `RenderLayoutState`, `RenderLayer::updateLayerPosition()`). So the box was placed from the top of the block around it. Since 2026-12-24 (`gap-css-f`) all four places ask whether the inline is the containing block, and not whether it is positioned.

### Brief

1. Compute the start and end edges from the first and the last box of the inline, in the code of `PositionedLayoutConstraints` that handles a `RenderInline` container; a negative size is 0.
2. The tests with columns also need the position of each edge in its column.

### What was done

`originOfInlineContainingBlock()` and `lineStartOfInlineContainingBlock()` in `RenderInline.cpp` give the start edge from the first line box of the inline and the end edge from the last one, each in its own column. `PositionedLayoutConstraints` uses them, and a negative size is 0. An inline that is on one line has the same containing block as before.

### Done when

- every test of [tests/css-position-inline-containing-block.txt](tests/css-position-inline-containing-block.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/RenderInline.*`
