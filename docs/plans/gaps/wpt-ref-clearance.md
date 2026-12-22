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

Done on 2026-12-22 (package `gap-inline-floats`): 0 of 4 pass, 1 with the patch. The cause was right for three tests, the files were not: see the functions named in [group 69](wpt-ref-bfc-beside-float.md#result). The list keeps the 4 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `clearance-covers-the-margin-of-a-collapsed-through-block-in-inline` | A margin that clearance already covers was counted again after a block inside an inline box. WebKit fixed this upstream (`fe53385f31`); the half in the layout core is in, the half in `RenderBlockFlow` is in the patch. | Passes with `gap-inline-floats.needs-outside.patch`. |
| `no-clearance-adjoining-opposite-float`, `no-clearance-due-to-large-margin-after-left-right` | The margin of the cleared block already puts it below the float, so it needs no clearance, but `RenderBlockFlow` adds it. The margin then no longer collapses with the parent, which gets a height and shows red. Seen in the render; not traced to the line. | Fail, also in WebKit trunk. |
| `margin-collapse-134` | No clearance is involved: the second row of a table with `border-spacing` is 4px from where the reference, inline tables in a line, has it. | Fails, also in WebKit trunk. |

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
