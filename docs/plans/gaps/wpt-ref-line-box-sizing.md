# Line box and intrinsic size details

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-line-box-sizing`. Rank 70 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT reftests); the list is [tests/wpt-ref-line-box-sizing.txt](tests/wpt-ref-line-box-sizing.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Six unrelated differences: inline-formatting-context-013, inlines-017 (line box height with mixed font sizes), text-indent-intrinsic-003/004 (intrinsic width with a text-indent), letter-spacing-080 and line-height-205 (a font fallback for a unicode-range face).

### Brief

1. Triage one by one; each is a few lines once the test is rendered next to its reference.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `css/CSS2/linebox/inline-formatting-context-013.xht`, `css/CSS2/normal-flow/inlines-017.xht`, `css/CSS2/visudet/line-height-205.html` pass in the engine job and left the list; 3 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/wpt-ref-line-box-sizing.txt](tests/wpt-ref-line-box-sizing.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
