# Computed values that keep a keyword or an angle

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-computed-value-keywords`. Rank 39 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 WPT cases); the list is [tests/css-computed-value-keywords.txt](tests/css-computed-value-keywords.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `cssparse` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Four properties resolve to the wrong form: font-size-adjust: from-font should stay "from-font" (and "ex-height from-font" / "cap-height from-font" keep their keyword) but gives a number, font-style: oblique 14deg gives "oblique", background-position-x/y keep x-start, x-end, y-start and y-end but the engine resolves them to a percentage, text-align-last: match-parent gives "auto".

### Brief

1. Fix each in the style extractor or builder with its own case from the tests.

Note: 9 cases: font-size-adjust 3, font-style 1, background-position-x/y 4, text-align-last 1.

### Done when

- every test of [tests/css-computed-value-keywords.txt](tests/css-computed-value-keywords.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
