# Shaping across the edges of inline boxes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-shaping-across-boxes`. Group 222, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 18 (18 WPT reftests); the list is [tests/css-text-shaping-across-boxes.txt](tests/css-text-shaping-across-boxes.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `fontcore` |
| Effort estimate | 5 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

Text is shaped for each inline box on its own, so Arabic letters do not join and ligatures do not form across a `<span>` without margin, border or padding.

Examples: `css/css-text/bidi/bidi-lines-002.html`, `css/css-text/shaping/shaping-018.html`.

### Brief

1. Shape the text of a line item sequence together when the font and the style allow it, and split the glyphs again for painting.

### Done when

- every test of [tests/css-text-shaping-across-boxes.txt](tests/css-text-shaping-across-boxes.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- `crates/support/fontcore/native/Source/WebCore/platform/graphics/`
- tests next to the code you change, and this brief if the cause turns out to be different
