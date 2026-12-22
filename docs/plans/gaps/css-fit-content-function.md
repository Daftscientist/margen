# fit-content(&lt;length-percentage>) and stretch() as sizes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-fit-content-function`. Rank 17 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 46 (46 WPT cases); the list is [tests/css-fit-content-function.txt](tests/css-fit-content-function.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The size grammar has the keyword fit-content but not the function fit-content(&lt;length-percentage>), and flex-basis has neither it nor stretch(&lt;length-percentage>), so these values are rejected for width, height, min-/max-, the logical forms and flex-basis.

### Brief

1. Add the fit-content() function to the width-or-height grammar and to the logical sizes; add stretch() to flex-basis.
2. Computed value: keep the function with its resolved argument.
3. Layout: fit-content(x) is min(max-content, max(min-content, x)); implement it where fit-content is resolved for blocks (boxlayout) and for flex items.

Note: 40 cases with fit-content(), 6 with stretch(). The cases that name the keywords available and complex are commented out in the tests; they are in harness-commented-calls.

### Done when

- every test of [tests/css-fit-content-function.txt](tests/css-fit-content-function.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Primitives.cpp`
- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
