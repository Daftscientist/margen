# Outlines and focus rings on inlines, with radius and offset

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-outline-painting`. Rank 65 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 LayoutTests); the list is [tests/lt-outline-painting.txt](tests/lt-outline-painting.txt) |
| First goal (stage) | paint |
| Crates | `boxpaint` |
| Effort estimate | 3 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

The outline of an inline with several line boxes, or with a border radius or an offset, is drawn as one rectangle or with different corners from the reference.

### Brief

1. Compare the outline path against WebKit's for the 7 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/inline/inline-with-outline-offset.html` passes in the engine job and left the list; 6 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-outline-painting.txt](tests/lt-outline-painting.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxpaint/native/Source/WebCore/rendering/`
- `webkit/Source/WebCore/rendering/RenderInline.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `g5-modern` owns part of the same paths; start after it merges or coordinate the paths
