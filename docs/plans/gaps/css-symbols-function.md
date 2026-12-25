# symbols() as list-style-type

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-symbols-function`. Rank 29 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 18 (18 WPT cases); the list is [tests/css-symbols-function.txt](tests/css-symbols-function.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| Status | done (2026-12-22) |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

list-style-type and the list-style shorthand reject symbols(&lt;symbols-type>? &lt;string>+), the anonymous counter style.

### Brief

1. Parse and serialize symbols() with the five types (cyclic, numeric, alphabetic, symbolic, fixed) and map it to an anonymous CSSCounterStyle for marker text.

### Done when

- every test of [tests/css-symbols-function.txt](tests/css-symbols-function.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Lists.cpp`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+CounterStyles.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths

### Result

All 18 tests pass. `symbols()` with the five types is parsed (a type is dropped when it is `symbolic`), serialized, computed and inherited, and a list marker renders it through an anonymous counter style. Not done, in `docs/STUBS.md`: `<image>` symbols. `symbols()` inside `counter()` and `counters()` works since 2026-12-24 (`gap-css-f`).
