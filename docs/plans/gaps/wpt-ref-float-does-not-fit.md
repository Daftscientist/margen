# Floats that do not fit beside the line are placed too high or overlap

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-float-does-not-fit`. Rank 55 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 WPT reftests); the list is [tests/wpt-ref-float-does-not-fit.txt](tests/wpt-ref-float-does-not-fit.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

A float wider than the space left on the line must move down until it fits (CSS 2 rules 3 and 7, and the nowrap cases); the engine leaves it beside the line, so it overlaps the content or sits at the top.

### Brief

1. Reproduce with floats-rule3-outside-left-002 and fix the placement in the float algorithm (the available-width check against the line box before placing).
2. Check the line-wrap-shifted and zero-height/zero-width cases separately; they may need their own rule.

Note: 12 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (packages `gap-inline-floats` and `gap-block-floats`): 7 of 12 pass. The cause was right for the lines. The brief looked in the float algorithm for the rest, but blocks place their floats in `RenderBlockFlow`. The list keeps the 5 tests that do not pass; no current browser passes four of them.

| Test | Cause | State |
|---|---|---|
| `float-nowrap-7`, `-8`, `-9`, `float-wider-than-line-inside-inline-with-block`, `floats-line-wrap-shifted-001` | A float in the middle of unbreakable content made a place to break the line. `LineBuilder` now goes back to the start of that content and moves it below the float when the two do not fit side by side. | Pass. |
| `floats-zero-height-wrap-002` | A float without height did not shorten the line at its position (`FloatingContext`). | Passes. |
| `float-nowrap-4` | WebKit keeps content with `text-overflow: ellipsis` beside a float; its LayoutTests `text-overflow-ellipsis-behind-floats` and `-full-truncate-rtl` render that. A change that passes this test breaks those two. | Fails, also in WebKit trunk. Kept as WebKit has it ([DECISIONS.md](../../DECISIONS.md#2026-12-22-inline-layout-and-floats-where-a-test-disagrees-with-webkits-own-tests)). |
| `floats-rule3-outside-left-002`, `-right-002` | A float that is wider than its container may cover a float outside of the container on its free side. WebKit does this on purpose for real pages; its LayoutTest `fast/block/float/non-intrusive-float-overlap.html` has the same boxes and wants the overlap. | Fail, also in Chrome, Firefox and Safari. Kept as WebKit has it ([DECISIONS.md](../../DECISIONS.md#2026-12-22-block-layout-next-to-floats-gap-block-floats)). |
| `floats-rule7-outside-left-001`, `-right-001` | The float is already at the edge of its container, where rule 7 of CSS 2.2 (9.5.1) allows it to stick out. The tests want it below the other float all the same. | Fail, also in Chrome, Firefox and Safari. Same decision. |
| `zero-width-floats-positioning.tentative` | A negative margin pulled the box past a float without any width while the box made room for a second float. | Passes. |

### Done when

- every test of [tests/wpt-ref-float-does-not-fit.txt](tests/wpt-ref-float-does-not-fit.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
