# Columns: flex containers that break between columns

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-break-flex`. Group 183, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 140 (140 WPT reftests) when it was opened, and 6 from group 171; 131 left in [tests/css-break-flex.txt](tests/css-break-flex.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 10 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 103, 104 in the [conformance gap list](../conformance-gaps.md) |

### Cause

A flex container is laid out as if it had all the height it needs, and is then cut at the column edges. Items and lines are not moved to the next column, do not grow by the space a break leaves, and `break-before`, `break-after` and `break-inside` on them are not read.

Examples: `css/css-break/flexbox/flex-container-fragmentation-003.html`, `css/css-break/flexbox/multi-line-row-flex-fragmentation-052.html`.

### Brief

1. Break a row container between its lines and a column container between its items; items beside each other break in parallel.
2. Read the break properties of the items, and move what may not break.
3. Let an item grow by the space lost at a break, and shift the lines after it.

### Done when

- every test of [tests/css-break-flex.txt](tests/css-break-flex.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result so far (`gap-decorations`, 2026-12-24)

15 of 140 pass. A gap between lines, or between the items of a column container, now ends where the column does, and the next line or item starts at the top of the next column ([DECISIONS.md](../../DECISIONS.md)). Steps 1 to 3 of the brief are still open: nothing is moved because it may not break, and nothing grows.

6 tests of group 171, [gap decorations](css-gap-decorations.md), joined, because their cause is the same.
