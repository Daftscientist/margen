# stroke-linejoin animates discretely, with miter-clip and arcs

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-svg-stroke-linejoin-animation`. Rank 46 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 5 (5 WPT cases); the list is [tests/svg-stroke-linejoin-animation.txt](tests/svg-stroke-linejoin-animation.txt) |
| First goal (stage) | style |
| Crates | `animtimeline`, `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

stroke-linejoin stays at miter while the tests expect the other keyword to be reached at 50%: the animation type of the property is not discrete.

### Brief

1. Mark stroke-linejoin as discrete in the animation property wrapper table.

Note: All 5 cases are in web-animations animation-types (interpolation, accumulation, addition).

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/svg-stroke-linejoin-animation.txt](tests/svg-stroke-linejoin-animation.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/animtimeline/native/Source/WebCore/animation/CSSPropertyAnimation.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `anim-live`, `cssom-live` own part of the same paths; start after they merge or coordinate the paths
