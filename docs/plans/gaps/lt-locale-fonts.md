# Language-dependent font choice and shaping

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-locale-fonts`. Rank 50 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 LayoutTests); the list is [tests/lt-locale-fonts.txt](tests/lt-locale-fonts.txt) |
| First goal (stage) | paint |
| Crates | `textshape` |
| Effort estimate | 3 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

lang and the system language do not select a locale-specific face (Bulgarian forms, Han unification by language, cursive CJK, Japanese sans-serif), because the font fallback has no language-aware list.

### Brief

1. Add the language to the fallback key; needs a fonts-determinism decision about CJK fonts first.

Note: 12 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

Updated 2026-12-22 by the package `gap-font-strut`: since the default serif is Liberation Serif, which has the metrics of Times ([group 16](wpt-ref-default-font-strut.md#result)), `fast/text/cursive-zh.html`, `fast/text/fallback-language-han.html`, `fast/text/ja-sans-serif.html` pass in the engine job and left the list; 9 tests remain. The change was in the font, so the cause above still stands for the rest.

### Done when

- every test of [tests/lt-locale-fonts.txt](tests/lt-locale-fonts.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/textshape/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `fonts-determinism` owns part of the same paths; start after it merges or coordinate the paths
