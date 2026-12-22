# Clearance: when a cleared block gets no clearance

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-clearance`. Rank 73 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/wpt-ref-clearance.txt](tests/wpt-ref-clearance.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Clearance is added when the block would otherwise sit beside a float; the tests where the margin collapses through, is large enough, or the float is on the opposite side must not add it, and one test needs it to cover the margin of a block inside an inline.

### Brief

1. Implement the clearance computation as in CSS 2 section 9.5.2 (the hypothetical position and the collapsed margin), with a test for each of the four cases.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (packages `gap-inline-floats` and `gap-block-floats`): 3 of 4 pass. The cause was right for three tests; the code is `estimateLogicalTopPosition` and `marginBeforeEstimateForChild` in `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`. The list keeps the test that does not pass.

| Test | Cause | State |
|---|---|---|
| `clearance-covers-the-margin-of-a-collapsed-through-block-in-inline` | A margin that clearance already covers was counted again after a block inside an inline box. WebKit fixed this upstream (`fe53385f31`); the half in the layout core is in, the half in `RenderBlockFlow` is in the patch. | Passes since the merge of `gap-inline-floats`. |
| `no-clearance-adjoining-opposite-float`, `no-clearance-due-to-large-margin-after-left-right` | A block is placed before its children are laid out, at an estimate of its collapsed margin. The estimate stopped at an empty first child and at a cleared child without a margin of its own, so the cleared block was measured too far up and got clearance. It now follows every margin that collapses, and asks at each cleared block whether those margins take it past the float (CSS 2.2, 9.5.2). | Pass. |
| `margin-collapse-134` | No clearance is involved. The reference has inline tables in a line, and an inline table whose first row has only empty cells gets no baseline here: it stands on its bottom margin edge, and the line is 4px taller. With `vertical-align: top` on those tables the two pages are equal. | Fails, also in Safari. The code is `RenderTableSection::baselineFromCellContentEdges`. Counting every empty cell passes this test and breaks three others (`fast/css/empty-cell-baseline.html`, `min-height-applies-to-014`, `min-width-applies-to-014`), so it needs its own change in table layout. |

### Done when

- every test of [tests/wpt-ref-clearance.txt](tests/wpt-ref-clearance.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
