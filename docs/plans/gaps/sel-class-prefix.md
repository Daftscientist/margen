# Selectors: class-name prefix selectors (.foo-*)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-sel-class-prefix`. Rank 31 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 24 (24 WPT cases) (all pass now; the list file is removed) |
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

- every test of the group's list passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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

### Result (package `gap-selectors`, 2026-12-22)

Done. 24 of 24 tests pass, no regression. The cause was as the brief says: `.foo-*` was not parsed. It is now `CSSSelector::Match::ClassPrefix`, a selector kind of its own (docs/DECISIONS.md, 2026-12-22 "selectors").

- Parser (`CSSSelectorParser.cpp`, `consumeClass`): a class name that ends with `-` followed directly by the delimiter `*` makes a prefix selector; `.foo*`, `.foo-**` and `.foo- *` (a class, a descendant combinator and `*`) are not one.
- Selector data and serialization (`CSSSelector.h`, `CSSSelector.cpp`): the value is the prefix, the text is `.foo-*`, the specificity is that of a class.
- Matching (`SelectorChecker.cpp`): an element matches when one of its class names starts with the prefix. It works inside `:is()`, `:not()` and `:has()` like any other simple selector.
  **Changed by `document-crates` (2026-12-25):** something has to follow the prefix, so `.foo-*` matches `foo-bar`, and neither `foo-` nor `foo--bar` ([DECISIONS.md](../../DECISIONS.md)).
- Tests: `class_prefix_selectors_are_parsed_and_serialized` in `crates/cssparse/tests/parse.rs` and `class_prefix_selector_matches_the_start_of_a_class_name` in `crates/domtree/tests/tree.rs`.

Step 2 of the brief (invalidation) was not done by this package: `RuleFeature.cpp` and `RuleSet.cpp` are in `cssstyle`, outside its paths.

### Result of the invalidation (package `gap-style-followups`, 2026-12-22)

Done: a change of an element's class attribute restyles what a `.foo-*` rule reaches. `RuleFeature.cpp` records the selector in the class features under a key that cannot be a class name (the prefix and a space); `ClassChangeInvalidation.cpp` looks a changed class up under its own name and under the key of each prefix of it that ends with a hyphen (the class `foo-bar-baz` is also a change of `foo-` and of `foo-bar-`), and only when some rule uses a prefix selector. `RuleSet.cpp` and `RuleData.cpp` name `ClassPrefix` in their switches: such a rule has no bucket and no hash match, so a rule with no other bucketable simple selector in its subject stays in the list that is checked for every element. The choice is in `docs/DECISIONS.md` (2026-12-22 "style follow-ups"); what is left (no bucket, no test in the tree that sees the restyle) is in `docs/STUBS.md`.
