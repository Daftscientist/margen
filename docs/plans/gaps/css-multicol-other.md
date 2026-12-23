# Multi-column: seven separate causes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 7 (7 WPT reftests); the list is [tests/css-multicol-other.txt](tests/css-multicol-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout`, `cssparse` |
| Effort estimate | 6 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Each test has its own cause:

- `column-pseudo-background-color`: the `::column` pseudo-element does not parse.
- `with-custom-layout-on-same-element`: needs the CSS Layout API, which needs a JavaScript engine. It should be left out of the totals.
- `multicol-width-005`: the max-content width of a container with `column-width` counts the width of a wide child; the specification does not.
- `orthogonal-writing-mode-shrink-to-fit`: the intrinsic width of a multi-column container does not have the width of a child with another writing direction, which is only known after its layout.
- `multicol-overflow-clip-auto-sized`: a scroller in a column that cannot be split and has padding is balanced without the padding.
- `fixed-in-multicol-with-transform-container`: the static position of a fixed box inside an absolutely positioned box does not go through the columns.
- `table/table-cell-multicol-nested-002`: a table cell gets the width of its columns before the enclosing columns are known, and does not split.

### Brief

1. Take the tests one at a time; none shares code with another.

### Done when

- every test of [tests/css-multicol-other.txt](tests/css-multicol-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumn*`
- `webkit/Source/WebCore/layout/algorithms/g5/m/`
- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
