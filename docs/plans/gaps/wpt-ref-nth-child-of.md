# :nth-last-child(An+B of S) matches nothing

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-nth-child-of`. Rank 61 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests) (all pass now; the list file is removed) |
| First goal (stage) | document |
| Crates | `cssparse`, `domtree` |
| Effort estimate | 1.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

In these four pages the rule with the "of S" form is dropped or never matches, so the element is unstyled in the render (the match is against the wrong sibling list for :nth-last-child, or the selector list after "of" is lost when "of" has no space after it).

### Brief

1. Parse "of" without a space, match the list from the last child, and keep the style sharing cache aware of the S selector.

Note: nth-last-child-of-tagname, -no-space-after-of, -style-sharing-1 and -2.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of the group's list passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSSelectorParser.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (package `gap-selectors`, 2026-12-22)

Done. 4 of 4 reftests pass, no regression. The cause was not the parser: "of" with no space already parsed. In `SelectorChecker::checkOne` the `of S` list of `:nth-last-child()` was matched only inside the branch for an element with a parent element, so the root element (whose parent is the document) skipped it and matched `:nth-last-child(odd of S)` whatever S was. The `of S` list is now matched first, for every element. Test: `nth_last_child_of_applies_to_an_element_without_a_parent_element` in `crates/domtree/tests/tree.rs`.
