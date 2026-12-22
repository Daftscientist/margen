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

### Result of the follow-up (package `gap-style-followups`, 2026-12-22)

`is-where-visited` still fails, and the reason is that the fix cannot be made in the files that package could edit. Nothing was changed for it, so the matcher and the rule collector behave as before and no link state is visible to script.

What the fix is, read from the code:

- **The matcher decides what `:link` and `:visited` match, and it has no way to be told which style is being built.** In `SelectorChecker.cpp`, `:link` and `:any-link` match every link; `:visited` matches a link only when `visitedMatchType` is enabled (it is switched off after the first link ancestor and for sibling relations) and never inside a functional pseudo-class (`context.inFunctionalPseudoClass`). `SelectorChecker::CheckingContext` (`SelectorChecker.h`) has no field for "this match is for the unvisited style" or "for the visited style". Both files are in `domtree`.
- **The rule collector matches a rule once.** `ElementRuleCollector::collectMatchingRulesForList` checks a rule's selector once, and `RuleData::linkMatchType()` (from `SelectorChecker::determineLinkMatchType`, which looks at the complex selector's own compounds and not into `:is()`) says whether the declarations go to the unvisited style, the visited style or both. A rule such as `:is(#parent2 .a + :visited, #parent2 .e:link)` has the mask "both", so a `:visited` branch that matched an unvisited link would colour it, and `getComputedStyle` would show the colour: that is the privacy leak, and why `:visited` inside `:is()` stays unmatched.
- **The change.** (1) In `domtree`, give the checking context a link pass (unrestricted, unvisited or visited). In the unvisited pass `:visited` never matches and `:link` matches links; in the visited pass `:link` never matches and `:visited` matches links, also inside `:is()` and `:where()`, still only on the subject link and the first link ancestor (`visitedMatchType` as it is). (2) In `cssstyle`, mark in `RuleData` the rules that have `:link` or `:visited` inside a functional pseudo-class, and for those, in `ElementRuleCollector`, match the selector twice: a match in the unvisited pass adds the declarations with the mask "unvisited", a match in the visited pass with the mask "visited". The cascade already keeps the two apart (`PropertyCascade` stores the value per mask) and the visited style is only used for painting, so script still reads the unvisited style only. A rule that matches in both passes is added twice, and both entries keep the rule's one specificity (the largest argument of the `:is()`, as now).
- **What the reftest needs besides that.** The reference expects, for a visited link (`href=""`, which the engine treats as visited) and an unvisited one (`href="unvisited"`): `:is(:visited)` on visited links; `:is(:link):nth-child(even)` on unvisited ones; the mixed `:is(#parent2 .a + :visited, #parent2 .e:link)` on one visited and one unvisited link; `a:visited > :where(...)` and `a:link > :where(...)` inside `:is()` on the spans of a visited and of an unvisited link; and `a:is(:link, :visited) > ...` on both. Every case is one of the three above, so the change in (1) and (2) covers them, but none of it has been run: the pass count is unknown until it is.

The files the fix edits, for the package that takes it: `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.h` and `SelectorChecker.cpp`; `crates/cssstyle/native/Source/WebCore/style/ElementRuleCollector.cpp` and `RuleData.cpp`, with `RuleData.h` and `ElementRuleCollector.h` (both in `crates/svgdom/native/Source/WebCore/style/`). `RuleData` is size-checked (`static_assert(sizeof(RuleData) == sizeof(SameSizeAsRuleData))`), so the new flag must fit in its existing bit field.

### Result of the matcher change (package `gap-visited-is`, 2026-12-22)

`is-where-visited` still fails. The matcher half of the fix is in; the rule collector half is not, because it also changes a header of `svgdom`, which this package could not edit.

- **Done, in `domtree`.** `SelectorChecker::CheckingContext` has a link pass (`LinkMatchPass`: unrestricted, unvisited or visited). In the unvisited pass `:visited` never matches; in the visited pass `:visited` matches the relevant link (the element or its first link ancestor) and `:link` does not, also inside `:is()`, `:where()` and `:not()`. The default pass matches as before and reports, in `linkStateUsedInFunctionalPseudoClass`, that the answer may differ per link state. Other elements that a selector looks at (siblings, `:nth-child(... of S)`, `:has()`, `:has-slotted(S)`) count as unvisited in every pass. No pass reads whether a link is visited.
- **Not done, in the rule collector.** When the matcher sets that flag for a rule, `ElementRuleCollector::ruleMatches` (`cssstyle`) has to match the rule once in the unvisited and once in the visited pass, and keep the link states that matched, limited by the rule's own mask (`RuleData::linkMatchType()`, which keeps `@scope (:visited)` rules in the visited style). The result has to stay with the match until `transferMatchedRules` adds its declarations, so `MatchedRule` needs a `linkMatchType` field, and `ruleMatches` and `addMatchedRule` need a parameter for it. All three are declared in `crates/svgdom/native/Source/WebCore/style/ElementRuleCollector.h`. No flag in `RuleData` is needed, because the matcher reports it.
- **Checked in a trial.** With that collector change added, the engine job passed and `is-where-visited` was the only test whose result changed, from fail to pass. The change itself is not in the repository.
- **Privacy.** The `visited_links` tests in `crates/cssstyle/tests/style.rs` check that a visited link reads exactly as an unvisited one through `getComputedStyle` and the computed value, for rules with `:link` and `:visited` inside and outside functional pseudo-classes, and that `querySelectorAll()` and `matches()` never match `:visited`. They pass with and without the collector change, and fail with a collector that lets a visited match into the unvisited style.
