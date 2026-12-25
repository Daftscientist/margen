# justify-all, tabs in justified lines, and inter-character

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-text-justify-and-align`. Group 188, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 24 (24 WPT reftests) when it was opened; 13 left in [tests/css-text-justify-and-align.txt](tests/css-text-justify-and-align.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read; see the result) |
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

### Result (`gap-text-layout`, 2026-12-24)

11 of 24 pass.

Checked causes, and what was done:

- **Lines with tabs**: only the text after the last tab is stretched, so the text before it keeps its tab stops.
- **`text-justify: none`** turns justification off.
- **A line before a block inside an inline box** ends like one before `<br>`, so it is aligned as a last line.

What is left:

| Tests | Cause |
|---|---|
| `text-align-justifyall-001.html`, `text-align-justifyall-002.html`, `text-align-justifyall-003.html`, `text-align-justifyall-004.html`, `text-align-justifyall-005.html`, `text-align-justifyall-006.html` | `text-align: justify-all` computes to `justify`, so layout cannot tell the two apart. `text-align` has to set `text-align-last`, which is work in `cssparse` and `cssstyle` |
| `text-align-last-justify-br.html`, `text-justify-distribute-001.html`, `text-justify-inter-character-001.html`, `text-justify-inter-character-atomic-inline.html` | Justification adds space between words, and between ideographs only in simple text. Space between all characters needs `FontCascade`, which has the switch for it off |
| `text-align-last-justify.html` | 71 pixels, at the edges of the letters: the space between words is given out in fractions of a pixel |
| `text-align-match-parent-05.html` | `text-align` has to set `text-align-last` too, and does not (`cssparse`, `cssstyle`) |
| `text-justify-word-separators.html` | Which characters are word separators is decided in `fontcore`, which knows the space and U+00A0 |
