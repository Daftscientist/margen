# counter-reset: reversed() counters

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-counter-reversed`. Rank 63 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 5 (5 WPT cases); the list is [tests/css-counter-reversed.txt](tests/css-counter-reversed.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

counter-reset does not accept reversed(&lt;name>) with an optional integer.

### Brief

1. Parse and serialize reversed(); implement the count-down value in the counter machinery (a reversed counter starts from the number of elements that increment it).

### Done when

- every test of [tests/css-counter-reversed.txt](tests/css-counter-reversed.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Lists.cpp`
- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
