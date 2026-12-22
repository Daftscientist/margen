# Vertical writing mode text

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-vertical-text`. Rank 68 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 LayoutTests); the list is [tests/lt-vertical-text.txt](tests/lt-vertical-text.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Upright glyph orientation, multi-codeunit clusters, synthesized italic and decoration lines in vertical-rl text.

### Brief

1. Diff and triage the 6 tests one by one.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/text/cjk-multi-codepoint-cluster-vertical.html`, `fast/text/text-underline-vertical-first-line-decoration.html` pass in the engine job and left the list; 4 tests remain. The change was in the font, so the cause above still stands for the rest.

Note 2026-12-22 (package `gap-font-strut`): `fast/text/international/synthesized-italic-vertical.html` is reported as a pass since the default serif is Liberation Serif, but only because both pages are blank: its characters are in no font of the CI machine, and the missing-glyph box of the new font is empty ([group 99](default-serif-glyph-pixels.md)). It is not fixed and stays in the list, so `check-totals.py` names it.

### Done when

- every test of [tests/lt-vertical-text.txt](tests/lt-vertical-text.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `boxlayout-2 and g5-modern`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
