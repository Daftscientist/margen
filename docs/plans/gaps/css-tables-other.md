# Tables: white space, collapsed tracks and overflow

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-tables-other`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 7 (7 WPT reftests); the list is [tests/css-tables-other.txt](tests/css-tables-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Four causes:

- `whitespace-001`, `anonymous-table-ws-001`: white space between two inline children of a table is dropped when the render tree is built. It must stay when both neighbours go in one anonymous cell.
- `visibility-collapse-border-spacing-001`, `-colspan-003`, `-rowspan-005`: a collapsed row or column keeps its border spacing, and a cell that spans it keeps its full width or is painted over the next row.
- `overflow-hidden-table`: `overflow: hidden` clips the caption with the table, where it applies to the grid only.
- `absolute-tables-011`: an absolutely positioned table with `left` and `right` keeps its shrink-to-fit width.

### Brief

1. White space first: `RenderTreeUpdater::textRendererIsNeeded` decides without looking at the next sibling.
2. Then the collapsed columns, in `RenderTable::layout` and the sections.

### Done when

- every test of [tests/css-tables-other.txt](tests/css-tables-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- the render tree updater in `crates/rendertree/`
- `crates/rendertree/native/Source/WebCore/rendering/RenderTable*`
- `webkit/Source/WebCore/layout/algorithms/g5/t/`
