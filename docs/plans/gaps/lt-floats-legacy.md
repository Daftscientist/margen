# Floats: negative margins and image floats

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-floats-legacy`. Rank 54 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 LayoutTests); the list is [tests/lt-floats-legacy.txt](tests/lt-floats-legacy.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Float avoidance with negative margins and floats inside inlines; the position is off by the margin.

### Brief

1. Do this with wpt-ref-float-does-not-fit and wpt-ref-bfc-beside-float.

Note: 7 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/block/float/float-box-with-negative-horizontal-margin.html`, `fast/block/float/floats-wrap-inside-inline-007.html` pass in the engine job and left the list; 5 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-floats-legacy.txt](tests/lt-floats-legacy.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
