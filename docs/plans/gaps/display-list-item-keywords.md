# display: multi-keyword forms of list-item

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-display-list-item-keywords`. Rank 10 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 64 (64 WPT cases); the list is [tests/display-list-item-keywords.txt](tests/display-list-item-keywords.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

display accepts only the single keyword list-item; the CSS Display 3 forms that combine it with an outside and an inside keyword ("block list-item", "flow-root list-item inline", in any order) are rejected, so neither parsing nor computed-value serialization exists.

### Brief

1. Extend consumeDisplay to the grammar [ &lt;display-outside> || [ flow | flow-root ] ]? && list-item, in any order.
2. Store the result as the existing DisplayType values (block, inline, flow-root, list-item) and serialize the computed value in the shortest form the tests expect (for example "inline list-item", "flow-root list-item").
3. Check layout of "inline list-item" (marker on an inline box); if not built, record it in docs/STUBS.md.

Note: Run before display-run-in: many run-in values also contain list-item.

### Done when

- every test of [tests/display-list-item-keywords.txt](tests/display-list-item-keywords.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Display.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
