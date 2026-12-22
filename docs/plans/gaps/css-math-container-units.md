# Container query units in math functions with sign()

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-math-container-units`. Rank 52 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/css-math-container-units.txt](tests/css-math-container-units.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

calc(0.5 + sign(2cqw - 10px) * 0.1) in colour functions must evaluate cqw against the small viewport when there is no container; the engine returns the value without the sign term (0.6 for the colour channel where 0.4 or 0.6 is expected depends on the unit), so the computed colour differs.

### Brief

1. Print the computed value for 2cqw with no container and compare with the spec; fix the unit resolution used when a math function in a colour needs a length comparison.

Note: 6 cases in css-color/parsing (color-function, hwb, lab, lch, oklab, oklch). Cause not confirmed beyond reading the test and the failure line.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/css-math-container-units.txt](tests/css-math-container-units.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Color.cpp`
- `crates/cssparse/native/Source/WebCore/css/calc/CSSCalcSymbolTable.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
