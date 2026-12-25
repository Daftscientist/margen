# Columns: grid lanes that break between columns

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-grid-lanes`. Group 198, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 53 (53 WPT reftests) when it was opened; 40 left in [tests/css-break-grid-lanes.txt](tests/css-break-grid-lanes.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 6 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 94 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Grid lanes (masonry) place each item in one long column, and the result is cut at the column edges. The lanes should break in parallel.

Examples: `css/css-break/grid/grid-lanes/column-early-breaks-001.html`, `css/css-break/grid/grid-lanes/grid-lanes-container-fragmentation-003.html`.

`column-grid-lanes-oof-fragmentation-003.html` and `column-grid-lanes-oof-fragmentation-004.html` pass since 2026-12-23 (`gap-layout-f`) and left the list: an absolutely positioned child of a grid in columns is aligned in the grid before its column is chosen.

### Brief

1. Do it after the grid group: the code is shared.
2. Break each lane on its own, and continue it in the next column.

### Done when

- every test of [tests/css-break-grid-lanes.txt](tests/css-break-grid-lanes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result so far (`gap-decorations`, 2026-12-24)

13 of 53 pass. They pass because of the changes to grid and flex containers inside columns; the lanes themselves are cut as before.
