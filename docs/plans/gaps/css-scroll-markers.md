# CSS Overflow 5: scroll-marker-group, scroll-target-group and scroll-axis-lock

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-scroll-markers`. Rank 21 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 42 (42 WPT cases); the list is [tests/css-scroll-markers.txt](tests/css-scroll-markers.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The three properties are not in WebKit 2.54.3's property list, so each is unknown to the parser and to getComputedStyle.

### Brief

1. Add the three properties to CSSProperties.json with their grammars and initial values (inherit and the CSS-wide keywords included) and storage in the computed style.
2. Parsing and computed value only; scroll markers, ::scroll-marker and the target-group behaviour are not built and go in docs/STUBS.md.

Note: scroll-marker-group 18, scroll-target-group 12, scroll-axis-lock 12.

### Done when

- every test of [tests/css-scroll-markers.txt](tests/css-scroll-markers.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 42 of 42 tests pass in the engine job.

- `scroll-marker-group` (`none | [ before | after ] [ links | tabs ]?`), `scroll-target-group` and `scroll-axis-lock` parse, compute and animate discretely.
- As the brief asks, scroll markers, `::scroll-marker`, target groups and axis locking are not built ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
