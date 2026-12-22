# text-autospace and text-spacing-trim: the initial value normal

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-spacing-initial-values`. Opened by the package `gap-text-spacing` (2026-12-22) with the tests of [css-text-autospace-spacing](css-text-autospace-spacing.md) that still fail.

| | |
|---|---|
| Tests in this group | 2 (2 WPT cases); the list is [tests/css-text-spacing-initial-values.txt](tests/css-text-spacing-initial-values.txt) |
| First goal (stage) | layout |
| Crates | `cssparse`, `fontvalues`, `fontcore`, `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | checked (the initial value `normal` of `text-autospace` was built and measured in an engine run) |

### Cause

CSS Text 4 gives both properties the initial value `normal`. Margen keeps WebKit's: `no-autospace` and `space-all`. Failure lines: `computed "no-autospace", expected "normal"` and, for the shorthand, `computed "none", expected "normal"`.

- **`text-autospace`.** With `normal`, the first test passes, and `fast/text/font-fallback.html` of the LayoutTests fails: it compares a run that mixes ideographs with Latin and Greek letters to the same characters in separate elements, and its reference was made without the space.
- **`text-spacing-trim`.** `normal` collapses the space between adjacent full-width punctuation marks and trims it at the edges of a line. Text shaping sees neither: its callers do not fill in the neighbouring characters, and only inline layout knows the edges.

The second test needs both.

### Brief

1. Build `normal`, `space-first`, `trim-start` and `trim-both` in shaping and inline layout (`TextSpacingTrim::shouldTrimSpacing`), and enrol the reftests of `css/css-text/text-spacing-trim/` and `css/css-text/text-autospace/`, which no run covers yet.
2. Change both initial values in `CSSProperties.json` and the defaults in `FontDescription.h`. Add `text-autospace: no-autospace` to the rules for `pre`, `code`, `kbd`, `samp` and `tt` in `html.css`, as the default style sheet of the draft does.
3. With `text-autospace` on by default, every page takes the slower paths of inline layout and shaping (`InlineItemsBuilder::m_hasTextAutospace`, `WidthIterator`, the relayout in `LineLayoutLayout.cpp`). Take them only for content with an ideograph.
4. Decide about `fast/text/font-fallback.html`, and record it in [DECISIONS.md](../../DECISIONS.md).

### Done when

- both tests of [tests/css-text-spacing-initial-values.txt](tests/css-text-spacing-initial-values.txt) pass in the engine job, with no regression against `tests/wpt/baseline.tsv`; any LayoutTest that no longer passes is named in the decision
- `margen-build` of the touched crates is green; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`, `webkit/Source/WebCore/css/html.css`, `webkit/Source/WebCore/layout/algorithms/g5/modern/LineLayoutLayout.cpp`
- `crates/internal/fontvalues/native/Source/WebCore/platform/`, `crates/support/fontcore/native/Source/WebCore/platform/graphics/`, `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- the generated tables in `crates/cssparse/native/generated/` and `crates/cssstyle/native/generated/` (regenerated, in a final "regen: ..." commit)
