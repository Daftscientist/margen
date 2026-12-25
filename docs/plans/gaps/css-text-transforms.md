# word-space-transform, full-width and full-size-kana in layout

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-transforms`. Group 180, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests) when it was opened; 22 left in [tests/css-text-transforms.txt](tests/css-text-transforms.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |
| Related groups | 27 in the [conformance gap list](../conformance-gaps.md) |

### Cause

`word-space-transform` is parsed and computed, and no code of layout reads it (20 tests). `text-transform: full-width` changes the character and keeps the orientation of the old one in vertical text, and does not change spaces.

Examples: `css/css-text/text-transform/math/text-transform-math-auto-001.html`, `css/css-text/word-space-transform/word-space-transform-004.html`.

### Brief

1. Replace the zero-width space and `<wbr>` with the space the property names, before white space is processed.
2. Choose the orientation after the text is transformed.

### Done when

- every test of [tests/css-text-transforms.txt](tests/css-text-transforms.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/svgdom/native/Source/WebCore/rendering/`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineItemsBuilder.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Result (`gap-text-layout`, 2026-12-24)

13 of 35 pass.

Checked causes, and what was done:

- **`text-transform: full-width` changes spaces** to U+3000, after white space has collapsed.
- **`text-transform: math-auto`** changes the text of an element with a single letter to its italic form.
- **Upper and lower case follow the language** of the element (Turkish, Azerbaijani, Lithuanian, Greek, Dutch, Armenian).

What is left:

| Tests | Cause |
|---|---|
| `word-space-transform-001.html`, `word-space-transform-002.html`, `word-space-transform-003.html`, `word-space-transform-004.html`, `word-space-transform-005.html`, `word-space-transform-006.html`, `word-space-transform-007.html`, `word-space-transform-008.html`, `word-space-transform-009.html`, `word-space-transform-010.html`, `word-space-transform-011.html`, `word-space-transform-012.html`, `word-space-transform-013.html`, `word-space-transform-014.html`, `word-space-transform-016.html`, `word-space-transform-017.html`, `word-space-transform-018.html`, `word-space-transform-019.html`, `word-space-transform-023.html`, `word-space-transform-030.html` | The property parses and computes, and layout does not read it yet. U+200B could be replaced in the text of its renderer, after white space has collapsed. A `<wbr>` has no text renderer that could hold and paint the space, so the render tree needs one first, and most of these pages use `<wbr>`. A separator next to a forced line break must stay as it is, which only inline layout can see. `auto-phrase` also needs ICU's phrase data |
| `text-transform-upperlower-006.html` | The page wants another lower case for U+0130 than Unicode's `SpecialCasing.txt` gives |
| `text-transform-upperlower-016.html` | The page wants another upper case for Greek letters with iota subscript than Unicode's `SpecialCasing.txt` gives |
