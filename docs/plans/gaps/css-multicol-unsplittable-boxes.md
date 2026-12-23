# Columns: a box that cannot be split goes past the end of the column

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-unsplittable-boxes`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 20 (20 WPT reftests); the list is [tests/css-multicol-unsplittable-boxes.txt](tests/css-multicol-unsplittable-boxes.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 8 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

WebKit lays the content of the columns out in one long flow and shows a piece of it in each column. A box that cannot be split (`contain: size`, a scroller, a line, `break-inside: avoid` content) and is taller than the column is cut at the end of the column and goes on in the next one. The specification lets it overflow the column in one piece, and what comes after it goes on in the next column. For floats there is a second cause: `RenderBlockFlow::adjustForUnsplittableChild` reports the height of a block that cannot be split to the balancing (`updateMinimumPageHeight`), and the path that places a float in columns does not, so the balanced columns are shorter than the float (`multicol-fill-balance-034` to `-036`), or they count margins of the float that end at a break (`-038`, `-039`).

### Brief

1. Do the floats first: they are about a day. Report the height of an unsplittable float where the float is placed in a paginated flow, and leave out its margin at a break.
2. For the other tests a column needs a painted height that is larger than the height that it takes from the flow. `RenderMultiColumnSet::fragmentedFlowPortionOverflowRect` clips at the column today. Give the set a list of boxes that go past the end of their column, and move the content after such a box to the next column.

### Done when

- every test of [tests/css-multicol-unsplittable-boxes.txt](tests/css-multicol-unsplittable-boxes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderMultiColumnSet.*`
- `webkit/Source/WebCore/layout/algorithms/g5/m/`
- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
