# Text after an inline-block or float is offset by a fraction of a pixel

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-subpixel-text-offset`. Rank 44 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests); the list is [tests/wpt-ref-subpixel-text-offset.txt](tests/wpt-ref-subpixel-text-offset.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 2.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

In these 14 tests the text beside an inline-block, a float or a table cell is drawn 1/64 px away from where the reference draws it (a few hundred pixels of antialiasing differ, no shape moves), so the layout is the same up to a rounding of LayoutUnit.

### Brief

1. Find which operation rounds differently: the baseline offset of an inline-block (inline-block-baseline-001..006), the shrink-to-fit width, or the position after a float.
2. Fix the rounding to match WebKit (they pass in WebKit with the same fonts) and re-run the 14 tests.

Note: Also includes vertical-align-sub-001 and -super-001 (an absolutely positioned span with a sub-pixel vertical offset). Several may disappear with fonts-determinism.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `css/CSS2/floats-clear/float-applies-to-008.xht`, `css/CSS2/floats-clear/floats-147.xht` pass in the engine job and left the list; 12 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/wpt-ref-subpixel-text-offset.txt](tests/wpt-ref-subpixel-text-offset.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
