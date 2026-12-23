# The baselines and heights of multi-column containers

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-multicol-container-baselines`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests), of 9 at the start; the list is [tests/multicol-container-baselines.txt](tests/multicol-container-baselines.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the test, its reference and the engine code were read) |

**Mostly done** (`gap-flex-table-columns`, 2026-12-22): a multi-column container takes its baselines from all its columns. Five of the nine tests pass, and two more (`column-grid-lanes-container-baseline-001a` and `-003c`) with that package's patch to files outside its paths. `grid-lanes-align-content-001` and `column-grid-lanes-container-baseline-008` still fail; their cause was not looked at again after the change, so check it first.

### Cause

The references of these grid lanes tests are multi-column containers, and ours get the baseline and the breaks between columns wrong. The grid lanes pages look as they should.

### Brief

The tests compare grid lanes with a reference built from `columns`. The rendering of the test page agrees with the specification; the reference page does not:

- the first baseline of a multi-column container is the highest first baseline of its columns, and the last baseline the lowest last baseline, but ours takes the baselines of the content as if it were one tall column
- some references force a break between the columns that ours does not make at the same place

1. Read the first and last baseline of a multi-column container over all its columns ([css-align-3, baselines](https://drafts.csswg.org/css-align-3/#baseline-export)).
2. Run the remaining tests again. Compare the reference page with the test page: the test page is right.

### Done when

- every test of [tests/multicol-container-baselines.txt](tests/multicol-container-baselines.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/m/`
- the baseline functions of `RenderBlockFlow`
