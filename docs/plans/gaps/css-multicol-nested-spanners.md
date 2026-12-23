# Columns: spanners that move, overlap or leave a box with a height

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-nested-spanners`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 15 (15 WPT reftests); the list is [tests/css-multicol-nested-spanners.txt](tests/css-multicol-nested-spanners.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 7 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

WebKit takes a spanner out of its parent and lays it out between two sets of columns. The parent is not split there: its height, margins, opacity and forced breaks belong to the flow in the columns. So the content after a spanner does not count the height that the parent already used (`multicol-span-all-children-height-*`, `spanner-in-child-after-parallel-flow-004`), margins do not collapse through the parent (`multicol-span-all-margin-*`), a negative margin does not reach back over the spanner (`multicol-span-all-014`, `-015`), an opacity on the parent does not apply (`spanner-in-opacity`), and `break-before: column` on a spanner does nothing in enclosing columns (`spanner-fragmentation-009`, `-011`).

### Brief

1. Start with `break-before` and `break-after` on a spanner inside enclosing columns; it is the smallest part.
2. Give the flow a record of how much of the height of each parent was used before the spanner, and let the parent go on with the rest.
3. `spanner-in-opacity` needs the spanner painted in the layer of its original parent.

### Done when

- every test of [tests/css-multicol-nested-spanners.txt](tests/css-multicol-nested-spanners.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumn*`
- `crates/rendertree/native/Source/WebCore/rendering/updating/RenderTreeBuilderMultiColumn.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/m/`
- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
