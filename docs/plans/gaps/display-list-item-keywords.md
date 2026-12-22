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

### Result (`gap-css-b`, 2026-12-22)

The cause was right. All 64 tests pass in the engine job.

- **Parser.** `consumeDisplay` reads `[ <display-outside> || <display-inside> ]` and `<display-outside>? && [ flow | flow-root ]? && list-item` with the keywords in any order, and writes the shortest form: "block flow list-item" is `list-item`, "list-item inline" is `inline list-item`, "flow-root list-item block" is `flow-root list-item`.
- **Computed value.** `Style::Display` keeps the keywords layout does not implement as flags next to the display type the box is laid out as (`DisplayFlag::InlineListItem`, `DisplayFlag::FlowRootListItem`), so the computed value serializes as written in its shortest form. The flags live in the same bit fields as the type, which grow from 5 to 8 bits. These files are outside the package's paths; they came as the package's needs-outside patch, which has to be merged with it.
- **Layout.** `inline list-item` is laid out as `inline`, and `inline flow-root list-item` as `inline-block`, both without a marker; `flow-root list-item` is laid out as `list-item` (a marker, no new formatting context). See [STUBS.md](../../STUBS.md#css-values-kept-for-the-computed-value-only-2026-12-22).

Three reftests outside the list pass as well: `css/css-lists/inline-list-with-table-child.html`, `css/css-pseudo/first-letter-exclude-inline-marker.html` and `first-letter-exclude-inline-child-marker.html`. Their tests and references both use inline list items, so they match while neither side draws a marker; they say nothing yet about the marker.
