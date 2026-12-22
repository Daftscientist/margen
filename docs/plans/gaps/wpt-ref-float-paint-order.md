# Paint order of floats against overflow scrollers and positioned boxes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-float-paint-order`. Rank 74 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/wpt-ref-float-paint-order.txt](tests/wpt-ref-float-paint-order.txt) |
| First goal (stage) | paint |
| Crates | `boxpaint` |
| Effort estimate | 2 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

The tests check which of a float, a scroller and a relative box paints on top; the engine paints a float before the content of an overflow scroller (or the other way round) where the stacking-context rules say otherwise.

### Brief

1. Compare against CSS 2 Appendix E steps 4 to 7 for each of the four tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `css/CSS2/floats-clear/floats-154.xht` passes in the engine job and left the list; 3 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/wpt-ref-float-paint-order.txt](tests/wpt-ref-float-paint-order.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/RenderLayer.cpp`
- `crates/boxpaint/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `g5-modern` owns part of the same paths; start after it merges or coordinate the paths
