# Grid lanes: how many times an intrinsic auto repeat repeats

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-lanes-intrinsic-auto-repeat-count`. Opened by the package `gap-css-b` (2026-12-22) with the tests of [css-grid-repeat-intrinsic](css-grid-repeat-intrinsic.md) that still fail.

| | |
|---|---|
| Tests in this group | 14 (14 WPT cases); the list is [tests/grid-lanes-intrinsic-auto-repeat-count.txt](tests/grid-lanes-intrinsic-auto-repeat-count.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` (the grid layout file is still in `webkit/`) |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

**Done** (`gap-grid-lanes`, 2026-12-22): 12 of the 14 cases pass, and so do the reftests in `intrinsic-auto-repeat/`. The two that remain ask for three open tracks for one item, where the other cases of the same files collapse them; they moved to [group 114](grid-tests-against-reference.md). The text below is the brief as it was given.

### Cause

Since `gap-css-b`, `repeat(auto-fill | auto-fit, ...)` takes intrinsic track sizes (`auto`, `min-content`, `max-content`, `fit-content()`) and keeps them in a grid lanes container. Layout then repeats them once: `RenderGrid::computeAutoRepeatTracksCount` (`webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp`) counts repetitions from fixed track sizes, as CSS Grid 1 has it, and does not size an intrinsic track from the items. CSS Grid 3 has a grid lanes container size intrinsic repeated tracks from its items to find the count ([repeat notation](https://drafts.csswg.org/css-grid-3/#repeat-notation)).

The 14 cases are `css/css-grid/parsing/grid-template-columns-intrinsic-auto-repeat-computed-withcontent.tentative.html` and its `-rows` twin, 7 each. The container is 300px wide (600px high) with one 30px by 60px item. Failure lines:

- `repeat(auto-fill, auto)`: computed "300px", expected "30px" ten times
- `repeat(auto-fit, [one] auto)`: computed "[one] 300px", expected "[one] 300px" and nine collapsed "[one] 0px" tracks
- `repeat(auto-fill, min-content [two])`: computed "30px [two]", expected "30px [two]" ten times

The same cause is behind most of the grid lanes reftests in `css/css-grid/grid-lanes/track-sizing/auto-repeat/intrinsic-auto-repeat/`, which the engine job runs since #175, after the triage: 26 of them pass and 69 fail. They are not in the list above; check them with this group.

### Brief

1. Read the Grid 3 rule for intrinsic repetitions in a grid lanes container, and apply it in `computeAutoRepeatTracksCount` for a grid lanes container whose repeat has an intrinsic track: size the intrinsic tracks from the items' contributions, then count repetitions as for fixed tracks.
2. `auto-fit` collapses the empty repetitions, as it already does for fixed tracks.
3. On a regular grid container an intrinsic repeat computes to `none` (`StyleBuilderCustom.h`), so regular grid layout never sees one; keep it so.

### Done when

- every test of [tests/grid-lanes-intrinsic-auto-repeat-count.txt](tests/grid-lanes-intrinsic-auto-repeat-count.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/algorithms/g5/g/RenderGridLayout.cpp` and the grid track sizing files next to it
