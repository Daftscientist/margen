# Variable fonts, optical sizing and the trak table

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-font-variations`. Rank 67 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 LayoutTests); the list is [tests/lt-font-variations.txt](tests/lt-font-variations.txt) |
| First goal (stage) | paint |
| Crates | `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Variation axes (wght, opsz, wdth) are not applied to the face in the shaper or the font used lacks them.

### Brief

1. Check with a bundled variable font; apply font-variation-settings and optical sizing.

Note: 6 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/lt-font-variations.txt](tests/lt-font-variations.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `fonts-determinism` owns part of the same paths; start after it merges or coordinate the paths
