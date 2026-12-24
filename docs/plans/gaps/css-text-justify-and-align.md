# justify-all, tabs in justified lines, and inter-character

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-justify-and-align`. Group 188, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 24 (24 WPT reftests); the list is [tests/css-text-justify-and-align.txt](tests/css-text-justify-and-align.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 33 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The lines that `text-align: justify-all` and `text-align-last` should stretch come out with other gaps; spaces before a tab are stretched; and `text-justify: inter-character` does not count an inline block as a character.

Examples: `css/css-text/text-align/text-align-justify-block-in-inline.html`, `css/css-text/text-align/text-align-last-justify-br.html`.

Found 2026-12-23 by the package `gap-text-fonts-g`: `text-align-match-parent-05` needs `text-align` to set `text-align-last` too. In WebKit `text-align` is the property that CSS Text 4 calls `text-align-all`.

### Brief

1. Fix the three in the code that gives out the free space of a line.

### Done when

- every test of [tests/css-text-justify-and-align.txt](tests/css-text-justify-and-align.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineContentAligner.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
