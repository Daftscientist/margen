# Columns: grid containers that break between columns

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-grid`. Group 217, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 39 (39 WPT reftests) when it was opened; 33 left in [tests/css-break-grid.txt](tests/css-break-grid.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 7 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 103, 104 in the [conformance gap list](../conformance-gaps.md) |

### Cause

As for flex containers: the rows are sized for one long column and then cut. Rows do not move to the next column, and an item that is pushed down by a break does not make its row taller.

Examples: `css/css-break/grid/grid-container-fragmentation-010.html`, `css/css-break/grid/grid-item-fragmentation-046.html`.

`css/css-grid/alignment/grid-item-mixed-baseline-004.html` joined from group 110 on 2026-12-23: its items should break at the column with a first and a last baseline in each part, and are sliced. Chrome passes it.

`grid-item-oof-009.html` and `grid-item-oof-010.html` pass since 2026-12-23 (`gap-layout-f`) and left the list: an absolutely positioned child of a grid in columns is aligned in the grid before its column is chosen.

### Brief

1. Break between rows, and inside a row when its items may break.
2. Grow a row by the space its items lose at a break, and move the rows after it.
3. Read the break properties of the items for the rows they start and end in.

### Done when

- every test of [tests/css-break-grid.txt](tests/css-break-grid.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result so far (`gap-decorations`, 2026-12-24)

6 of 39 pass. A gap between rows now ends where the column does, the next row starts at the top of the next column, and forced breaks before and after items move the rows ([DECISIONS.md](../../DECISIONS.md)). Rows do not grow by the space a break leaves yet, and `break-inside` of items is not read.
