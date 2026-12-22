# Legacy values that are no longer valid: margin-trim keyword pairs and line-break: after-white-space

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-legacy-value-grammar`. Rank 35 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-legacy-value-grammar.txt](tests/css-legacy-value-grammar.txt) |
| First goal (stage) | style |
| Crates | `cssparse` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

margin-trim accepts "block inline", "inline", "block-start inline-start" and the inline keywords, which the current grammar (block | inline | per-edge keywords, no mix of the two forms) does not, and line-break still accepts after-white-space.

### Brief

1. Tighten the two grammars to the current specs; check no UA style sheet or WebKit test relies on after-white-space.

### Done when

- every test of [tests/css-legacy-value-grammar.txt](tests/css-legacy-value-grammar.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Box.cpp`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
