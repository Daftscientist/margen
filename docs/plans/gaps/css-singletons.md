# Eighteen tests with causes of their own

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-singletons`. Group 220, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 18 (18 WPT reftests); the list is [tests/css-singletons.txt](tests/css-singletons.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `domtree`, `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 37, 88 in the [conformance gap list](../conformance-gaps.md) |

### Cause

What is left. Three small ones stand out: `:has-slotted` matches when the slotted content is itself an empty slot (4 tests); `<br>` uses its own font size and line height for the line (3 tests); and `:host:has()` does not match in the shadow tree.

Examples: `compat/webkit-box-blockify.html`, `css/css-shadow/has-slotted-flattened-004.html`.

### Brief

1. Fix the three above.
2. Look at the others one by one, and give each a line here.

### Done when

- every test of [tests/css-singletons.txt](tests/css-singletons.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/domtree/native/Source/WebCore/dom/selectors/SelectorChecker.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineLineBoxBuilder.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
