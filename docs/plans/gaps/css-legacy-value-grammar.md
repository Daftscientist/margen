# Legacy values that are no longer valid: margin-trim keyword pairs and line-break: after-white-space

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-legacy-value-grammar`. Rank 35 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 of the 7 first listed (7 WPT cases); the list is [tests/css-legacy-value-grammar.txt](tests/css-legacy-value-grammar.txt) |
| First goal (stage) | style |
| Crates | `cssparse` |
| Effort estimate | 1 days |
| Status | done (2026-12-22, `gap-css-e`): 6 of 7 pass in the engine job; the seventh moved to [wpt-contradicting-value-tests](wpt-contradicting-value-tests.md) |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

margin-trim accepts "block inline", "inline", "block-start inline-start" and the inline keywords, which the current grammar (none | block | block-start | block-end) does not, and line-break still accepts after-white-space.

### Brief

1. Tighten the two grammars to the current specs; check no UA style sheet or WebKit test relies on after-white-space.

### Result

- **margin-trim (6 cases).** The grammar is `none | block | block-start | block-end`, which is what the pinned web-platform-tests ask for. `block-start block-end` is still read, and is written as `block`. The layout code for the inline edges stays, and no style sheet reaches it ([DECISIONS.md](../../DECISIONS.md#2026-12-22-second-names-second-colours-and-a-size-that-is-not-the-page-size-gap-css-e)).
- **line-break: after-white-space (1 case).** Not changed. `css/css-text/parsing/line-break-invalid.html` forbids the value ("should not set the property value"), and WebKit LayoutTests that pass today depend on it: `fast/text/pre-wrap-with-line-break-after-white-space.html` with the standard name, others with the prefixed one. WebKit still accepts the value.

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
