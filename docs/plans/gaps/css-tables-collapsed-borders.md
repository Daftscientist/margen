# Tables: collapsed borders of spanning cells and groups

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-tables-collapsed-borders`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/css-tables-collapsed-borders.txt](tests/css-tables-collapsed-borders.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Collapsed borders are computed per cell: each edge of a cell gets one border, chosen from the neighbour at its first row or column. A cell that spans has several neighbours at one edge, so part of the edge gets the wrong width or colour. A `rowspan` that goes past the last row also counts a row that is not there, and a missing cell at the end of a row does not get the border of the group (`rules-groups`).

### Brief

1. Compute the borders per grid edge (row line and column line), not per cell, in `RenderTableCell::computeCollapsed*Border`, and paint from that.

### Done when

- every test of [tests/css-tables-collapsed-borders.txt](tests/css-tables-collapsed-borders.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderTable*`
- `webkit/Source/WebCore/layout/algorithms/g5/t/`
- `webkit/Source/WebCore/paint/g5/t/`
