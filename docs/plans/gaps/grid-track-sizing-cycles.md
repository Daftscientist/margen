# Grid: sizes that depend on each other across the two axes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-track-sizing-cycles`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests); the list is [tests/grid-track-sizing-cycles.txt](tests/grid-track-sizing-cycles.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 5 days |
| How sure the cause is | checked (the test, its reference and the engine code were read, and variants of the pages laid out) |
| Result | Partly done. 3 of 9 pass (`gap-layout-f`, 2026-12-23), 3 moved to [group 114](grid-tests-against-reference.md), 3 are left. |

### Cause

A width that depends on a height that depends on the same width: nested subgrids with aspect-ratio items, grids with vertical text, a subgrid in a scroll container. Each needs one more, or one differently ordered, sizing pass.

### Brief

Three tests are left. All of them have a leaf with `aspect-ratio: 1` three subgrids deep, in grid lanes containers that choose the tracks of the subgrids themselves:

| Tests | What happens |
|---|---|
| `row-auto-placed-subgrid-standalone-columns-005`, `-006` | The tests expect a first row of 72px: the 60px minimum height of the leaf and three borders. We get 108px. The leaf is measured while its subgrid is in a row that already has its 100px minimum, so it stretches to 96px there, and those 96px are then its contribution to the first row too. The contribution of an item to a row must not see the size of another row. Hiding the unfinished tracks from an auto-placed subgrid (`AllowUnfinishedTracks::No` in `copyUsedTrackSizesForSubgrid()`) was tried and changes nothing. |
| `column-auto-placed-subgrid-standalone-rows-004` | The subgrid in the middle has vertical text. The row of the leaf is sized while the column of the leaf has no width, so the ratio gives a height of 0. The column gets its 192px later, the leaf becomes 192px high, and the row stays 0. The page is right without the ratio, without `min-height: 0` on the leaf, and with `display: grid` on the outer subgrid, which sizes its rows again after its columns. `GridMasonryLayout::layoutItemInTracks()` lays the item out only once. |

### What was done

- `grid-with-orthogonal-child-within-flexbox`: a grid of definite height with vertical text computes its intrinsic widths a second time, with the height that the rows give the text.
- `row-subgrid-with-scrollbar-001`: a horizontal scroll bar takes its room from the rows of a stretched grid, and the scroll bar of a subgrid counts in the size of the tracks around it.
- `column-auto-placed-subgrid-standalone-rows-005`: an item in a subgrid that has no place yet counts the margin, border and padding at both edges of the subgrid.

Three tests are in [group 114](grid-tests-against-reference.md) now, which says what is wrong with their references: `firefox-bug-1881495` and `column-subgrid-orthogonal-writing-mode-001` and `-002`.

### Done when

- every test of [tests/grid-track-sizing-cycles.txt](tests/grid-track-sizing-cycles.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/`
- `webkit/Source/WebCore/rendering/Grid*`
