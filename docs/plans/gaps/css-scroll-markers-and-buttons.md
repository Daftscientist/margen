# ::scroll-marker, ::scroll-marker-group and ::scroll-button()

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-scroll-markers-and-buttons`. Group 212, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 46 (46 WPT reftests); the list is [tests/css-scroll-markers-and-buttons.txt](tests/css-scroll-markers-and-buttons.txt) |
| First goal (stage) | layout |
| Crates | `cssparse`, `stylecompose`, `boxlayout` |
| Effort estimate | 7 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 21 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The properties exist since group 21, and the pseudo-elements do not: no code makes a box for them.

Examples: `css/css-overflow/scroll-markers/column-scroll-marker-001.html`, `css/css-overflow/scroll-markers/scroll-marker-006.html`.

### Brief

1. Parse the pseudo-elements, and `:target-current`.
2. Build the boxes: the group before or after the scroller, a marker for each element or column, and the buttons.
3. Without scrolling the first marker is the current one.

### Done when

- every test of [tests/css-scroll-markers-and-buttons.txt](tests/css-scroll-markers-and-buttons.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/`
- `crates/stylecompose/native/Source/WebCore/stylecompose/`
- tests next to the code you change, and this brief if the cause turns out to be different
