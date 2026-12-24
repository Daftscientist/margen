# Relative positioning of table rows with a percentage

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-relative-table-parts`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests); the list is [tests/css-position-relative-table-parts.txt](tests/css-position-relative-table-parts.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 1 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Result | Done. 3 of 3 pass (`gap-layout-f`, 2026-12-23). |

### Cause

A percentage in `top` or `bottom` of a relatively positioned box counts only when the height of the containing block is specified. For a table row, a row group or a cell, `RenderBoxModelObject::relativePositionOffset` resolves it against the height that the table gave them.

### Brief

1. Ask for the specified height of the parent when it is a part of a table, and treat the percentage as `auto` when there is none.

### What was done

A percentage in `top` or `bottom` of a cell, a row or a row group resolves against the height that its parent in the table specifies, and counts as `auto` when there is none.

### Done when

- every test of [tests/css-position-relative-table-parts.txt](tests/css-position-relative-table-parts.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- the implementation of `relativePositionOffset` in `webkit/Source/WebCore/layout/algorithms/g5/`
