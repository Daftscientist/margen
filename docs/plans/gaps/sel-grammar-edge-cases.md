# Selectors: forgiving lists, :is()/:where() edge cases and ::part() followed by pseudo-classes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-sel-grammar-edge-cases`. Rank 45 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/sel-grammar-edge-cases.txt](tests/sel-grammar-edge-cases.txt) |
| First goal (stage) | document |
| Crates | `cssparse` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Eight unrelated parser rules: a forgiving :has() argument with an invalid item (":has(:is(.a, 123))") must be invalid in CSS.supports, ::part(x):is(...) and ::part(x):where(...) must be valid and ::part(x):has(...) invalid, one garbage :is() argument must be rejected by querySelector, and :host(:not(.a .b)) must be rejected.

### Brief

1. Handle each rule in CSSSelectorParser.cpp with its own unit test; the cases are in parse-has-forgiving-selector, parse-is-where, parse-not and parse-part.

### Done when

- every test of [tests/sel-grammar-edge-cases.txt](tests/sel-grammar-edge-cases.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
