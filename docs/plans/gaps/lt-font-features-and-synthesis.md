# Kerning, feature properties, synthetic bold, font collections, SVG-in-OpenType

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-font-features-and-synthesis`. Rank 59 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 LayoutTests); the list is [tests/lt-font-features-and-synthesis.txt](tests/lt-font-features-and-synthesis.txt) |
| First goal (stage) | paint |
| Crates | `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Eight separate font features; several depend on a font the machine lacks.

### Brief

1. Triage after fonts-determinism.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/text/postscript-bold.html` passes in the engine job and left the list; 7 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-font-features-and-synthesis.txt](tests/lt-font-features-and-synthesis.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `fonts-determinism` owns part of the same paths; start after it merges or coordinate the paths
