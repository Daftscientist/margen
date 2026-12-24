# Underlines: skip-spaces, insets with percentages or negative values, and skipping ink

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-decoration-details`. Group 187, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 51 (51 WPT reftests); the list is [tests/css-text-decoration-details.txt](tests/css-text-decoration-details.txt) |
| First goal (stage) | paint |
| Crates | `cssparse`, `cssstyle`, `paintcompose` |
| Effort estimate | 4 days |
| Status | started (2026-12-23, `gap-css-e`): 4 of 51 pass, which needed only the standard name of `box-decoration-break` |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

`text-decoration-skip-spaces` is not in `CSSProperties.json`. `text-decoration-inset` takes lengths only, and the tests use percentages and negative values, which make the line longer than the text. The rest are the placing of underlines over ruby, floats and SVG text, and dotted and wavy lines.

Examples: `css/css-text-decor/ruby-text-decoration-01.html`, `css/css-text-decor/text-decoration-skip-ink-upright-002.html`.

### Brief

1. Add `text-decoration-skip-spaces`, and percentages to `text-decoration-inset`.
2. Let a negative inset draw outside the text, and add it to the ink overflow.
3. Take the remaining tests one by one.

### Done when

- every test of [tests/css-text-decoration-details.txt](tests/css-text-decoration-details.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssstyle/native/Source/WebCore/style/InlineTextBoxStyle.cpp`
- `crates/paintcompose/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different
