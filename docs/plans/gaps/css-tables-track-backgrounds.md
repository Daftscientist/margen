# Tables: background images of rows and columns behind cells that span

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-tables-track-backgrounds`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/css-tables-track-backgrounds.txt](tests/css-tables-track-backgrounds.txt) |
| First goal (stage) | paint |
| Crates | `boxpaint` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The background of a row or a column is painted cell by cell (`RenderTableCell::paintBackgroundsBehindCell`), clipped to the area of each cell. A cell that spans gets only the background of the row and the column where it starts, positioned as if that track were as large as the cell.

### Brief

1. For a spanning cell, paint the part of each row and column that it covers, with the background positioned from the track itself.

### Done when

- every test of [tests/css-tables-track-backgrounds.txt](tests/css-tables-track-backgrounds.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/paint/g5/t/RenderTableSectionPaint.cpp`, `RenderTableCellPaint.cpp`, `RenderTableRowPaint.cpp`
