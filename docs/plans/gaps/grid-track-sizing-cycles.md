# Grid: sizes that depend on each other across the two axes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-track-sizing-cycles`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/grid-track-sizing-cycles.txt](tests/grid-track-sizing-cycles.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 5 days |
| How sure the cause is | checked (the test, its reference and the engine code were read) |

### Cause

A width that depends on a height that depends on the same width: nested subgrids with aspect-ratio items, grids with vertical text, a subgrid in a scroll container. Each needs one more, or one differently ordered, sizing pass.

### Brief

Nine tests with several cycles. What was found by tracing the track sizes, and by rendering the same pages with `display: grid` and `display: block`:

| Tests | What happens |
|---|---|
| `row-auto-placed-subgrid-standalone-columns-005`, `-006` | The leaf has `aspect-ratio: 1` and sits three subgrids deep. Its width is measured while row 2 already has its 100px minimum, so it stretches to 92px there, and the ratio brings 92px back as its contribution to every row. The first row becomes 100px; its minimum height gives 72px. The contribution of an item to a row must not see the size of another row. |
| `column-auto-placed-subgrid-standalone-rows-004`, `-005` | The same nesting with a vertical subgrid in the middle: the lanes container gives the subgrids no height from the leaf, so the leaf overflows them. The same page with normal grids is right, so the height is lost in the placement of `GridMasonryLayout`. |
| `row-subgrid-with-scrollbar-001` | A stretched item needs a vertical scroll bar only until the horizontal one has made the rows shorter, but the vertical one stays. A normal grid with `overflow: auto` in a row of fixed height does the same, a block does not. |
| `column-subgrid-orthogonal-writing-mode-001`, `-002` | The text of a vertical subgrid (`A B`) does not wrap; the references force the line break with `<br>`. Our normal grid gives the same unwrapped line for the same markup, so the available size of the vertical text is the question, not grid lanes. |
| `grid-with-orthogonal-child-within-flexbox` | The grid is 100px high and its item is vertical text. The minimum content width is computed with an unlimited height, so the text does not wrap: 50px instead of 100px. Before the columns are sized, the rows have to be estimated from the definite height of the grid ([grid sizing algorithm](https://drafts.csswg.org/css-grid-2/#algo-grid-sizing), step 1). |
| `firefox-bug-1881495` | Not a grid problem: an inline box with a right margin of -1px at the end of a line. The same content in a block breaks the same way, so the cause is in inline layout. |

Start with `grid-with-orthogonal-child-within-flexbox`: it is the only one in plain grid layout and the specification says what to do.

### Done when

- every test of [tests/grid-track-sizing-cycles.txt](tests/grid-track-sizing-cycles.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/`
- `webkit/Source/WebCore/rendering/Grid*`
