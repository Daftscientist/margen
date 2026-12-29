# Selectors: :has-slotted

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-sel-has-slotted`. Rank 37 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 19 (19 WPT cases) (all pass now; the list file is removed) |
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

Done. 19 of 19 tests pass, no regression (with the pseudo-class entry below in place).

- The name has to be known to the generator that writes `CSSSelectorEnums.h` and the name table, so the cause is partly outside the package: `webkit/Source/WebCore/css/CSSPseudoSelectors.json` needs a `has-slotted` entry with an optional argument. It came as a patch (`gap-selectors.needs-outside.patch`), and the generated files that follow from it are in this package's `regen:` commit. Without the entry the engine does not build, because the parser and matcher name `PseudoClass::HasSlotted`.
- Parser (`CSSSelectorParser.cpp`): the argument is a selector list whose complex selectors have only `+` and `~` between their parts (assigned nodes are siblings): `:has-slotted(div + div)` is valid, `:has-slotted(div > span)`, `:has-slotted(div span)`, `:has-slotted()` and `::has-slotted(foo)` are not. It combines with other pseudo-classes in one compound (`:has-slotted(foo):hover`).
- Serialization and specificity (`CSSSelector.cpp`): written like `:host()`, and it counts as a class plus its argument.
- Matching (`SelectorChecker.cpp`): a slot with assigned nodes matches; with an argument, an assigned element must match it. This has no test: the Rust test surface has no shadow trees and no WPT or LayoutTests case matches it, so only the parsing is tested (`has_slotted_is_parsed_with_an_optional_argument` in `crates/cssparse/tests/parse.rs`). `docs/STUBS.md` says so, and that nothing restyles when the assignment changes.
  **Changed by `document-crates` (2026-12-25):** the Rust API has shadow trees now, and `has_slotted_matches_a_slot_with_assigned_nodes` in `crates/domtree/tests/tree.rs` tests the matching.
