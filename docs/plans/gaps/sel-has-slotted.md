# Selectors: :has-slotted

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-sel-has-slotted`. Rank 37 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 19 (19 WPT cases); the list is [tests/sel-has-slotted.txt](tests/sel-has-slotted.txt) |
| First goal (stage) | document |
| Crates | `cssparse`, `domtree` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

:has-slotted (with and without an argument) is not a known pseudo-class, so every selector containing it is rejected.

### Brief

1. Add the pseudo-class to the parser (argument is a compound or complex selector as the tentative test shows), the selector kinds and SelectorChecker for shadow hosts with assigned nodes.
2. Add it to the serialization of selectors.

Note: All 19 cases are in parse-has-slotted.tentative.html (a tentative test).

### Done when

- every test of [tests/sel-has-slotted.txt](tests/sel-has-slotted.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`
- `crates/cssparse/native/Source/WebCore/css/CSSSelector.cpp`
- `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
