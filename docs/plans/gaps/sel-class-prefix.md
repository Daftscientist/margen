# Selectors: class-name prefix selectors (.foo-*)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-sel-class-prefix`. Rank 31 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 24 (24 WPT cases); the list is [tests/sel-class-prefix.txt](tests/sel-class-prefix.txt) |
| First goal (stage) | document |
| Crates | `cssparse`, `domtree` |
| Effort estimate | 3 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The selector syntax ".foo-*" (a class whose name starts with foo-) is new in the Selectors specification drafts and WebKit does not parse it: querySelector throws and CSS.supports(selector(...)) is false.

### Brief

1. Add a prefix match for class selectors to the selector parser, the selector data (the class-selector kind), serialization and SelectorChecker, including inside :is, :not and :has.
2. Add style invalidation support if the class-based invalidation uses name hashes.

Note: 24 cases in parse-class-prefix.tentative.html and parse-has-class-prefix.tentative.html.

### Done when

- every test of [tests/sel-class-prefix.txt](tests/sel-class-prefix.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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
