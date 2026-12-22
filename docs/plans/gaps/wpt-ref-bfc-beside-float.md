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

Done on 2026-12-22 (package `gap-block-floats`): 3 of 6 pass. The code is in `RenderBlockFlow` and `RenderBox`, not in the layout core: `startInsetForFloatAvoider` and `endInsetForFloatAvoider` (`webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`) say how far the box is from each edge of its container, and the width, the position and the test whether the box fits all use them. The list keeps the 3 tests that do not pass.

| Test | Cause | State |
|---|---|---|
| `new-fc-beside-float-with-margin-rtl` | A negative margin on the side of the float made the box wider, so it did not fit beside the float. A float takes up the margin next to it, negative or not. | Passes. |
| `floats-wrap-bfc-with-margin-006`, `-007` | A negative margin on the side without a float gives the box more room, which was not counted. | Pass. No current browser passes them. |
| `floats-wrap-bfc-006` | The floats are right. The table grows to the width of its caption (190px), the reference keeps the table at the width of its cell (100px). | Fails, also in Chrome and Safari. Table layout, not floats. |
| `floats-wrap-bfc-with-margin-008`, `-009` | The float covers only the margin of the parent, so the container has its full width free, and the box overflows its container onto the float. | Fail, also in Chrome, Firefox and Safari. Kept as browsers have it ([DECISIONS.md](../../DECISIONS.md#2026-12-22-block-layout-next-to-floats-gap-block-floats)). |

The same change fixed `css/css-display/display-flow-root-002.html` (a box without width between two floats that overlap its line) and the LayoutTest `fast/block/float/float-avoider-with-negative-margin.html` of [group 54](lt-floats-legacy.md#result).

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
