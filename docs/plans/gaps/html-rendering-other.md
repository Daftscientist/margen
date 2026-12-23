# HTML rendering: framesets, legends, list owners and quirks

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-html-rendering-other`. Group 211, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 27 (27 WPT reftests); the list is [tests/html-rendering-other.txt](tests/html-rendering-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout`, `stylecompose` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

### Cause

Small causes: a `<frameset>` shows nothing, since frames are left to the program that embeds Margen (4 tests); a legend is painted under its fieldset; `rules` on a vertical table draws rows as columns; a list item in `<menu>` or a plain parent counts on from the list around it; three quirks mode rules.

Examples: `html/rendering/non-replaced-elements/phrasing-content-0/font-element-text-decoration-color/001-x.xhtml`, `html/rendering/non-replaced-elements/the-frameset-and-frame-elements/large-rows-percentage.html`.

### Brief

1. Move the frameset tests out of the subset when the selection rules learn that `<frameset>` is a frame.
2. Fix the list owner and the legend.

### Done when

- every test of [tests/html-rendering-other.txt](tests/html-rendering-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderListItem.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/`
- tests next to the code you change, and this brief if the cause turns out to be different
