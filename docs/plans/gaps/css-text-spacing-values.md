# letter-spacing, tab-size and text-autospace details

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-spacing-values`. Group 189, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 46 (46 WPT reftests); the list is [tests/css-text-spacing-values.txt](tests/css-text-spacing-values.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `fontcore`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |
| Related groups | 92, 102 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Separate causes: letter spacing is added inside cursive words and between boxes of different spacing; `tab-size` is read from the inline box, not from its block; `text-autospace` also applies in `<pre>`, `<code>`, `<kbd>`, `<samp>` and `<tt>`.

Examples: `css/css-fonts/small-caps-letter-spacing-001.html`, `css/css-text/letter-spacing/letter-spacing-nesting-002.html`.

### Brief

1. Take the `text-autospace` tests first: they need a rule in the user agent style sheet.
2. Read `tab-size` from the block container.
3. Sort the letter-spacing tests.

### Done when

- every test of [tests/css-text-spacing-values.txt](tests/css-text-spacing-values.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/text/TextUtil.cpp`
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
