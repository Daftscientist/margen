# word-space-transform, full-width and full-size-kana in layout

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-transforms`. Group 180, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 35 (35 WPT reftests); the list is [tests/css-text-transforms.txt](tests/css-text-transforms.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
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
