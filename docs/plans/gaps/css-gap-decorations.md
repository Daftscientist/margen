# CSS Gap Decorations: rules in the gaps of grid, flex and grid lanes

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-gap-decorations`. Group 171, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 493 (493 WPT reftests); the list is [tests/css-gap-decorations.txt](tests/css-gap-decorations.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout`, `paintcompose` |
| Effort estimate | 12 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The module is missing. The properties `row-rule`, `rule`, `row-rule-inset`, `column-rule-inset`, `rule-break`, `rule-visibility-items`, `rule-overlap` and their longhands are not in `CSSProperties.json`, and `column-rule` is drawn between the columns of a multi-column box only.

Examples: `css/css-gaps/flex/flex-gap-decorations-001.html`, `css/css-gaps/grid-lanes/row-gap-decorations-aligned-spanners.html`.

### Brief

1. Add the properties, with lists and `repeat()` for the width, style and colour, to `CSSProperties.json` and the computed style.
2. Have grid, flex, grid lanes and multi-column layout report their gaps: the segments, and the places where gaps cross.
3. Paint the rules between the background and the items, in the order the property names, with the insets and breaks applied.

### Done when

- every test of [tests/css-gap-decorations.txt](tests/css-gap-decorations.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the implementations of grid and flex layout in `webkit/Source/WebCore/layout/algorithms/g5/g/` and `webkit/Source/WebCore/layout/algorithms/g5/f/`
- `crates/paintcompose/native/Source/WebCore/rendering/`
- tests next to the code you change, and this brief if the cause turns out to be different
