# Relative colour syntax: the alpha() function

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-color-alpha-function`. Rank 26 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 25 (25 WPT cases); the list is [tests/css-color-alpha-function.txt](tests/css-color-alpha-function.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

alpha(from &lt;color> / &lt;alpha-value>) is accepted for the colour property but evaluated as if it were rgba(): the computed values come out in rgb()/rgba() form instead of the color(srgb ...) serialization the tests expect, "none" and out-of-range alpha are not carried through, and the forms without "/ &lt;alpha>" (alpha(from red)) are wrongly accepted.

### Brief

1. Check which alias the parser maps alpha() to; implement alpha() as its own relative-colour function with the none handling of CSS Color 5.
2. Make the forms without a "/ alpha" part invalid.

Note: 25 cases: 5 that must be rejected and 20 computed values.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/css-color-alpha-function.txt](tests/css-color-alpha-function.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Color.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
