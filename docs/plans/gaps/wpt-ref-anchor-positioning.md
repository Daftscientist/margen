# @keyframes in a tree scope with var() and anchor positioning

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-anchor-positioning`. Rank 89 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 1 (1 WPT reftest); the list is [tests/wpt-ref-anchor-positioning.txt](tests/wpt-ref-anchor-positioning.txt) |
| First goal (stage) | style |
| Crates | `animtimeline`, `cssstyle` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The test animates a custom property that feeds a position-try fallback; the page needs anchor positioning (not built) in addition to keyframe scoping.

### Brief

1. Check whether the test passes once anchor positioning exists; it is expected to move there.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Checked 2026-12-22 (`gap-parser-anim`). The test still fails and stays in this group; the cause is confirmed.

Rendered in the engine job, the page shows a green 100px square at the top left, drawn over the red anchor (which shows 8 pixels at its right edge) where the reference has the green square alone. The anchored box is placed as if `position-area: left center` and `position-anchor` were not there, because the engine does no anchor positioning (docs/STUBS.md). The keyframes with `var()` in a shadow tree, which the test is named for, are not reached. Removing the `animation` declaration changes no pixel, so the animation is not what differs. The test is expected to pass when anchor positioning is built; nothing in `animtimeline` would change.

### Done when

- every test of [tests/wpt-ref-anchor-positioning.txt](tests/wpt-ref-anchor-positioning.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/animtimeline/native/Source/WebCore/animation/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `anim-live`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
