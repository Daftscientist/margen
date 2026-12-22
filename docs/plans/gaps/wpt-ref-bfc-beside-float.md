# A box that makes its own formatting context next to a float: margins and size

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-bfc-beside-float`. Rank 69 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests); the list is [tests/wpt-ref-bfc-beside-float.txt](tests/wpt-ref-bfc-beside-float.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

A block with overflow or display: flow-root beside a float must shrink to the space beside it, or move down if it cannot, counting its own margins; the engine ignores the margin in the available width (and mirrors it wrongly in right-to-left).

### Brief

1. Use the margin box when fitting against the float; fix the rtl case, and re-run the 6 tests.

Note: 6 tests: floats-wrap-bfc-006, the four wrap-bfc-with-margin tests and new-fc-beside-float-with-margin-rtl. Same area as wpt-ref-float-does-not-fit: do them in one package if the same person has the float code open.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 0 of 6 pass. The cause was right for five tests, the files were not: the code is `computedClearDeltaForChild` and `clearFloatsIfNeeded` (`webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`) and `RenderBox::shrinkLogicalWidthToAvoidFloats`, outside this package. WebKit trunk fails all six. The list keeps the 6 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `new-fc-beside-float-with-margin-rtl` | A negative margin on the side of the float still makes the box wider (`shrinkLogicalWidthToAvoidFloats` subtracts it from the free width), so the box does not fit beside the float and moves below it. | Fails, also in WebKit trunk. |
| `floats-wrap-bfc-006` | The floats are right. The table grows to the width of its caption (190px), the reference keeps the table at the width of its cell (100px). | Fails, also in WebKit trunk. Table layout, not floats. |
| `floats-wrap-bfc-with-margin-006`, `-007` | `computedClearDeltaForChild` compares the border box with the room inside the container. A negative margin on the side without a float gives more room, which is not counted, so the box moves below the float. | Fail, also in WebKit trunk. |
| `floats-wrap-bfc-with-margin-008`, `-009` | The float only covers the margin of the parent, so the container has its full width free and the function returns before it looks at the box, which overflows onto the float. | Fail, also in WebKit trunk. |

### Done when

- every test of [tests/wpt-ref-bfc-beside-float.txt](tests/wpt-ref-bfc-beside-float.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
