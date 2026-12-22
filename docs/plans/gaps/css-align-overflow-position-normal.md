# Align: overflow-position keywords before normal

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-align-overflow-position-normal`. Rank 9 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 34 (34 WPT cases); the list is [tests/css-align-overflow-position-normal.txt](tests/css-align-overflow-position-normal.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

"safe normal", "unsafe normal" and the pair forms ("auto safe normal", "safe normal unsafe normal") are rejected: the grammar allows an overflow position only before a position keyword.

### Brief

1. Accept &lt;overflow-position>? normal wherever the spec grammar does, for align-items, align-self, justify-items, justify-self and place-*.

### Done when

- every test of [tests/css-align-overflow-position-normal.txt](tests/css-align-overflow-position-normal.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
