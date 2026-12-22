# :host inside :is()/:not() in declarative shadow DOM, and :visited inside :is()/:where()

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-shadow-and-visited-selectors`. Rank 88 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-shadow-and-visited-selectors.txt](tests/wpt-ref-shadow-and-visited-selectors.txt) |
| First goal (stage) | document |
| Crates | `domtree`, `cssparse` |
| Effort estimate | 2 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Two selectors: featureless-004 expects :host to match from inside :is() and :not() when the shadow root comes from declarative shadow DOM, and is-where-visited expects :visited inside :is()/:where() to be treated as never matching.

### Brief

1. Fix the two matching rules, one test each.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wpt-ref-shadow-and-visited-selectors.txt](tests/wpt-ref-shadow-and-visited-selectors.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (package `gap-selectors`, 2026-12-22)

1 of 2 done. `featureless-004` passes and `is-where-visited` does not.

- `featureless-004` was not about declarative shadow DOM: a shadow host is featureless, and the matcher returned false for any selector that is not `:host`, `:scope` or a pseudo-element before it looked inside `:not()`, so `:not(:not(:host))` never matched. `SelectorChecker.cpp` now asks whether a selector can match a featureless host (`canMatchFeaturelessHost`: `:host`, `:scope`, pseudo-elements and the logical combinations that contain one) and `:not()` passes the host match on. `:not(aside)` and `:not(.a:host)` still cannot match it.
- `is-where-visited`: the first triage's cause was wrong. The reference expects `:is(:visited)` to apply to visited links and `:is(:link):nth-child(even)` to unvisited ones, and also the mixed rule `:is(#parent2 .a + :visited, #parent2 .e:link)`. The style system gives each rule one link-match mask (visited, unvisited or both), computed from the selector by `SelectorChecker::determineLinkMatchType` before any element is matched, and the match of an element is the same for both. Pure lists could be given their mask, but a mixed list gets the mask "both", and then a branch with `:visited` that matched an unvisited link (at selector time `:visited` and `:link` both match every link) would colour it: the page could read which links are visited through `getComputedStyle`. A change that gains no test and adds that risk was not made.
- What the fix needs, in `cssstyle`: the rule collector matches a rule that contains `:visited` inside a functional pseudo-class twice, once as the unvisited style (where `:visited` does not match) and once as the visited style (where `:link` does not match), and tells the matcher which one it is (a field of `CheckingContext`, which is in `SelectorChecker.h`). Then `determineLinkMatchType` recurses into `:is()` and `:where()` for the mask.
