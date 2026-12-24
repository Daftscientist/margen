# Baseline content alignment in grid items: align-content: baseline

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-baseline-content-alignment`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 3 (3 WPT reftests), of 12 at the start; the list is [tests/grid-baseline-content-alignment.txt](tests/grid-baseline-content-alignment.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | checked (the test, its reference and the engine code were read) |
| Result | Done. 3 of 3 pass (`gap-layout-f`, 2026-12-23). The other nine tests moved to the groups that own their cause. |

### Cause

WebKit does not implement baseline *content* alignment: `align-content: baseline` and `last baseline` on a grid item behave as `start`.

### Brief

The tests give grid items `align-content: baseline` (or `last baseline`, or mix it with `align-self: baseline`). CSS Align 3 has such an item take part in the baseline group of its row or column, and moves its *content* inside the item instead of moving the item. The engine has a FIXME for it in `computeContentPositionAndDistributionOffset`: the value falls back to `start`. The self alignment part of the baseline code is complete since `gap-grid-lanes`; only the content part is missing.

1. Let the items with `align-content: baseline` join the baseline groups of `GridBaselineAlignment`, for the rows and for the lanes of a grid lanes container.
2. Give the item the resulting offset as extra space at the start (or end, for `last baseline`) of its content, and add that space to the contribution of the item to its track.
3. An item that cannot take part (its content does not have the size it needs, or the axes do not match) falls back to `safe start` or `safe end`.

### What was done

Items with `align-content: baseline` or `last baseline` join the baseline groups of their row. The offset becomes space before (or after) their content, and counts in the size of the row.

Nine tests are in other groups now:

| Tests | Cause | Group |
|---|---|---|
| `grid-item-content-baseline-001` to `-004`, `grid-item-mixed-baseline-001`, `grid-baseline-justify-001`, `grid-lanes-grid-item-content-baseline-001` | The reference does not follow the specification. | [114](grid-tests-against-reference.md) |
| `grid-baseline-align-cycles-001` | Text at another fraction of a pixel. | [44](wpt-ref-subpixel-text-offset.md) |
| `grid-item-mixed-baseline-004` | A grid in columns is cut where a column ends; its items should break. Chrome passes. | [217](css-break-grid.md) |

### Done when

- every test of [tests/grid-baseline-content-alignment.txt](tests/grid-baseline-content-alignment.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/`
- `webkit/Source/WebCore/rendering/Grid*`
- the block layout files that place the content of a block
