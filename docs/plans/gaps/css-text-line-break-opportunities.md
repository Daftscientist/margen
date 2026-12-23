# Line breaks beside inline boxes, keep-all, break-all and auto-phrase

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-line-break-opportunities`. Group 182, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 57 (57 WPT reftests); the list is [tests/css-text-line-break-opportunities.txt](tests/css-text-line-break-opportunities.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `cssstyle` |
| Effort estimate | 4 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 49, 101 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Three causes. A joiner or other glue character beside an inline block should stop the break, and does not (22 tests). `word-break: keep-all` and `break-all` differ at spaces and brackets. `word-break: auto-phrase` is behind `CSSWordBreakAutoPhraseEnabled`, which is off, so the value is dropped.

Examples: `css/css-text/i18n/css3-text-line-break-opclns-201.html`, `css/css-text/line-breaking/line-breaking-atomic-026.html`.

### Brief

1. Ask the line breaking rules with the characters on both sides of an inline block.
2. Check `keep-all` at U+3000 and `break-all` at opening brackets.
3. Turn `auto-phrase` on with ICU's phrase breaking, or treat it as `normal` and say so.

### Done when

- every test of [tests/css-text-line-break-opportunities.txt](tests/css-text-line-break-opportunities.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineItemsBuilder.cpp`
- `crates/boxlayout/native/Source/WebCore/rendering/BreakablePositions.h`
- `webkit/Source/Margen/Engine.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
